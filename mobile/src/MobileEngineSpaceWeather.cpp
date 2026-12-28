// Roadmap 485 (Vesa Laulumaa OH6HPS, KP18PM, the auroral zone; "485 ok", the
// user 2026-12-22): a space-weather line on the FTx tab. In the auroral zone
// the global Kp says little (21 Dec 18-21 UTC Kp 2 while the local K was 5,
// the evenings when 160 / 80 m should be best and auroral absorption closes
// them), so the line shows:
//   K now/before  the local K, estimated from the Kiruna magnetometer's
//                 1-minute data (IRF, CC BY 4.0) by the range method with
//                 Kiruna's own scale (K9 1500 nT) over the UTC 3-hour period
//                 so far, and the period before; only within ~1200 km of
//                 Kiruna, where it says something about the user's sky
//   Kp            NOAA SWPC's estimated planetary K (1-minute product)
//   MUF a/b       MUF(3000) of the nearest fresh ionosonde and of one about
//                 1500 km toward the equator (KC2G's stations.json, from GIRO
//                 and INGV), the path a 160 / 80 / 40 m QSO's hop lands on
//   age           of the oldest number shown
// and in a disturbance what it means for the radio. Off at first; nothing is
// fetched while it is off, while the FTx tab is not shown or the app is in
// the background. The locator never leaves the device (the files are fetched
// whole).
#include "MobileEngine.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimeZone>
#include <QTimer>
#include <QtMath>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

const char kMagUrl[] = "https://www2.irf.se/maggraphs/rt_iaga_secondary.txt";
const char kKpUrl[] = "https://services.swpc.noaa.gov/json/planetary_k_index_1m.json";
const char kStationsUrl[] = "https://prop.kc2g.com/api/stations.json";
constexpr qint64 kFetchMs = 10 * 60 * 1000;
constexpr double kKirunaLat = 67.84;
constexpr double kKirunaLon = 20.42;
constexpr double kLocalKMaxKm = 1200.0;
constexpr qint64 kMagFreshMs = 45 * 60 * 1000;
constexpr qint64 kKpFreshMs = 30 * 60 * 1000;
constexpr qint64 kIonoFreshMs = 90 * 60 * 1000;
// Kiruna's K scale (K9 = 1500 nT), as IRF's own K list and Vesa's tool.
constexpr double kKirunaLimits[10] = {0, 15, 30, 60, 120, 210, 360, 600, 990, 1500};

int kFromRange(double range)
{
    int k = 0;
    for (int i = 0; i < 10; ++i) {
        if (range >= kKirunaLimits[i]) {
            k = i;
        }
    }
    return k;
}

bool swGridCentre(const QString& g, double& lat, double& lon)
{
    const QString grid = g.trimmed().toUpper();
    if (grid.size() < 4 || grid[0] < QLatin1Char('A') || grid[0] > QLatin1Char('R') || grid[1] < QLatin1Char('A')
        || grid[1] > QLatin1Char('R') || !grid[2].isDigit() || !grid[3].isDigit()) {
        return false;
    }
    lon = (grid[0].unicode() - 'A') * 20.0 - 180.0 + grid[2].digitValue() * 2.0 + 1.0;
    lat = (grid[1].unicode() - 'A') * 10.0 - 90.0 + grid[3].digitValue() * 1.0 + 0.5;
    return true;
}

double swDistanceKm(double lat1, double lon1, double lat2, double lon2)
{
    const double p1 = qDegreesToRadians(lat1), p2 = qDegreesToRadians(lat2);
    const double dp = p2 - p1, dl = qDegreesToRadians(lon2 - lon1);
    const double a = std::sin(dp / 2) * std::sin(dp / 2) + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
    return 6371.0 * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

QString ageText(qint64 ms)
{
    const qint64 min = std::max<qint64>(0, ms / 60000);
    return min < 120 ? QStringLiteral("%1 min").arg(min) : QStringLiteral("%1 h").arg(min / 60);
}

} // namespace

