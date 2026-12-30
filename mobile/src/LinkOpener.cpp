#include "LinkOpener.h"
#include "StoreCopy.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QWindow>

#include <cstring>

#if defined(Q_OS_WIN) || (defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID))
#define OKSASDR_DESKTOP_LINKS 1
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#endif
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

#ifdef OKSASDR_DESKTOP_LINKS
namespace {
constexpr int kLongestLink = 1024;
}
#endif

LinkOpener::LinkOpener(QObject* parent)
    : QObject(parent)
{
    QDesktopServices::setUrlHandler(QStringLiteral("oksasdr"), this, "open");
}

LinkOpener::~LinkOpener()
{
    QDesktopServices::unsetUrlHandler(QStringLiteral("oksasdr"));
}

QString LinkOpener::takeArgument(int& argc, char** argv)
{
#ifdef OKSASDR_DESKTOP_LINKS
    for (int i = 1; i < argc; ++i) {
        if (qstrnicmp(argv[i], "oksasdr:", 8) == 0) {
            const QString link = QString::fromLocal8Bit(argv[i]).left(kLongestLink);
            argc = 1;
            argv[1] = nullptr;
            return link;
        }
    }
#else
    Q_UNUSED(argc)
    Q_UNUSED(argv)
#endif
    return {};
}

void LinkOpener::open(const QUrl& url)
{
    // Android gives a link to the running app on Java's own thread
    // (QtActivity.onNewIntent), and Qt calls the handler there.
    if (QThread::currentThread() != thread()) {
        QMetaObject::invokeMethod(this, [this, url] { open(url); }, Qt::QueuedConnection);
        return;
    }
    if (!m_started) {
        m_early = {url};
        return;
    }
    emit linkOpened(url);
    toFront();
}

void LinkOpener::toFront()
{
#ifdef OKSASDR_DESKTOP_LINKS
    for (QWindow* w : QGuiApplication::topLevelWindows()) {
        if (w->isVisible() && !w->transientParent()) {
            if (w->visibility() == QWindow::Minimized) {
                w->showNormal();
            }
            w->raise();
            w->requestActivate();
            break;
        }
    }
#endif
}

void LinkOpener::start()
{
    m_started = true;
    const QList<QUrl> early = std::exchange(m_early, {});
    for (const QUrl& url : early) {
        emit linkOpened(url);
    }
}

// One name for each user and each set of settings (a test run with its own
// home does not take the links of the real one).
QString LinkOpener::serverName()
{
    const QByteArray place = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation).toUtf8();
    const QString name = QStringLiteral("oksasdr-link-")
        + QString::fromLatin1(QCryptographicHash::hash(place, QCryptographicHash::Sha256).toHex().left(16));
#ifdef Q_OS_WIN
    return name;
#else
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return dir.isEmpty() ? name : dir + QLatin1Char('/') + name;
#endif
}

bool LinkOpener::appRuns()
{
#ifdef OKSASDR_DESKTOP_LINKS
    QLocalSocket probe;
    probe.connectToServer(serverName());
    return probe.waitForConnected(300);
#else
    return true;
#endif
}

QString LinkOpener::execQuoted(const QString& path)
{
    // Exec's own quoting: " ` $ \ take a backslash, and % is doubled.
    QString quoted;
    for (const QChar c : path) {
        if (QStringLiteral("\"`$\\").contains(c)) {
            quoted += QLatin1Char('\\');
        }
        quoted += c;
        if (c == QLatin1Char('%')) {
            quoted += c;
        }
    }
    // In a desktop entry's string a backslash is written twice.
    quoted.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    return QLatin1Char('"') + quoted + QLatin1Char('"');
}

bool LinkOpener::handOver(const QString& link)
{
#ifdef OKSASDR_DESKTOP_LINKS
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(500)) {
        return false;
    }
#ifdef Q_OS_WIN
    // Windows lets only the program in front hand the front over.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    socket.write(link.toUtf8() + '\n');
    socket.flush();
    // The running copy says "ok"; one that stands still does not, and then
    // this one starts and tunes by itself.
    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(2000)) {
            return false;
        }
    }
    return socket.readLine().trimmed() == "ok";
