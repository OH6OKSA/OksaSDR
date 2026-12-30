#include "DeskWatch.h"

#if defined(Q_OS_WIN) || (defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID))
#define OKSASDR_DESK_WATCH 1
#endif

#ifdef OKSASDR_DESK_WATCH
#include "../alertd/src/AlertDesk.h"
#include "DeskNotes.h"
#include "LinkOpener.h"
#include "SpotWatch.h"
#include "StoreCopy.h"
#include "core/CtyDatParser.h"
#include "core/SettingsPaths.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLoggingCategory>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrlQuery>

#include <algorithm>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)
#endif

namespace AetherSDR::mobile {

bool deskWatchPossible()
{
#ifdef OKSASDR_DESK_WATCH
    return true;
#else
    return false;
#endif
}

#ifndef OKSASDR_DESK_WATCH

void deskWatchKeep(const QJsonObject&) {}
void deskWatchEnd() {}
void deskWatchBegin() {}
bool deskWatchAsked(int, char**) { return false; }
int runDeskWatch(int, char**) { return 0; }

#else

namespace {
constexpr char kArgument[] = "--alert-watch";
constexpr qint64 kFileMax = 4 * 1024 * 1024;
// The app has only just logged out of the cluster under the same call, and a
// cluster turns quick comers away for minutes (roadmap 539); at the sign-in
// the network may not be up yet either.
constexpr int kClusterAfterMs = 30 * 1000;

QString filePath()
{
    return SettingsPaths::configDir() + QStringLiteral("/alert-watch.json");
}

// One for each user and each set of settings, as the links' (LinkOpener).
QString serverName()
{
    const QString name = QStringLiteral("oksasdr-alert-")
        + QString::fromLatin1(QCryptographicHash::hash(SettingsPaths::configDir().toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
#ifdef Q_OS_WIN
    return name;
#else
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return dir.isEmpty() ? name : dir + QLatin1Char('/') + name;
#endif
}

// What starts this program: the AppImage, not what it unpacked for this run.
QString program()
{
#ifndef Q_OS_WIN
    const QString image = qEnvironmentVariable("APPIMAGE");
    if (!image.isEmpty() && QFileInfo(image).isFile()) {
        return image;
    }
#endif
    return QCoreApplication::applicationFilePath();
}

// At the sign-in to the computer: the user's own entry, seen and turned off
// in the system's own list of such programs too.
void atSignIn(bool on)
{
#ifdef Q_OS_WIN
    if (storeCopy()) {
        storeStartAtSignIn(on);
        return;
    }
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"), QSettings::NativeFormat);
    const QString key = QStringLiteral("OksaSDR Alert");
    const QString command = QStringLiteral("\"%1\" %2").arg(QDir::toNativeSeparators(program()), QLatin1String(kArgument));
    if (!on) {
        run.remove(key);
    } else if (run.value(key).toString() != command) {
        run.setValue(key, command);
    }
#else
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/autostart/oksasdr-alert.desktop");
    if (!on) {
        QFile::remove(path);
        return;
    }
    const QByteArray entry = QStringLiteral("[Desktop Entry]\nType=Application\nName=OksaSDR Alert\n"
                                            "Comment=Watches the spots for your alerts while OksaSDR is closed\n"
                                            "Exec=%1 %2\nTerminal=false\nNoDisplay=true\n")
                                 .arg(LinkOpener::execQuoted(program()), QLatin1String(kArgument)).toUtf8();
    if (QFile old(path); old.open(QIODevice::ReadOnly) && old.readAll() == entry) {
        return;
    }
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(entry) != entry.size() || !file.commit()) {
        qCWarning(lcMobile).noquote() << "alert watch: the start at the sign-in was not written:" << file.errorString();
    }
#endif
}

QUrl tuneLink(const alertd::AlertNote& note)
{
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("freq"), QString::number(note.mhz, 'f', 6));
    q.addQueryItem(QStringLiteral("mode"), note.mode);
    q.addQueryItem(QStringLiteral("call"), note.call);
    QUrl link(QStringLiteral("oksasdr://tune"));
    link.setQuery(q);
    return link;
}
} // namespace

void deskWatchKeep(const QJsonObject& wishes)
{
    const QString path = filePath();
    if (wishes.isEmpty()) {
        if (QFile::remove(path)) {
            qCInfo(lcMobile) << "alert watch: off, nothing runs with the app closed";
        }
        atSignIn(false);
        return;
    }
    atSignIn(true);
    const QByteArray text = QJsonDocument(wishes).toJson(QJsonDocument::Compact);
    if (QFile old(path); old.open(QIODevice::ReadOnly) && old.readAll() == text) {
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
        qCWarning(lcMobile).noquote() << "alert watch: the rules were not written:" << file.errorString();
        return;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    qCInfo(lcMobile) << "alert watch: the rules for a closed app written," << text.size() << "bytes";
}

void deskWatchEnd()
{
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(300)) {
        return;
    }
    socket.write("end\n");
    socket.flush();
    // It says goodbye to the cluster first, which lets a call on once.
    const bool ended = socket.waitForDisconnected(1500) || socket.state() == QLocalSocket::UnconnectedState;
    qCInfo(lcMobile) << "alert watch:" << (ended ? "ended, the app watches now" : "asked to end");
}

void deskWatchBegin()
{
    if (QFile::exists(filePath())) {
        QProcess::startDetached(program(), {QLatin1String(kArgument)});
    }
}

bool deskWatchAsked(int argc, char** argv)
{
    return argc == 2 && std::strcmp(argv[1], kArgument) == 0;
}

int runDeskWatch(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("AetherSDR-Mobile"));
    QCoreApplication::setOrganizationName(QStringLiteral("AetherSDR"));
    QCoreApplication::setApplicationVersion(QStringLiteral(OKSASDR_VERSION));

    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly)) {
        // Turned off, or the settings are gone: nothing to start for either.
        atSignIn(false);
        return 0;
    }
    if (LinkOpener::appRuns()) {
        return 0;
    }
    const QJsonObject wishes = QJsonDocument::fromJson(file.read(kFileMax)).object();
    file.close();
    QHash<QString, alertd::Device> devices;
    alertd::Device self;
    self.id = QStringLiteral("this");
    QString why;
    if (!alertd::readWishes(wishes, &self, &why)) {
        qCWarning(lcMobile).noquote() << "alert watch: the rules are not readable:" << why;
        return 1;
    }
    devices.insert(self.id, self);

    // Asked before listening: with a user's own access Qt's socket file on
    // Linux replaces the one of a copy that runs, and nothing fails.
    {
        QLocalSocket probe;
        probe.connectToServer(serverName());
        if (probe.waitForConnected(300)) {
            return 0;   // one watches already
        }
    }
    QLocalServer::removeServer(serverName());
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(serverName())) {
        return 1;
    }

    CtyDatParser cty;
    if (!cty.loadFromResource(QStringLiteral(":/cty.dat"))) {
        return 1;
    }
    alertd::AlertDesk desk(devices, cty);
    SpotWatch watch;
    watch.setAgent("OksaSDR/" + QCoreApplication::applicationVersion().toLatin1());
    // The cluster is left properly before the program ends.
    QTimer later;
    later.setSingleShot(true);
    const auto end = [&watch, &later] {
        later.stop();
        watch.setFeeds({});
        QTimer::singleShot(200, qApp, &QCoreApplication::quit);
    };
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&server, end] {
        while (QLocalSocket* s = server.nextPendingConnection()) {
            QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
            QObject::connect(s, &QLocalSocket::readyRead, s, [s, end] {
                if (s->canReadLine() && s->readLine(64).trimmed() == "end") {
                    end();
                }
            });
        }
    });

    DeskNotes* notes = DeskNotes::instance();
    notes->keepIcon();
    QObject::connect(notes, &DeskNotes::endAsked, &app, end);
    QObject::connect(notes, &DeskNotes::stopAsked, &app, end);
    // Both start the app, whose start ends this.
    QObject::connect(notes, &DeskNotes::openAsked, &app, [] { QProcess::startDetached(program(), {}); });
    QObject::connect(notes, &DeskNotes::tapped, &app,
                     [](const QUrl& link) { QProcess::startDetached(program(), {link.toString(QUrl::FullyEncoded)}); });

    QObject::connect(&watch, &SpotWatch::spot, &app, [&desk, notes, end](const WatchedSpot& spot) {
        desk.judge(spot, QDateTime::currentDateTimeUtc(), [notes, end](const alertd::Device&, const alertd::AlertNote& note) {
            if (LinkOpener::appRuns()) {
                end();   // it alerts by itself
                return;
            }
            notes->show(note.title, note.body, tuneLink(note));
        });
    });
    QTimer tidy;
    QObject::connect(&tidy, &QTimer::timeout, &app, [&desk] { desk.tidy(QDateTime::currentMSecsSinceEpoch()); });
    tidy.start(60 * 60 * 1000);

    const QJsonObject cluster = wishes.value(QStringLiteral("cluster")).toObject();
    SpotWatch::Feeds feeds;
    feeds.pota = true;
    feeds.wwff = true;
    watch.setFeeds(feeds);
    feeds.login = cluster.value(QStringLiteral("login")).toString();
    feeds.host = cluster.value(QStringLiteral("host")).toString();
    feeds.port = quint16(std::clamp(cluster.value(QStringLiteral("port")).toInt(7300), 1, 65535));
    for (const QJsonValue& line : cluster.value(QStringLiteral("after")).toArray()) {
        feeds.afterLogin << line.toString();
    }
    QObject::connect(&later, &QTimer::timeout, &app, [&watch, feeds] { watch.setFeeds(feeds); });
    later.start(kClusterAfterMs);
    return QCoreApplication::exec();
}

#endif

} // namespace AetherSDR::mobile
