// oksasdr-alertd: the sender of OksaSDR Alert (roadmap 563). Reads the
// public spots without a radio and calls the devices that asked for it.
// Its settings come from the environment; see ../README.md.

#include "AlertService.h"

#include <QCoreApplication>
#include <QFile>
#include <QHostAddress>
#include <QLoggingCategory>
#include <QSocketNotifier>
#include <QTimer>

#include <algorithm>
#include <csignal>
#include <cstdio>

#include <unistd.h>

Q_LOGGING_CATEGORY(lcAlertd, "alertd", QtInfoMsg)
Q_LOGGING_CATEGORY(lcMobile, "alertd.watch", QtInfoMsg)

namespace {
QString env(const char* name, const QString& fallback = {})
{
    return qEnvironmentVariable(name, fallback).trimmed();
}

QByteArray fileNamedBy(const char* name)
{
    const QString path = env(name);
    if (path.isEmpty()) {
        return {};
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qCWarning(lcAlertd).noquote() << name << "names a file that cannot be read";
        return {};
    }
    return f.readAll();
}

// To stderr always: Qt may be built to write to a journal the container
// does not have.
void writeLog(QtMsgType type, const QMessageLogContext& context, const QString& text)
{
    std::fputs(qPrintable(qFormatLogMessage(type, context, text) + QLatin1Char('\n')), stderr);
}

// Asked to stop: the figures so far are written first.
int stopPipe[2] = {-1, -1};

void onStop(int)
{
    const char c = 1;
    [[maybe_unused]] const auto n = ::write(stopPipe[1], &c, 1);
}
} // namespace

int main(int argc, char** argv)
{
    qSetMessagePattern(QStringLiteral("%{time yyyy-MM-dd hh:mm:ss} %{if-warning}WARNING %{endif}%{if-critical}ERROR %{endif}%{message}"));
    qInstallMessageHandler(writeLog);
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("oksasdr-alertd"));

    using namespace AetherSDR::alertd;
    AlertService::Settings s;
    s.dataFolder = env("ALERT_DATA", QStringLiteral("/data"));
    s.login = env("ALERT_LOGIN");
    const QStringList clusters = env("ALERT_CLUSTERS").split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString& c : clusters) {
        const QString host = c.section(QLatin1Char(':'), 0, 0).trimmed();
        const int port = c.section(QLatin1Char(':'), 1, 1).toInt();
        if (!host.isEmpty() && !s.login.isEmpty()) {
            s.clusters.append({host, port > 0 && port < 65536 ? quint16(port) : quint16(7300)});
        }
    }
    s.afterLogin = env("ALERT_AFTER_LOGIN", QStringLiteral("set/skimmer")).split(QLatin1Char(','), Qt::SkipEmptyParts);
    s.pota = env("ALERT_POTA", QStringLiteral("1")) == QLatin1String("1");
    s.wwff = env("ALERT_WWFF", QStringLiteral("1")) == QLatin1String("1");
    s.potaUrl = env("ALERT_POTA_URL");
    s.wwffUrl = env("ALERT_WWFF_URL");
    s.address = QHostAddress(env("ALERT_ADDRESS", QStringLiteral("0.0.0.0")));
    s.port = quint16(env("ALERT_PORT", QStringLiteral("8080")).toUInt());
    s.statsEveryS = std::max(5, env("ALERT_STATS_S", QStringLiteral("600")).toInt());
    s.silentMaxS = std::max(5, env("ALERT_SILENT_S", QStringLiteral("180")).toInt());
    s.keys.appleKey = fileNamedBy("APNS_KEY_FILE");
    s.keys.appleKeyId = env("APNS_KEY_ID");
    s.keys.appleTeamId = env("APNS_TEAM_ID");
    s.keys.appleTopic = env("APNS_TOPIC");
    s.keys.googleAccount = fileNamedBy("FCM_ACCOUNT_FILE");
    s.keys.appleHost = env("APNS_HOST", s.keys.appleHost);
    s.keys.googleHost = env("FCM_HOST", s.keys.googleHost);
    s.keys.googleTokenUrl = env("FCM_TOKEN_URL", s.keys.googleTokenUrl);

    AlertService service(s);
    if (!service.start()) {
        return 1;
    }
    if (::pipe(stopPipe) == 0) {
        auto* stop = new QSocketNotifier(stopPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(stop, &QSocketNotifier::activated, &app, [&service, stop] {
            // Pushes on their way get their answers first, for 3 s at most.
            stop->setEnabled(false);
            auto* wait = new QTimer(&service);
            QObject::connect(wait, &QTimer::timeout, &service, [&service, tries = 0]() mutable {
                if (service.pushesUnderWay() > 0 && ++tries < 60) {
                    return;
                }
                service.writeFigures();
                qCInfo(lcAlertd) << "stopped";
                QCoreApplication::quit();
            });
            wait->start(50);
        });
        std::signal(SIGTERM, onStop);
        std::signal(SIGINT, onStop);
    }
    qCInfo(lcAlertd) << "listening on port" << service.port();
    return QCoreApplication::exec();
}
