// Roadmap 463 (Vesa Laulumaa OH6HPS, the look agreed 2026-12-21, his rules
// of 2026-12-22): conditions in the band buttons. Stations: how many stations
// receivers within the user's radius of this station heard on each band in
// the last 15 minutes, from PSK Reporter's live feed, the connection Spots
// and Heard me already use (one per device, filtered to the four-character
// squares the radius touches, as the feed asks), and how many receivers
// those were. MUF: the maximum usable frequency (MUF(3000)) over the
// station, read off KC2G's MUF map (prop.kc2g.com, Andrew Rodland KC2G, from
// GIRO and INGV ionosonde data; the user, 2026-12-22: without waiting for
// KC2G's answer): the whole map is fetched, so the locator never leaves the
// device; only a map at most 90 minutes old counts.

#include "MobileEngine.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QtMath>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QTimer>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kCondWindowMs = 15 * 60 * 1000;
constexpr qint64 kCondWarmUpMs = 5 * 60 * 1000;
constexpr qint64 kMufFreshMs = 90 * 60 * 1000;
// The user, 2026-12-22: 500 km is surely enough, and about 100 km is
// realistic as the default ("300 km päässä oleva asema ei välttämättä myöskään
// kerro mitään kelistä"); 500 km is about 85 squares at 60° N. Down to
// 10 km for crowded areas (roadmap 493, the user: "ajattele vaikka kiina tai
// japani"), as exact as the station's own locator.
constexpr int kRadiusMinKm = 10;
constexpr int kRadiusMaxKm = 500;
constexpr int kRadiusDefaultKm = 100;

// A locator's centre (4 or 6 characters); false for anything else.
bool gridCentre(const QString& g, double& lat, double& lon)
{
    const QString grid = g.trimmed().toUpper();
    if (grid.size() < 4 || grid[0] < QLatin1Char('A') || grid[0] > QLatin1Char('R') || grid[1] < QLatin1Char('A')
        || grid[1] > QLatin1Char('R') || !grid[2].isDigit() || !grid[3].isDigit()) {
        return false;
    }
    lon = (grid[0].unicode() - 'A') * 20.0 - 180.0 + grid[2].digitValue() * 2.0;
    lat = (grid[1].unicode() - 'A') * 10.0 - 90.0 + grid[3].digitValue() * 1.0;
    if (grid.size() >= 6 && grid[4] >= QLatin1Char('A') && grid[4] <= QLatin1Char('X') && grid[5] >= QLatin1Char('A')
        && grid[5] <= QLatin1Char('X')) {
        lon += (grid[4].unicode() - 'A') * (2.0 / 24.0) + 1.0 / 24.0;
        lat += (grid[5].unicode() - 'A') * (1.0 / 24.0) + 0.5 / 24.0;
    } else {
        lon += 1.0;
        lat += 0.5;
    }
    return true;
}

double distanceKm(double lat1, double lon1, double lat2, double lon2)
{
    const double p1 = qDegreesToRadians(lat1), p2 = qDegreesToRadians(lat2);
    const double dp = p2 - p1, dl = qDegreesToRadians(lon2 - lon1);
    const double a = std::sin(dp / 2) * std::sin(dp / 2) + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
    return 6371.0 * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

// A compound call's longest part (OH6OKSA/P -> OH6OKSA), as the spot feeds'.
QString callBase(const QString& call)
{
    QString best;
    for (const QString& p : call.section(QLatin1Char('-'), 0, 0).trimmed().toUpper().split(QLatin1Char('/'))) {
        if (p.size() > best.size()) {
            best = p;
        }
    }
    return best;
}
} // namespace

// Off (0), Stations (1), MUF (2), Both (3).
constexpr int kBandConditionsMax = 3;

int MobileEngine::bandConditions() const
{
    return qBound(0, AppSettings::instance().value(QStringLiteral("MobileBandConditions"), QStringLiteral("0")).toInt(),
                  kBandConditionsMax);
}

