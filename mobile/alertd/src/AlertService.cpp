#include "AlertService.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QLoggingCategory>

#include <algorithm>

#include <ctime>
#include <unistd.h>

Q_DECLARE_LOGGING_CATEGORY(lcAlertd)

namespace AetherSDR::alertd {

namespace {
constexpr int kPerMinute = 120;
constexpr int kNewPerHour = 20;
constexpr int kDevicesMax = 50000;
constexpr qint64 kTestEveryMs = 20000;
constexpr qint64 kForgottenMs = 180LL * 24 * 60 * 60 * 1000;
constexpr qint64 kDeafMs = 10LL * 60 * 1000;

qint64 nowMs()
{
    return QDateTime::currentMSecsSinceEpoch();
}

HttpReply json(const QJsonObject& o, int status = 200)
{
    return {status, QJsonDocument(o).toJson(QJsonDocument::Compact)};
}

HttpReply refusal(int status, const QString& what)
{
    return json({{QStringLiteral("error"), what}}, status);
}

// The secret is compared by its hash, and in the same time whatever it is.
bool sameBytes(const QByteArray& a, const QByteArray& b)
{
    if (a.size() != b.size() || a.isEmpty()) {
        return false;
    }
    quint8 differ = 0;
    for (qsizetype i = 0; i < a.size(); ++i) {
        differ |= quint8(a[i]) ^ quint8(b[i]);
    }
    return differ == 0;
}

QByteArray secretHash(const HttpRequest& r)
{
    const QByteArray bearer = r.headers.value("authorization");
    if (!bearer.startsWith("Bearer ") || bearer.size() < 7 + 32 || bearer.size() > 7 + 128) {
        return {};
    }
    return QCryptographicHash::hash(bearer.mid(7), QCryptographicHash::Sha256);
}

qint64 residentKb()
{
    QFile f(QStringLiteral("/proc/self/statm"));
    if (!f.open(QIODevice::ReadOnly)) {
        return 0;
    }
    const QList<QByteArray> parts = f.readAll().split(' ');
    return parts.size() > 1 ? parts[1].toLongLong() * sysconf(_SC_PAGESIZE) / 1024 : 0;
}

qint64 cpuMs()
{
    return qint64(std::clock()) * 1000 / CLOCKS_PER_SEC;
}
} // namespace

AlertService::AlertService(const Settings& settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_book(settings.dataFolder + QStringLiteral("/devices"))
    , m_desk(m_book.all(), m_cty)
    , m_push(settings.keys)
    , m_door([this](const HttpRequest& r) { return handle(r); })
{
    m_settings.keys = {};
    connect(&m_watch, &mobile::SpotWatch::spot, this, &AlertService::onSpot);
    connect(&m_push, &PushSender::accepted, this, [this](const QString& platform, qint64 afterMs) {
        ++m_figures.accepted[platform];
        m_figures.delaysMs << afterMs;
    });
    connect(&m_push, &PushSender::refused, this, [this](const QString& platform, int status, const QString& reason) {
        const QString what = QStringLiteral("%1 %2 %3").arg(platform).arg(status).arg(reason);
        if (++m_figures.refused[what] == 1) {
            qCWarning(lcAlertd).noquote() << "push refused:" << what;
        }
    });
    connect(&m_push, &PushSender::gone, this, [this](const QString& id) {
        ++m_figures.gone;
        m_book.remove(id);
        m_desk.forget(id);
    });
    m_lookTimer.setInterval(15000);
    connect(&m_lookTimer, &QTimer::timeout, this, &AlertService::lookAfterCluster);
    m_statsTimer.setInterval(settings.statsEveryS * 1000);
    connect(&m_statsTimer, &QTimer::timeout, this, &AlertService::writeFigures);
}

bool AlertService::start()
{
    if (!m_cty.loadFromResource(QStringLiteral(":/cty.dat"))) {
        qCCritical(lcAlertd) << "cty.dat is not readable";
        return false;
    }
    const int bad = m_book.load();
    if (!m_door.listen(m_settings.address, m_settings.port)) {
        qCCritical(lcAlertd) << "port" << m_settings.port << "is taken";
        return false;
    }
    qCInfo(lcAlertd).noquote() << "started:" << m_book.all().size() << "devices," << bad << "not readable, Apple"
                               << (m_push.appleReady() ? "ready," : "without a key,") << "Google"
                               << (m_push.googleReady() ? "ready" : "without a key");
    if (!m_settings.potaUrl.isEmpty()) {
        m_watch.setParkUrl(QStringLiteral("POTA"), m_settings.potaUrl);
    }
    if (!m_settings.wwffUrl.isEmpty()) {
        m_watch.setParkUrl(QStringLiteral("WWFF"), m_settings.wwffUrl);
    }
    m_watch.setAgent("OksaSDR-Alert");
    m_startMs = m_lastClusterMs = m_lastSpotMs = nowMs();
    m_cpuMsBefore = cpuMs();
    useCluster(0);
    m_lookTimer.start();
    m_statsTimer.start();
    return true;
}

void AlertService::useCluster(int index)
{
    mobile::SpotWatch::Feeds feeds;
    if (!m_settings.clusters.isEmpty()) {
        m_cluster = index % int(m_settings.clusters.size());
        feeds.host = m_settings.clusters.at(m_cluster).first;
        feeds.port = m_settings.clusters.at(m_cluster).second;
        feeds.login = m_settings.login;
        feeds.afterLogin = m_settings.afterLogin;
    }
    feeds.pota = m_settings.pota;
    feeds.wwff = m_settings.wwff;
    m_watch.setFeeds(feeds);
}

// A line that is dead without saying so (a mobile connection whose address
// changed), or a cluster that is down: the next one in the list.
void AlertService::lookAfterCluster()
{
    const qint64 now = nowMs();
    m_desk.tidy(now);
    if (m_settings.clusters.isEmpty()) {
        return;
    }
    m_figures.silentMsMax = std::max(m_figures.silentMsMax, now - m_lastClusterMs);
    if (now - m_lastClusterMs < m_settings.silentMaxS * 1000LL) {
        return;
    }
    const QString before = m_settings.clusters.at(m_cluster).first;
    ++m_figures.clusterTurns;
    m_lastClusterMs = now;   // the next one gets its own time
    // The feeds have to differ for the line to be opened again.
    mobile::SpotWatch::Feeds none = m_watch.feeds();
    none.host.clear();
    m_watch.setFeeds(none);
    useCluster(m_cluster + 1);
    qCWarning(lcAlertd).noquote() << "no spots from" << before << "for" << m_settings.silentMaxS << "s: now"
                                  << m_settings.clusters.at(m_cluster).first;
}

void AlertService::onSpot(const mobile::WatchedSpot& spot)
{
    m_lastSpotMs = nowMs();
    ++m_figures.spots[spot.source];
    if (spot.source == QLatin1String("Cluster") || spot.source == QLatin1String("RBN")) {
        m_figures.silentMsMax = std::max(m_figures.silentMsMax, m_lastSpotMs - m_lastClusterMs);
        m_lastClusterMs = m_lastSpotMs;
    }
    QElapsedTimer t;
    t.start();
    m_desk.judge(spot, QDateTime::currentDateTimeUtc(), [this](const Device& d, const AlertNote& n) {
        ++m_figures.alerts;
        m_push.send(d, n);
    });
    const qint64 us = t.nsecsElapsed() / 1000;
    m_figures.judgeUsMax = std::max(m_figures.judgeUsMax, us);
    m_figures.judgeUsAll += us;
}

bool AlertService::tooMany(const QByteArray& from, bool newDevice)
{
    const qint64 now = nowMs();
    if (m_callers.size() > 20000) {
        m_callers.removeIf([now](const auto& c) { return now - c.value().hourMs > 3600 * 1000LL; });
    }
    Caller& c = m_callers[from];
    if (now - c.hourMs > 3600 * 1000LL) {
        c.hourMs = now;
        c.newInHour = 0;
    }
    if (newDevice) {
        return ++c.newInHour > kNewPerHour;
    }
    if (now - c.minuteMs > 60 * 1000LL) {
        c.minuteMs = now;
        c.inMinute = 0;
    }
    return ++c.inMinute > kPerMinute;
}

HttpReply AlertService::handle(const HttpRequest& r)
{
    ++m_figures.requests;
    if (tooMany(r.from, false)) {
        return refusal(429, QStringLiteral("slow down"));
    }
    // The secret goes with every request: plain http is turned away at once, so
    // that nobody gets used to it.
    if (r.headers.value("x-forwarded-proto") == "http") {
        return refusal(403, QStringLiteral("https only"));
    }
    if (r.path == "/v1/health") {
        const qint64 age = nowMs() - m_lastSpotMs;
        const bool well = age < kDeafMs;
        return json({{QStringLiteral("ok"), well}, {QStringLiteral("spotAgeS"), age / 1000},
                     {QStringLiteral("hearing"), QJsonArray::fromStringList(m_watch.hearing())}},
                    well ? 200 : 503);
    }

    const QList<QByteArray> parts = r.path.split('/');   // "", v1, device, ID, what
    if (parts.size() < 4 || parts.size() > 5 || parts[1] != "v1" || parts[2] != "device" || parts[3].size() != 36) {
        return refusal(404, QStringLiteral("no such place"));
    }
    const QString id = QString::fromLatin1(parts[3]);
    const QByteArray what = parts.size() == 5 ? parts[4] : QByteArray();
    if (what.isEmpty() && r.method == "PUT") {
        return putDevice(id, r);
    }

    const Device* d = m_book.find(id);
    if (what.isEmpty() && r.method == "DELETE") {
        if (!d) {
            return {204, {}};   // off is off
        }
        if (!sameBytes(secretHash(r), d->secretHash)) {
            return refusal(401, QStringLiteral("secret"));
        }
        m_book.remove(id);
        m_desk.forget(id);
        m_testMs.remove(id);
        return {204, {}};
    }
    // Not known and not allowed look the same.
    if (!d || !sameBytes(secretHash(r), d->secretHash)) {
        return refusal(401, QStringLiteral("secret"));
    }
    const qint64 now = nowMs();
    if (what == "recent" && r.method == "GET") {
        return json({{QStringLiteral("alerts"), m_desk.recent(id, now)}});
    }
    if (what == "snooze" && r.method == "POST") {
        const int minutes = std::clamp(QJsonDocument::fromJson(r.body).object().value(QStringLiteral("minutes")).toInt(30), 0, 24 * 60);
        m_desk.snooze(id, now + minutes * 60000LL);
        return json({{QStringLiteral("ok"), true}});
    }
    if (what == "test" && r.method == "POST") {
        if (now - m_testMs.value(id) < kTestEveryMs) {
            return refusal(429, QStringLiteral("wait a little"));
        }
        m_testMs.insert(id, now);
        AlertNote note;
        note.title = QStringLiteral("OksaSDR Alert works");
        note.body = QStringLiteral("This is a test. The stations you hunt call you like this.");
        note.band = QStringLiteral("test");
        note.atMs = now;
        m_push.send(*d, note);
        return json({{QStringLiteral("ok"), true}});
    }
    return refusal(405, QStringLiteral("not this way"));
}

HttpReply AlertService::putDevice(const QString& id, const HttpRequest& r)
{
    const QByteArray hash = secretHash(r);
    if (hash.isEmpty()) {
        return refusal(401, QStringLiteral("secret"));
    }
    const Device* was = m_book.find(id);
    if (was && !sameBytes(hash, was->secretHash)) {
        return refusal(401, QStringLiteral("secret"));
    }
    if (!was && (tooMany(r.from, true) || m_book.all().size() >= kDevicesMax)) {
        return refusal(429, QStringLiteral("too many"));
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &error);
    if (!doc.isObject()) {
        return refusal(400, QStringLiteral("json"));
    }
    QString why;
    std::optional<Device> d = readDevice(id, doc.object(), &why);
    if (!d) {
        // Which part, never the device: a phone whose rules are not taken
        // would otherwise be silent here too.
        qCWarning(lcAlertd).noquote() << "a device's wishes not taken:" << why;
        return refusal(400, why);
    }
    if (!was) {
        qCInfo(lcAlertd).noquote() << "a new device," << d->platform << d->rules.size() << "rules";
    }
    d->secretHash = hash;
    d->contactMs = nowMs();
    if (!m_book.put(*d)) {
        qCWarning(lcAlertd) << "a device could not be written";
        return refusal(503, QStringLiteral("not kept"));
    }
    return json({{QStringLiteral("ok"), true}, {QStringLiteral("rules"), int(d->rules.size())}});
}

void AlertService::writeFigures()
{
    const qint64 now = nowMs();
    m_book.removeOlderThan(now - kForgottenMs);
    m_testMs.removeIf([now](const auto& t) { return now - t.value() > kTestEveryMs; });

    int apple = 0;
    for (const Device& d : m_book.all()) {
        apple += d.platform == QLatin1String("apple") ? 1 : 0;
    }
    int spots = 0;
    for (const int n : std::as_const(m_figures.spots)) {
        spots += n;
    }
    int refused = 0;
    for (const int n : std::as_const(m_figures.refused)) {
        refused += n;
    }
    std::sort(m_figures.delaysMs.begin(), m_figures.delaysMs.end());
    const auto delay = [this](int percent) {
        const QList<qint64>& l = m_figures.delaysMs;
        return l.isEmpty() ? QStringLiteral("") : QString::number(l.at(std::min(l.size() - 1, l.size() * percent / 100)));
    };
    const qint64 cpu = cpuMs();
    const QList<QPair<const char*, QString>> row{
        {"time", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"up_s", QString::number((now - m_startMs) / 1000)},
        {"apple", QString::number(apple)},
        {"google", QString::number(m_book.all().size() - apple)},
        {"cluster", QString::number(m_figures.spots.value(QStringLiteral("Cluster")))},
        {"rbn", QString::number(m_figures.spots.value(QStringLiteral("RBN")))},
        {"pota", QString::number(m_figures.spots.value(QStringLiteral("POTA")))},
        {"wwff", QString::number(m_figures.spots.value(QStringLiteral("WWFF")))},
        {"alerts", QString::number(m_figures.alerts)},
        {"sent_apple", QString::number(m_figures.accepted.value(QStringLiteral("apple")))},
        {"sent_google", QString::number(m_figures.accepted.value(QStringLiteral("google")))},
        {"refused", QString::number(refused)},
        {"gone", QString::number(m_figures.gone)},
        {"delay_ms_50", delay(50)},
        {"delay_ms_95", delay(95)},
        {"judge_us_mean", QString::number(spots > 0 ? m_figures.judgeUsAll / spots : 0)},
        {"judge_us_max", QString::number(m_figures.judgeUsMax)},
        {"silent_s_max", QString::number(m_figures.silentMsMax / 1000)},
        {"cluster_turns", QString::number(m_figures.clusterTurns)},
        {"requests", QString::number(m_figures.requests)},
        {"rss_kb", QString::number(residentKb())},
        {"cpu_ms", QString::number(cpu - m_cpuMsBefore)}};
    m_cpuMsBefore = cpu;

    QFile f(m_settings.dataFolder + QStringLiteral("/figures-")
            + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM")) + QStringLiteral(".csv"));
    const bool fresh = !f.exists();
    if (f.open(QIODevice::Append)) {
        QStringList names, values;
        for (const auto& [name, value] : row) {
            names << QString::fromLatin1(name);
            values << value;
        }
        if (fresh) {
            f.write((names.join(QLatin1Char(',')) + QLatin1Char('\n')).toLatin1());
        }
        f.write((values.join(QLatin1Char(',')) + QLatin1Char('\n')).toLatin1());
    }
    m_figures = {};
}

} // namespace AetherSDR::alertd
