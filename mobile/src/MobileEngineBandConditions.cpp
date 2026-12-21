// Roadmap 463 (Vesa Laulumaa OH6HPS, the look agreed 2026-12-21): conditions
// in the band buttons. Stations: how many stations receivers near this
// station (the 3 x 3 four-character squares round its locator) heard on each
// band in the last 15 minutes, from PSK Reporter's live feed, the connection
// Spots and Heard me already use (one per device, filtered to the squares as
// the feed asks). MUF: the maximum usable frequency over the station, 0 until
// a source is agreed.

#include "MobileEngine.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTimer>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kCondWindowMs = 15 * 60 * 1000;
constexpr qint64 kCondWarmUpMs = 5 * 60 * 1000;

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

int MobileEngine::bandConditions() const
{
    return qBound(0, AppSettings::instance().value(QStringLiteral("MobileBandConditions"), QStringLiteral("0")).toInt(), 3);
}

void MobileEngine::setBandConditions(int mode)
{
    mode = qBound(0, mode, 3);
    if (mode == bandConditions()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileBandConditions"), QString::number(mode));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "Band conditions:" << (mode == 0 ? "off" : mode == 1 ? "stations" : mode == 2 ? "MUF" : "both");
    emit bandConditionsChanged();
    updatePskFeed();
}

bool MobileEngine::bandStationsLive() const
{
    return !m_condSquares.isEmpty() && m_condSinceMs > 0
           && QDateTime::currentMSecsSinceEpoch() - m_condSinceMs >= kCondWarmUpMs;
}

QStringList MobileEngine::conditionSquares() const
{
    // A Maidenhead square: field letters A-R (20° of longitude, 10° of
    // latitude), then digits (2°, 1°).
    const QString grid = myGrid().trimmed().toUpper();
    if (grid.size() < 4 || grid[0] < QLatin1Char('A') || grid[0] > QLatin1Char('R') || grid[1] < QLatin1Char('A')
        || grid[1] > QLatin1Char('R') || !grid[2].isDigit() || !grid[3].isDigit()) {
        return {};
    }
    const int lon = (grid[0].unicode() - 'A') * 10 + grid[2].digitValue();
    const int lat = (grid[1].unicode() - 'A') * 10 + grid[3].digitValue();
    QStringList squares;
    for (int dLat = -1; dLat <= 1; ++dLat) {
        const int y = lat + dLat;
        if (y < 0 || y > 179) {
            continue;
        }
        for (int dLon = -1; dLon <= 1; ++dLon) {
            const int x = (lon + dLon + 180) % 180;
            squares << QStringLiteral("%1%2%3%4")
                           .arg(QChar('A' + x / 10))
                           .arg(QChar('A' + y / 10))
                           .arg(x % 10)
                           .arg(y % 10);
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
    const QString sender = report.value(QLatin1String("sc")).toString().toUpper();
    QString band = report.value(QLatin1String("b")).toString().toLower();
    if (sender.isEmpty() || band.isEmpty() || callBase(sender) == callBase(dxCallsign())) {
        return;
    }
    m_condHeard[band].insert(sender, QDateTime::currentMSecsSinceEpoch());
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
    const bool live = bandStationsLive();
    if (counts != m_bandStations || live != m_condLive) {
        m_bandStations = counts;
        m_condLive = live;
        emit bandStationsChanged();
    }
}

} // namespace AetherSDR::mobile