void MobileEngine::setBandConditions(int mode)
{
    mode = qBound(0, mode, kBandConditionsMax);
    if (mode == bandConditions()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileBandConditions"), QString::number(mode));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "Band conditions:" << (mode == 0 ? "off" : mode == 1 ? "stations" : mode == 2 ? "MUF" : "both");
    emit bandConditionsChanged();
    emit bandEstimatesChanged();
    updatePskFeed();
    updateSpaceWeather();
}

int MobileEngine::bandConditionsRadius() const
{
    const int km = AppSettings::instance().value(QStringLiteral("MobileBandConditionsRadius"), QString::number(kRadiusDefaultKm)).toInt();
    return qBound(kRadiusMinKm, km, kRadiusMaxKm);
}

void MobileEngine::setBandConditionsRadius(int km)
{
    km = qBound(kRadiusMinKm, (km + 5) / 10 * 10, kRadiusMaxKm);
    if (km == bandConditionsRadius()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileBandConditionsRadius"), QString::number(km));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "Band conditions: radius" << km << "km";
    emit bandConditionsChanged();
    updatePskFeed();
}

bool MobileEngine::bandMufFresh() const
{
    return m_bandMuf > 0.0 && m_bandMufAtMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_bandMufAtMs <= kMufFreshMs;
}

void MobileEngine::setTestBandMuf(double mhz)
{
    // A test value stays until bandmuf 0: KC2G's map does not replace it.
    m_mufTest = mhz > 0.0;
    m_bandMuf = mhz > 0.0 ? mhz : 0.0;
    m_bandMufAtMs = mhz > 0.0 ? QDateTime::currentMSecsSinceEpoch() : 0;
    qCInfo(lcMobile).noquote() << "Band conditions: test MUF" << m_bandMuf;
    emit bandMufChanged();
    emit bandEstimatesChanged();
}

namespace {
constexpr qint64 kMufFetchMs = 15 * 60 * 1000;
constexpr const char* kMufUrl = "https://prop.kc2g.com/renders/current/mufd-normal-now.geojson";

// A point on a plane round (lat0, lon0), in km: near enough for telling
// how far the map's contour lines are from the station.
QPointF mufPlane(double lat0, double lon0, double lat, double lon)
{
    const double dLon = std::remainder(lon - lon0, 360.0);
    return {dLon * std::cos(qDegreesToRadians(lat0)) * 111.2, (lat - lat0) * 111.2};
}

// The distance from the origin to segment a-b, and its nearest point.
double nearOrigin(const QPointF& a, const QPointF& b, QPointF& at)
{
    const double dx = b.x() - a.x(), dy = b.y() - a.y();
    const double len = dx * dx + dy * dy;
    const double t = len <= 0.0 ? 0.0 : std::clamp(-(a.x() * dx + a.y() * dy) / len, 0.0, 1.0);
    at = QPointF(a.x() + t * dx, a.y() + t * dy);
    return std::hypot(at.x(), at.y());
}

// Whether segments p1-p2 and q1-q2 cross.
bool crosses(const QPointF& p1, const QPointF& p2, const QPointF& q1, const QPointF& q2)
{
    const auto side = [](const QPointF& a, const QPointF& b, const QPointF& c) {
        return (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
    };
    return (side(q1, q2, p1) > 0) != (side(q1, q2, p2) > 0) && (side(p1, p2, q1) > 0) != (side(p1, p2, q2) > 0);
}
} // namespace

// The map's lines are contours at fixed levels (5.3, 7.0, 10.1, 14.0, 18.0,
// 21.0, 24.8, 28.0 MHz on 2026-12-22, the bands' own edges). The station lies
// between the nearest line and the nearest line of the next level up or down,
// whichever it reaches without crossing a line of the nearest one's level;
// the MUF is interpolated between the two by distance.
double MobileEngine::mufAtPoint(const QList<MufContour>& contours, double lat, double lon, QString* how)
{
    struct Line {
        int index;
        QList<QPointF> pts;
    };
    struct Near {
        double d{-1.0};
        QPointF at;
    };
    QList<Line> lines;
    QHash<int, double> level;
    QHash<int, Near> nearest;
    // A segment that jumps across the plane (the date line, the far side of
    // the globe) is no segment here.
    const auto usable = [](const QPointF& a, const QPointF& b) { return std::abs(a.x() - b.x()) < 5000.0; };
    for (const MufContour& c : contours) {
        Line line{c.index, {}};
        line.pts.reserve(c.points.size());
        for (const QPointF& p : c.points) {
            line.pts << mufPlane(lat, lon, p.y(), p.x());
        }
        level.insert(c.index, c.value);
        for (int k = 0; k + 1 < line.pts.size(); ++k) {
            if (!usable(line.pts.at(k), line.pts.at(k + 1))) {
                continue;
            }
            QPointF at;
            const double d = nearOrigin(line.pts.at(k), line.pts.at(k + 1), at);
            Near& n = nearest[c.index];
            if (n.d < 0.0 || d < n.d) {
                n.d = d;
                n.at = at;
            }
        }
        lines << line;
    }
    for (auto it = nearest.begin(); it != nearest.end();) {
        it = it.value().d < 0.0 ? nearest.erase(it) : std::next(it);
    }
    if (nearest.isEmpty()) {
        return 0.0;
    }
    int i1 = nearest.begin().key();
    for (auto it = nearest.cbegin(); it != nearest.cend(); ++it) {
        if (it.value().d < nearest.value(i1).d) {
            i1 = it.key();
        }
    }
    const auto clear = [&](const QPointF& to) {
        for (const Line& line : lines) {
            if (line.index != i1) {
                continue;
            }
            for (int k = 0; k + 1 < line.pts.size(); ++k) {
                if (usable(line.pts.at(k), line.pts.at(k + 1))
                    && crosses(QPointF(0.0, 0.0), to, line.pts.at(k), line.pts.at(k + 1))) {
                    return false;
                }
            }
        }
        return true;
    };
    const double d1 = nearest.value(i1).d;
    const double v1 = level.value(i1);
    for (const int other : {i1 + 1, i1 - 1}) {
        if (nearest.contains(other) && clear(nearest.value(other).at)) {
            const double d2 = nearest.value(other).d;
            const double v2 = level.value(other);
            if (how) {
                *how = QStringLiteral("between %1 and %2 MHz, %3 km from %1").arg(v1, 0, 'f', 1).arg(v2, 0, 'f', 1).arg(qRound(d1));
            }
            return v1 + (v2 - v1) * d1 / std::max(1e-6, d1 + d2);
        }
    }
    // Beyond the last line on its side: just over (or under) its level.
    const bool over = !nearest.contains(i1 + 1);
    if (how) {
        *how = QStringLiteral("%1 %2 MHz, %3 km from it").arg(over ? QStringLiteral("over") : QStringLiteral("under")).arg(v1, 0, 'f', 1).arg(qRound(d1));
    }
    return over ? v1 + 0.01 : v1 - 0.01;
}

void MobileEngine::updateBandMuf()
{
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    const bool inView = state == Qt::ApplicationActive || state == Qt::ApplicationInactive;
    // Roadmap 510: the space-weather line wants the map where no ionosonde is near.
    const bool forLine = m_swNeedsMap && spaceWeatherOn() && m_swViewers > 0;
    if (!((bandConditions() & 2) || forLine) || !m_connected || !inView || m_outOfView) {
        m_mufTimer.stop();
        return;
    }
    if (!m_mufTimer.isActive()) {
        m_mufTimer.start();
    }
    // A map read within the last 15 minutes is not asked again (KC2G makes
    // a new one every 15).
    if (m_mufFetchedMs == 0 || QDateTime::currentMSecsSinceEpoch() - m_mufFetchedMs >= kMufFetchMs - 30 * 1000) {
        fetchBandMuf();
    } else {
        evaluateBandMuf();
    }
}

void MobileEngine::fetchBandMuf()
{
    if (m_mufFetching) {
        return;
    }
    if (!m_mufNet) {
        m_mufNet = new QNetworkAccessManager(this);
    }
    QNetworkRequest req{QUrl(QString::fromLatin1(kMufUrl))};
    req.setTransferTimeout(30000);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("OksaSDR/%1 (+https://github.com/OH6OKSA/OksaSDR)").arg(QGuiApplication::applicationVersion()));
    // Unchanged since the last read: KC2G answers 304 with no body.
    if (!m_mufEtag.isEmpty() && !m_mufContours.isEmpty()) {
        req.setRawHeader("If-None-Match", m_mufEtag);
    }
    m_mufFetching = true;
    m_mufFetchedMs = QDateTime::currentMSecsSinceEpoch();
    QNetworkReply* reply = m_mufNet->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_mufFetching = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QDateTime modified = reply->header(QNetworkRequest::LastModifiedHeader).toDateTime();
        if (status == 304) {
            if (modified.isValid()) {
                m_mufMapMs = modified.toMSecsSinceEpoch();
            }
            evaluateBandMuf();
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            // The map read last ages out by itself (90 min): nothing is
            // dimmed by a MUF nobody can vouch for.
            qCInfo(lcMobile).noquote() << "Band conditions: KC2G's MUF map not read:" << status << reply->errorString();
            evaluateBandMuf();
            return;
        }
        QList<MufContour> contours;
        const QJsonArray features = QJsonDocument::fromJson(reply->readAll()).object().value(QLatin1String("features")).toArray();
        for (const QJsonValue& fv : features) {
            const QJsonObject feature = fv.toObject();
            const QJsonObject props = feature.value(QLatin1String("properties")).toObject();
            const QJsonObject geometry = feature.value(QLatin1String("geometry")).toObject();
            const double value = props.value(QLatin1String("level-value")).toDouble();
            if (value <= 0.0 || !props.contains(QLatin1String("level-index"))) {
                continue;
            }
            const QString type = geometry.value(QLatin1String("type")).toString();
            QJsonArray parts;
            if (type == QLatin1String("LineString")) {
                parts.append(geometry.value(QLatin1String("coordinates")));
            } else if (type == QLatin1String("MultiLineString")) {
                parts = geometry.value(QLatin1String("coordinates")).toArray();
            }
            for (const QJsonValue& part : parts) {
                MufContour c;
                c.index = props.value(QLatin1String("level-index")).toInt();
                c.value = value;
                for (const QJsonValue& pv : part.toArray()) {
                    const QJsonArray p = pv.toArray();
                    if (p.size() >= 2) {
                        c.points << QPointF(p.at(0).toDouble(), p.at(1).toDouble());
                    }
                }
                if (c.points.size() >= 2) {
                    contours << c;
                }
            }
        }
        if (contours.isEmpty()) {
            qCInfo(lcMobile).noquote() << "Band conditions: KC2G's MUF map had no contour lines";
            evaluateBandMuf();
            return;
        }
        m_mufContours = contours;
        m_mufEtag = reply->rawHeader("ETag");
        m_mufMapMs = modified.isValid() ? modified.toMSecsSinceEpoch() : QDateTime::currentMSecsSinceEpoch();
        qCInfo(lcMobile).noquote() << QStringLiteral("Band conditions: KC2G's MUF map read, %1 contour lines, made %2 UTC")
                                          .arg(contours.size())
                                          .arg(QDateTime::fromMSecsSinceEpoch(m_mufMapMs, QTimeZone::UTC).toString(QStringLiteral("HH:mm")));
        if (myGrid().size() < 4) {
            qCInfo(lcMobile).noquote() << "Band conditions: no locator (Radio Setup › Logging › Station): no MUF";
        }
        evaluateBandMuf();
    });
}

