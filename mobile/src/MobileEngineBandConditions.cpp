// Roadmap 463 (Vesa Laulumaa OH6HPS, the look agreed 2026-12-21, his rules
// of 2026-12-22): conditions in the band buttons. Stations: how many stations
// receivers within the user's radius of this station heard on each band in
// the last 15 minutes, from PSK Reporter's live feed, the connection Spots
// and Heard me already use (one per device, filtered to the four-character
// squares the radius touches, as the feed asks), and how many receivers
// those were. MUF: the maximum usable frequency over the station, 0 until a
// source is agreed; only a fresh one (90 min) counts.

#include "MobileEngine.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QtMath>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTimer>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kCondWindowMs = 15 * 60 * 1000;
constexpr qint64 kCondWarmUpMs = 5 * 60 * 1000;
constexpr qint64 kMufFreshMs = 90 * 60 * 1000;
// The user, 2026-12-22: 500 km is surely enough, and about 100 km is
// realistic as the default ("300 km päässä oleva asema ei välttämättä myöskään
// kerro mitään kelistä"); 500 km is about 85 squares at 60° N.
constexpr int kRadiusMinKm = 50;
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

// Off or Stations until a MUF source is agreed: MUF (2) and Both (3) are
// written through (BandMarks takes them) but not offered.
constexpr int kBandConditionsMax = 1;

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
    updatePskFeed();
}

int MobileEngine::bandConditionsRadius() const
{
    const int km = AppSettings::instance().value(QStringLiteral("MobileBandConditionsRadius"), QString::number(kRadiusDefaultKm)).toInt();
    return qBound(kRadiusMinKm, km, kRadiusMaxKm);
}

void MobileEngine::setBandConditionsRadius(int km)
{
    km = qBound(kRadiusMinKm, (km + 25) / 50 * 50, kRadiusMaxKm);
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
    m_bandMuf = mhz > 0.0 ? mhz : 0.0;
    m_bandMufAtMs = mhz > 0.0 ? QDateTime::currentMSecsSinceEpoch() : 0;
    qCInfo(lcMobile).noquote() << "Band conditions: test MUF" << m_bandMuf;
    emit bandMufChanged();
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
    }
}

} // namespace AetherSDR::mobile