bool MobileEngine::spaceWeatherOn() const
{
    return AppSettings::instance().value(QStringLiteral("MobileSpaceWeather"), QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setSpaceWeatherOn(bool on)
{
    if (on == spaceWeatherOn()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileSpaceWeather"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "Space weather line:" << (on ? "on" : "off");
    emit spaceWeatherChanged();
    updateSpaceWeather();
}

void MobileEngine::spaceWeatherViewer(bool shown)
{
    m_swViewers = std::max(0, m_swViewers + (shown ? 1 : -1));
    updateSpaceWeather();
}

bool MobileEngine::spaceWeatherWanted() const
{
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    const bool inView = state == Qt::ApplicationActive || state == Qt::ApplicationInactive;
    // 486: Band conditions › Both takes the local K for its low-band words.
    return inView && !m_outOfView && ((spaceWeatherOn() && m_swViewers > 0) || (bandConditions() == 3 && m_connected));
}

namespace {
// The sun's elevation (degrees) at a place now: NOAA's short formula.
double sunElevation(double lat, double lon, qint64 ms)
{
    const double d = ms / 86400000.0 - 10957.5;  // days since J2000.0
    const double g = qDegreesToRadians(std::fmod(357.529 + 0.98560028 * d, 360.0));
    const double q = std::fmod(280.459 + 0.98564736 * d, 360.0);
    const double L = qDegreesToRadians(q + 1.915 * std::sin(g) + 0.020 * std::sin(2 * g));
    const double e = qDegreesToRadians(23.439 - 0.00000036 * d);
    const double ra = std::atan2(std::cos(e) * std::sin(L), std::cos(L));
    const double dec = std::asin(std::sin(e) * std::sin(L));
    const double gmst = std::fmod(18.697374558 + 24.06570982441908 * d, 24.0);
    const double ha = qDegreesToRadians(gmst * 15.0 + lon) - ra;
    const double la = qDegreesToRadians(lat);
    return qRadiansToDegrees(std::asin(std::sin(la) * std::sin(dec) + std::cos(la) * std::cos(dec) * std::cos(ha)));
}
}

// Roadmap 517 (the user on the iPad, 2026-12-24: the buttons said
// "aurora" while the line said "unsettled"): one local K for both. The
// previous 3-hour block counts only during the current block's first hour
// of data (a block just begun has few minutes and reads low); after that
// the current block's K. -1 without fresh data.
int MobileEngine::localK() const
{
    if (m_swKNow < 0) {
        return -1;
    }
    const bool young = m_swKNowStartMs > 0 && m_swMagLastMs - m_swKNowStartMs < 60LL * 60 * 1000;
    return young && m_swKPrev > m_swKNow ? m_swKPrev : m_swKNow;
}

// Roadmap 486: a word per band from the same data as 485 and 463. 20 m and
// up from the MUF over the station (KC2G's map, 463): up to the band's FT8
// frequency good, up to 1.15x fair, up to 1.3x poor, above closed. 160-60 m
// from the local K (Kiruna near it, else Kp): 0-2 good, 3 fair, 4 poor, 5+
// aurora; daylight at the station takes them down (the D layer: 160 m two
// steps, 80 and 60 m one). 40 and 30 m the worse of the two. 6 m: aurora at
// K 5+, else by the MUF. Stations heard on a band (463) make it at least fair.
QVariantMap MobileEngine::bandEstimates() const
{
    QVariantMap out;
    if (bandConditions() != 3) {
        return out;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    double lat = 0.0, lon = 0.0;
    const bool located = swGridCentre(myGrid(), lat, lon);
    const bool nearKiruna = located && swDistanceKm(lat, lon, kKirunaLat, kKirunaLon) <= kLocalKMaxKm;
    int k = -1;
    if (nearKiruna && m_swKNow >= 0 && now - m_swMagLastMs <= kMagFreshMs) {
        k = localK();
    } else if (m_swKp >= 0.0 && now - m_swKpMs <= kKpFreshMs) {
        k = int(std::lround(m_swKp));
    }
    const bool day = located && sunElevation(lat, lon, now) > 0.0;
    const bool mufOk = bandMufFresh() && m_bandMuf > 0.0;
    static const char* const kWords[] = {"good", "fair", "poor", "closed"};
    auto byMuf = [&](double ft8) -> int {
        if (!mufOk) return -1;
        return ft8 <= m_bandMuf ? 0 : ft8 <= m_bandMuf * 1.15 ? 1 : ft8 <= m_bandMuf * 1.3 ? 2 : 3;
    };
    // 0..3 as kWords, 4 aurora.
    auto byK = [&](int steps) -> int {
        if (k < 0) return -1;
        if (k >= 5) return 4;
        const int base = k <= 2 ? 0 : k == 3 ? 1 : 2;
        return std::min(3, base + (day ? steps : 0));
    };
    const struct { const char* band; double ft8; int kind; int daySteps; } bands[] = {
        {"160m", 1.840, 0, 2}, {"80m", 3.573, 0, 1}, {"60m", 5.357, 0, 1}, {"40m", 7.074, 1, 0}, {"30m", 10.136, 1, 0},
        {"20m", 14.074, 2, 0}, {"17m", 18.100, 2, 0}, {"15m", 21.074, 2, 0}, {"12m", 24.915, 2, 0}, {"10m", 28.074, 2, 0},
        {"6m", 50.313, 3, 0}};
    for (const auto& b : bands) {
        int g = -1;
        if (b.kind == 0) {
            g = byK(b.daySteps);
        } else if (b.kind == 1) {
            const int a = byK(0), m = byMuf(b.ft8);
            g = a == 4 ? 4 : std::max(a, m);
        } else if (b.kind == 2) {
            g = byMuf(b.ft8);
        } else {
            g = k >= 5 ? 4 : byMuf(b.ft8);
        }
        const int heard = m_bandStations.value(QString::fromLatin1(b.band)).toInt();
        if (heard > 0 && g >= 2 && g != 4) {
            g = 1;
        }
        if (g >= 0) {
            out.insert(QString::fromLatin1(b.band), g == 4 ? QStringLiteral("aurora") : QString::fromLatin1(kWords[g]));
        }
    }
    return out;
}

void MobileEngine::updateSpaceWeather()
{
    if (!spaceWeatherWanted()) {
        m_swTimer.stop();
        return;
    }
    if (!m_swTimer.isActive()) {
        m_swTimer.setInterval(int(kFetchMs));
        disconnect(&m_swTimer, nullptr, this, nullptr);
        connect(&m_swTimer, &QTimer::timeout, this, [this] { updateSpaceWeather(); });
        m_swTimer.start();
    }
    if (m_swFetchedMs == 0 || QDateTime::currentMSecsSinceEpoch() - m_swFetchedMs >= kFetchMs - 30 * 1000) {
        fetchSpaceWeather();
    } else {
        evaluateSpaceWeather();
    }
}

void MobileEngine::fetchSpaceWeather()
{
    if (m_swPending > 0) {
        return;
    }
    if (!m_swNet) {
        m_swNet = new QNetworkAccessManager(this);
    }
    m_swFetchedMs = QDateTime::currentMSecsSinceEpoch();
    const QString agent = QStringLiteral("OksaSDR/%1 (+https://github.com/OH6OKSA/OksaSDR)").arg(QGuiApplication::applicationVersion());
    auto request = [&](const char* url) {
        QNetworkRequest req{QUrl(QString::fromLatin1(url))};
        req.setTransferTimeout(30000);
        req.setHeader(QNetworkRequest::UserAgentHeader, agent);
        return req;
    };
    auto done = [this] {
        if (--m_swPending == 0) {
            evaluateSpaceWeather();
        }
    };
    m_swPending = 3;

    // The Kiruna magnetometer: today's 1-minute data (IAGA-2002), asked only
    // when changed since the last read.
    QNetworkRequest mag = request(kMagUrl);
    if (!m_swMagLastModified.isEmpty()) {
        mag.setRawHeader("If-Modified-Since", m_swMagLastModified);
    }
    QNetworkReply* r1 = m_swNet->get(mag);
    connect(r1, &QNetworkReply::finished, this, [this, r1, done] {
        r1->deleteLater();
        const int status = r1->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            struct Sample { qint64 ms; double x; double y; };
            QList<Sample> samples;
            const QList<QByteArray> lines = r1->readAll().split('\n');
            for (const QByteArray& raw : lines) {
                if (!raw.startsWith("20")) {
                    continue;
                }
                const QList<QByteArray> p = raw.simplified().split(' ');
                if (p.size() < 5) {
                    continue;
                }
                bool okx = false, oky = false;
                const double x = p.at(3).toDouble(&okx), y = p.at(4).toDouble(&oky);
                if (!okx || !oky || std::abs(x) >= 99999.0 || std::abs(y) >= 99999.0) {
                    continue;
                }
                const QDateTime t = QDateTime::fromString(QString::fromLatin1(p.at(0) + ' ' + p.at(1).left(8)),
                                                          QStringLiteral("yyyy-MM-dd HH:mm:ss"));
                if (!t.isValid()) {
                    continue;
                }
                samples.append({QDateTime(t.date(), t.time(), QTimeZone::UTC).toMSecsSinceEpoch(), x, y});
            }
            if (!samples.isEmpty()) {
                const qint64 last = samples.last().ms;
                const qint64 dayStart = last - last % (24LL * 3600 * 1000);
                const qint64 curStart = last - (last - dayStart) % (3LL * 3600 * 1000);
                const qint64 prevStart = curStart - 3LL * 3600 * 1000;
                auto rangeOf = [&](qint64 from, qint64 to, int* n) {
                    double xmin = 1e9, xmax = -1e9, ymin = 1e9, ymax = -1e9;
                    *n = 0;
                    for (const Sample& s : samples) {
                        if (s.ms < from || s.ms >= to) {
                            continue;
                        }
                        ++*n;
                        xmin = std::min(xmin, s.x); xmax = std::max(xmax, s.x);
                        ymin = std::min(ymin, s.y); ymax = std::max(ymax, s.y);
                    }
                    return *n >= 5 ? std::max(xmax - xmin, ymax - ymin) : -1.0;
                };
                int nCur = 0, nPrev = 0;
                const double cur = rangeOf(curStart, last + 1, &nCur);
                const double prev = prevStart >= dayStart ? rangeOf(prevStart, curStart, &nPrev) : -1.0;
                m_swKNow = cur >= 0 ? kFromRange(cur) : -1;
                m_swKRangeNow = std::max(0.0, cur);
                m_swKPrev = prev >= 0 ? kFromRange(prev) : -1;
                m_swMagLastMs = last;
                m_swKNowStartMs = curStart;
                m_swMagLastModified = r1->rawHeader("Last-Modified");
            }
        } else if (status != 304) {
            qCInfo(lcMobile).noquote() << "Space weather: Kiruna's magnetometer not read:" << status << r1->errorString();
        }
        done();
    });

    // Kp: NOAA SWPC's estimated planetary K, the newest minute.
    QNetworkReply* r2 = m_swNet->get(request(kKpUrl));
    connect(r2, &QNetworkReply::finished, this, [this, r2, done] {
        r2->deleteLater();
        const QJsonArray rows = QJsonDocument::fromJson(r2->readAll()).array();
        if (!rows.isEmpty()) {
            const QJsonObject last = rows.last().toObject();
            const QDateTime t = QDateTime::fromString(last.value(QLatin1String("time_tag")).toString(), Qt::ISODate);
            m_swKp = last.value(QLatin1String("estimated_kp")).toDouble(-1.0);
            m_swKpMs = t.isValid() ? QDateTime(t.date(), t.time(), QTimeZone::UTC).toMSecsSinceEpoch() : 0;
        } else {
            qCInfo(lcMobile).noquote() << "Space weather: NOAA's Kp not read:" << r2->errorString();
        }
        done();
    });

    // MUF: KC2G's ionosonde stations (their newest reading each).
    QNetworkReply* r3 = m_swNet->get(request(kStationsUrl));
    connect(r3, &QNetworkReply::finished, this, [this, r3, done] {
        r3->deleteLater();
        const QJsonArray rows = QJsonDocument::fromJson(r3->readAll()).array();
        if (!rows.isEmpty()) {
            QList<SwStation> list;
            for (const QJsonValue& v : rows) {
                const QJsonObject o = v.toObject();
                const QJsonObject st = o.value(QLatin1String("station")).toObject();
                const double mufd = o.value(QLatin1String("mufd")).toDouble(0.0);
                const double cs = o.value(QLatin1String("cs")).toDouble(0.0);
                const QDateTime t = QDateTime::fromString(o.value(QLatin1String("time")).toString(), Qt::ISODate);
                if (mufd <= 0.0 || cs <= 0.0 || !t.isValid()) {
                    continue;
                }
                SwStation s;
                s.name = st.value(QLatin1String("name")).toString();
                s.lat = st.value(QLatin1String("latitude")).toVariant().toDouble();
                s.lon = st.value(QLatin1String("longitude")).toVariant().toDouble();
                if (s.lon > 180.0) {
                    s.lon -= 360.0;
                }
                s.mufd = mufd;
                s.ms = QDateTime(t.date(), t.time(), QTimeZone::UTC).toMSecsSinceEpoch();
                list.append(s);
            }
            if (!list.isEmpty()) {
                m_swStations = list;
            }
        } else {
            qCInfo(lcMobile).noquote() << "Space weather: KC2G's stations not read:" << r3->errorString();
        }
        done();
    });
}

void MobileEngine::evaluateSpaceWeather()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    double lat = 0.0, lon = 0.0;
    const bool located = swGridCentre(myGrid(), lat, lon);
    QVariantMap m;
    QStringList parts;
    qint64 oldest = 0;
    auto older = [&](qint64 ms) { oldest = oldest == 0 ? ms : std::min(oldest, ms); };

    // Local K: near Kiruna only, and only while its data is fresh.
    const bool nearKiruna = located && swDistanceKm(lat, lon, kKirunaLat, kKirunaLon) <= kLocalKMaxKm;
    const bool kLocal = nearKiruna && m_swKNow >= 0 && now - m_swMagLastMs <= kMagFreshMs;
    auto kHtml = [](int k) {
        const QString t = QString::number(k);
        return k >= 5 ? QStringLiteral("<font color='#ff5a5f'><b>%1</b></font>").arg(t)
             : k == 4 ? QStringLiteral("<font color='#ffa726'><b>%1</b></font>").arg(t)
                      : t;
    };
    // Roadmap 517: the K now, and the block before only when it was worse
    // ("K 4, 6 earlier"); the words below go by the same K as the buttons.
    const int kEff = kLocal ? localK() : -1;
    if (kLocal) {
        parts << (m_swKPrev > m_swKNow ? tr("K %1, %2 earlier").arg(kHtml(m_swKNow), kHtml(m_swKPrev))
                                       : QStringLiteral("K %1").arg(kHtml(m_swKNow)));
        older(m_swMagLastMs);
    }
    const bool kpFresh = m_swKp >= 0.0 && now - m_swKpMs <= kKpFreshMs;
    if (kpFresh) {
        const QString kp = QString::number(m_swKp, 'f', 1);
        parts << QStringLiteral("Kp %1").arg(m_swKp >= 5.0 ? QStringLiteral("<font color='#ff5a5f'><b>%1</b></font>").arg(kp)
                                           : m_swKp >= 4.0 ? QStringLiteral("<font color='#ffa726'><b>%1</b></font>").arg(kp)
                                                           : kp);
        if (!kLocal) {
            older(m_swKpMs);
        }
    }
    // MUF: the nearest fresh ionosonde (within 2000 km) and one 900-2500 km
    // toward the equator, closest to 1500 km.
    const SwStation* nearSt = nullptr;
    const SwStation* farSt = nullptr;
    double nearKm = 1e9, farScore = 1e9, farKm = 0.0;
    if (located) {
        for (const SwStation& s : m_swStations) {
            if (now - s.ms > kIonoFreshMs) {
                continue;
            }
            const double d = swDistanceKm(lat, lon, s.lat, s.lon);
            if (d < nearKm && d <= 2000.0) {
                nearKm = d;
                nearSt = &s;
            }
            const bool equatorward = lat >= 0 ? s.lat < lat - 4.0 : s.lat > lat + 4.0;
            if (equatorward && d >= 900.0 && d <= 2500.0 && std::abs(d - 1500.0) < farScore) {
                farScore = std::abs(d - 1500.0);
                farSt = &s;
                farKm = d;
            }
        }
    }
    auto mufHtml = [](double f) {
        const QString t = QString::number(f, 'f', 1);
        return f >= 14.1 ? QStringLiteral("<font color='#3fb950'>%1</font>").arg(t) : t;
    };
    if (nearSt || farSt) {
        parts << QStringLiteral("MUF %1/%2").arg(nearSt ? mufHtml(nearSt->mufd) : QStringLiteral("–"),
                                                 farSt ? mufHtml(farSt->mufd) : QStringLiteral("–"));
        if (nearSt) older(nearSt->ms);
        if (farSt) older(farSt->ms);
    }
    // Roadmap 510 (Ranjith Unnikrishnan, Kerala; the user's A, 2026-12-23):
    // no fresh ionosonde near (the nearest to Trivandrum 2947 km away), the
    // MUF over the locator from KC2G's map, the one Band conditions › MUF
    // reads, marked "map"; the map is fetched for the line only then.
    const bool needMap = located && !nearSt && !farSt && m_swFetchedMs > 0;
    if (needMap != m_swNeedsMap) {
        m_swNeedsMap = needMap;
        qCInfo(lcMobile).noquote() << (needMap ? "Space weather: no ionosonde near: the MUF from KC2G's map"
                                               : "Space weather: an ionosonde near: no map needed for the line");
        QTimer::singleShot(0, this, [this] { updateBandMuf(); });
    }
    const bool mapMuf = needMap && bandMufFresh() && m_bandMuf > 0.0;
    if (mapMuf) {
        parts << QStringLiteral("MUF %1 map").arg(mufHtml(m_bandMuf));
        older(m_bandMufAtMs);
    }
    if (!parts.isEmpty() && oldest > 0) {
        parts << ageText(now - oldest);
    }
    // In a disturbance: what it means for the radio.
    QString words;
    if (kLocal && kEff >= 5) {
        words = tr("aurora: 160 and 80 m absorbed");
    } else if (kLocal && kEff == 4) {
        words = tr("unsettled: 160 and 80 m may fade");
    } else if (kpFresh && m_swKp >= 5.0) {
        words = tr("storm: HF fades, polar paths closed");
    }
    if (!words.isEmpty()) {
        parts << words;
    }
    m.insert(QStringLiteral("text"), parts.join(QStringLiteral(" · ")));
    m.insert(QStringLiteral("kNow"), kLocal ? m_swKNow : -1);
    m.insert(QStringLiteral("kPrev"), kLocal ? m_swKPrev : -1);
    m.insert(QStringLiteral("kp"), kpFresh ? m_swKp : -1.0);
    m.insert(QStringLiteral("mufNear"), nearSt ? nearSt->mufd : 0.0);
    m.insert(QStringLiteral("mufNearName"), nearSt ? nearSt->name : QString());
    m.insert(QStringLiteral("mufNearKm"), nearSt ? qRound(nearKm) : 0);
    m.insert(QStringLiteral("mufFar"), farSt ? farSt->mufd : 0.0);
    m.insert(QStringLiteral("mufFarName"), farSt ? farSt->name : QString());
    m.insert(QStringLiteral("mufFarKm"), farSt ? qRound(farKm) : 0);
    m.insert(QStringLiteral("mufMap"), mapMuf ? m_bandMuf : 0.0);
    m.insert(QStringLiteral("words"), words);
    m.insert(QStringLiteral("located"), located);
    m.insert(QStringLiteral("nearKiruna"), nearKiruna);
    emit bandEstimatesChanged();
    if (m != m_swState) {
        m_swState = m;
        qCInfo(lcMobile).noquote() << "Space weather:" << QString(m.value(QStringLiteral("text")).toString()).remove(QRegularExpression(QStringLiteral("<[^>]*>")));
        emit spaceWeatherChanged();
    }
}

void MobileEngine::setTestSpaceWeather(int kNow, int kPrev, double kp, int blockMin)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_swKNow = kNow;
    m_swKPrev = kPrev;
    m_swMagLastMs = now - 2 * 60 * 1000;
    m_swKNowStartMs = blockMin >= 0 ? m_swMagLastMs - blockMin * 60LL * 1000 : now - now % (3LL * 3600 * 1000);
    m_swKp = kp;
    m_swKpMs = now - 60 * 1000;
    m_swFetchedMs = now;
    evaluateSpaceWeather();
}

void MobileEngine::showSpaceWeatherSources()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    auto utc = [](qint64 ms) { return QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC).toString(QStringLiteral("HH:mm")); };
    QStringList lines;
    const QVariantMap& m = m_swState;
    if (m.value(QStringLiteral("kNow")).toInt() >= 0) {
        lines << tr("K: Kiruna magnetometer (IRF, CC BY 4.0), the 3-hour range now (%1 nT since %2 UTC) and the period before, Kiruna's scale; data %3 UTC")
                     .arg(qRound(m_swKRangeNow)).arg(utc(m_swKNowStartMs), utc(m_swMagLastMs));
    } else if (m.value(QStringLiteral("located")).toBool() && !m.value(QStringLiteral("nearKiruna")).toBool()) {
        lines << tr("K: shown near Kiruna only (within 1200 km), where its magnetometer tells about your sky");
    }
    if (m.value(QStringLiteral("kp")).toDouble() >= 0.0) {
        lines << tr("Kp: NOAA SWPC, estimated, %1 UTC").arg(utc(m_swKpMs));
    }
    if (!m.value(QStringLiteral("mufNearName")).toString().isEmpty()) {
        lines << tr("MUF near: %1, %2 km (KC2G: GIRO / INGV ionosondes)").arg(m.value(QStringLiteral("mufNearName")).toString())
                     .arg(m.value(QStringLiteral("mufNearKm")).toInt());
    }
    if (!m.value(QStringLiteral("mufFarName")).toString().isEmpty()) {
        lines << tr("MUF toward the equator: %1, %2 km").arg(m.value(QStringLiteral("mufFarName")).toString())
                     .arg(m.value(QStringLiteral("mufFarKm")).toInt());
    }
    if (m.value(QStringLiteral("mufMap")).toDouble() > 0.0) {
        lines << tr("MUF: KC2G's map over %1 (no ionosonde within 2000 km), %2 UTC").arg(myGrid().left(4).toUpper(), utc(m_bandMufAtMs));
    }
    if (!m.value(QStringLiteral("located")).toBool()) {
        lines << tr("No locator: Radio Setup › Logging › Station");
    }
    if (lines.isEmpty()) {
        lines << tr("Space weather: nothing read yet");
    }
    Q_UNUSED(now);
    setLastError(lines.join(QLatin1Char('\n')));
}

} // namespace AetherSDR::mobile