void MobileEngine::evaluateBandMuf()
{
    if (m_mufTest) {
        return;
    }
    double lat = 0.0, lon = 0.0;
    double muf = 0.0;
    QString how;
    if (!m_mufContours.isEmpty() && gridCentre(myGrid(), lat, lon)) {
        muf = mufAtPoint(m_mufContours, lat, lon, &how);
    }
    const qint64 at = muf > 0.0 ? m_mufMapMs : 0;
    const bool changed = std::abs(muf - m_bandMuf) > 0.005 || at != m_bandMufAtMs;
    m_bandMuf = muf;
    m_bandMufAtMs = at;
    const bool fresh = bandMufFresh();
    if (changed && muf > 0.0) {
        qCInfo(lcMobile).noquote() << QStringLiteral("Band conditions: MUF %1 MHz at %2 (%3; KC2G's map of %4 UTC)")
                                          .arg(muf, 0, 'f', 1)
                                          .arg(myGrid().left(6), how,
                                               QDateTime::fromMSecsSinceEpoch(at, QTimeZone::UTC).toString(QStringLiteral("HH:mm")));
    }
    const bool freshChanged = fresh != m_mufFreshShown;
    if (freshChanged) {
        m_mufFreshShown = fresh;
        if (!fresh) {
            qCInfo(lcMobile).noquote() << "Band conditions: no fresh MUF (KC2G's map over 90 min old or not read): nothing dimmed by it";
        }
    }
    if (changed || freshChanged) {
        emit bandMufChanged();
        emit bandEstimatesChanged();
        if (m_swNeedsMap) {
            evaluateSpaceWeather();  // roadmap 510: the line's map MUF
        }
    }
}