#else
    Q_UNUSED(link)
    return false;
#endif
}

void LinkOpener::listen()
{
#ifdef OKSASDR_DESKTOP_LINKS
    const QString name = serverName();
    // Asked first: with a user's own access Qt's socket file on Linux
    // replaces the one of a copy that runs, and that copy would hear nothing
    // more. One that crashed left its file behind.
    if (appRuns()) {
        qCInfo(lcMobile) << "link: another copy of the program takes the links";
        return;
    }
    QLocalServer::removeServer(name);
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(name)) {
        qCInfo(lcMobile).noquote() << "link: not listened for:" << m_server->errorString();
        return;
    }
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket* s = m_server->nextPendingConnection()) {
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
            QTimer::singleShot(3000, s, [s] { s->abort(); s->deleteLater(); });
            connect(s, &QLocalSocket::readyRead, this, [this, s] {
                if (!s->canReadLine()) {
                    if (s->bytesAvailable() > kLongestLink * 4) {
                        s->abort();
                    }
                    return;
                }
                const QUrl url(QString::fromUtf8(s->readLine(kLongestLink * 4)).trimmed());
                s->write("ok\n");
                s->flush();
                s->disconnectFromServer();
                open(url);
            });
        }
    });
#endif
}

void LinkOpener::stop()
{
#ifdef OKSASDR_DESKTOP_LINKS
    delete std::exchange(m_server, nullptr);
#endif
}

void LinkOpener::registerScheme()
{
#if defined(Q_OS_WIN)
    // The Store's package has the link in its manifest.
    if (storeCopy()) {
        return;
    }
    const QString command = QStringLiteral("\"%1\" \"%2\"").arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()),
                                                               QStringLiteral("%1"));
    QSettings key(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\oksasdr"), QSettings::NativeFormat);
    if (key.value(QStringLiteral("shell/open/command/.")).toString() == command) {
        return;
    }
    key.setValue(QStringLiteral("."), QStringLiteral("URL:OksaSDR"));
    key.setValue(QStringLiteral("URL Protocol"), QString());
    key.setValue(QStringLiteral("shell/open/command/."), command);
    key.sync();
    qCInfo(lcMobile) << "link: oksasdr:// links open this program" << (key.status() == QSettings::NoError ? "" : "(NOT written)");
#elif defined(OKSASDR_DESKTOP_LINKS)
    // Only the AppImage: a program from a package has its entry already.
    const QString image = qEnvironmentVariable("APPIMAGE");
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (image.isEmpty() || data.isEmpty() || !QFileInfo(image).isFile()) {
        return;
    }
    const QByteArray entry = QStringLiteral("[Desktop Entry]\nType=Application\nName=OksaSDR\nComment=Opens oksasdr:// links\n"
                                            "Exec=%1 %u\nTerminal=false\nNoDisplay=true\n"
                                            "MimeType=x-scheme-handler/oksasdr;\nStartupWMClass=AetherSDR-Mobile\n")
                                 .replace(QLatin1String("%1"), execQuoted(image)).toUtf8();
    const QString path = data + QStringLiteral("/applications/oksasdr-link.desktop");
    if (QFile old(path); old.open(QIODevice::ReadOnly) && old.readAll() == entry) {
        return;
    }
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(entry) != entry.size() || !file.commit()) {
        qCInfo(lcMobile).noquote() << "link: the desktop entry was not written:" << file.errorString();
        return;
    }
    const bool set = QProcess::startDetached(QStringLiteral("xdg-mime"),
                                             {QStringLiteral("default"), QStringLiteral("oksasdr-link.desktop"),
                                              QStringLiteral("x-scheme-handler/oksasdr")});
    qCInfo(lcMobile) << "link: oksasdr:// links open this AppImage" << (set ? "" : "(no xdg-mime here)");
#endif
}

} // namespace AetherSDR::mobile