void MobileEngine::setTestBandStations(const QString& spec)
{
    if (spec == QLatin1String("off")) {
        m_condTestLive = false;
        refreshBandStations();
        return;
    }
    QVariantMap counts;
    int receivers = 0;
    // "20m=12,15m=0,r=8" (the render plan's lines are split at ';').
    for (const QString& kv : spec.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString key = kv.section(QLatin1Char('='), 0, 0).trimmed().toLower();
        const int n = kv.section(QLatin1Char('='), 1, 1).toInt();
        if (key == QLatin1String("r")) {
            receivers = n;
        } else if (!key.isEmpty() && n > 0) {
            counts.insert(key, n);
        }
    }
    m_condTestLive = true;
    m_bandStations = counts;
    m_bandReceivers = receivers;
    m_condLive = true;
    qCInfo(lcMobile).noquote() << "Band conditions: test stations" << spec;
    emit bandStationsChanged();
    emit bandEstimatesChanged();
}

bool MobileEngine::bandStationsLive() const
{
    if (m_condTestLive) {
        return true;
    }
    return !m_condSquares.isEmpty() && m_condSinceMs > 0
           && QDateTime::currentMSecsSinceEpoch() - m_condSinceMs >= kCondWarmUpMs;
}

QStringList MobileEngine::conditionSquares() const
{
    // Every four-character square (2° of longitude, 1° of latitude) any part
    // of which lies within the radius of this station's locator: one topic
    // each, as the feed asks. 300 km at 65° N: about 40 squares.
    double lat = 0.0, lon = 0.0;
    if (!gridCentre(myGrid(), lat, lon)) {
        return {};
    }
    const double r = bandConditionsRadius();
    const double dLat = r / 111.0 + 1.0;
    const double cosLat = std::max(0.05, std::cos(qDegreesToRadians(lat)));
    const double dLon = std::min(180.0, r / (111.0 * cosLat) + 2.0);
    QStringList squares;
    for (int y = int(std::floor(lat - dLat + 90.0)); y <= int(std::floor(lat + dLat + 90.0)); ++y) {
        if (y < 0 || y > 179) {
            continue;
        }
        for (int xi = int(std::floor((lon - dLon + 180.0) / 2.0)); xi <= int(std::floor((lon + dLon + 180.0) / 2.0)); ++xi) {
            const int x = ((xi % 180) + 180) % 180;
            // The square's point nearest this station.
            const double sLat0 = y - 90.0, sLon0 = x * 2.0 - 180.0;
            const double nLat = std::clamp(lat, sLat0, sLat0 + 1.0);
            double nLon = lon;
            double west = sLon0, east = sLon0 + 2.0;
            // Across the date line the square may sit 360° away.
            if (lon - east > 180.0) { west += 360.0; east += 360.0; }
            if (west - lon > 180.0) { west -= 360.0; east -= 360.0; }
            nLon = std::clamp(lon, west, east);
            if (distanceKm(lat, lon, nLat, nLon) > r) {
                continue;
            }
            const QString sq = QStringLiteral("%1%2%3%4")
                                   .arg(QChar('A' + x / 10))
                                   .arg(QChar('A' + y / 10))
                                   .arg(x % 10)
                                   .arg(y % 10);
            if (!squares.contains(sq)) {
                squares << sq;
            }
        }
    }
    return squares;
}

void MobileEngine::noteConditionReport(const QString& topic, const QJsonObject& report)
{
    // pskr/filter/v2/{band}/{mode}/{tx}/{rx}/{tx_grid}/{rx_grid}/...: only
    // a receiver in the squares (this country's topic brings others too).
    const QStringList parts = topic.split(QLatin1Char('/'));
    if (parts.size() < 9 || !m_condSquares.contains(parts.at(8))) {
        return;
    }
    // Within the radius by the receiver's own locator (its square may reach
    // only partly into the circle).
    double myLat = 0.0, myLon = 0.0, rxLat = 0.0, rxLon = 0.0;
    if (gridCentre(myGrid(), myLat, myLon) && gridCentre(report.value(QLatin1String("rl")).toString(), rxLat, rxLon)
        && distanceKm(myLat, myLon, rxLat, rxLon) > bandConditionsRadius()) {
        return;
    }
    const QString sender = report.value(QLatin1String("sc")).toString().toUpper();
    const QString receiver = report.value(QLatin1String("rc")).toString().toUpper();
    QString band = report.value(QLatin1String("b")).toString().toLower();
    if (sender.isEmpty() || band.isEmpty() || callBase(sender) == callBase(dxCallsign())) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_condHeard[band].insert(sender, now);
    if (!receiver.isEmpty()) {
        m_condReceivers.insert(callBase(receiver), now);
    }
    // The buttons see a new station within two seconds, not per report.
    if (!m_condRefreshQueued) {
        m_condRefreshQueued = true;
        QTimer::singleShot(2000, this, [this] {
            m_condRefreshQueued = false;
            refreshBandStations();
        });
    }
}

void MobileEngine::refreshBandStations()
{
    if (m_condTestLive) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVariantMap counts;
    for (auto band = m_condHeard.begin(); band != m_condHeard.end();) {
        for (auto it = band.value().begin(); it != band.value().end();) {
            it = now - it.value() > kCondWindowMs ? band.value().erase(it) : std::next(it);
        }
        if (band.value().isEmpty()) {
            band = m_condHeard.erase(band);
            continue;
        }
        counts.insert(band.key(), band.value().size());
        ++band;
    }
    for (auto it = m_condReceivers.begin(); it != m_condReceivers.end();) {
        it = now - it.value() > kCondWindowMs ? m_condReceivers.erase(it) : std::next(it);
    }
    const int receivers = int(m_condReceivers.size());
    const bool live = bandStationsLive();
    if (counts != m_bandStations || live != m_condLive || receivers != m_bandReceivers) {
        m_bandStations = counts;
        m_condLive = live;
        m_bandReceivers = receivers;
        emit bandStationsChanged();
        emit bandEstimatesChanged();
    }
}

} // namespace AetherSDR::mobile
