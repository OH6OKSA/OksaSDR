// Roadmap 499 (Pentti Pärnänen OH6PP, the user's curve idea; "499 käy"): the
// SWR across the band the transmit slice is on, drawn on the display.
// Pass 1, the antenna alone: the ATU bypassed, a short TUNE carrier at each
// of 15 points across the band plan's part of the band, its SWR the median
// of the readings near its full power (as 491's TUNE carrier line). Pass 2,
// with the ATU (only with its memories on, which hold the matches ATU
// pre-tune made): the ATU's cycle at each point, the SWR it ends on.
// The tune power is set for the sweep and put back, as are the frequency
// and a bypassed ATU. Refused with an amplifier in Operate. The last sweep
// of each band is kept to compare.
#include "MobileEngine.h"

#include "QsoLog.h"
#include "ShareText.h"
#include "core/AppSettings.h"
#include "models/PanadapterModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QLoggingCategory>
#include <QStandardPaths>

#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kSweepPoints = 15;
constexpr int kSweepPowerW = 1;       // the approved picture's 1 W carrier
constexpr int kSettleMs = 600;        // the slice tuned, before the carrier
constexpr int kCarrierMs = 1100;      // the carrier up, readings collected
constexpr int kAfterMs = 400;         // after the carrier, before the next
constexpr int kAtuTimeoutMs = 20000;
QString sweepKey(const QString& band) { return QStringLiteral("MobileSwrSweep_%1").arg(band); }
QVariantList pointsList(const QList<QPointF>& pts)
{
    QVariantList out;
    for (const QPointF& p : pts) {
        // As one element (QList::append(QList) would add the two apart).
        out.append(QVariant(QVariantList{p.x(), p.y()}));
    }
    return out;
}
// Roadmap 513 (Vesa Laulumaa OH6HPS; the user's B, 2026-12-23): the
// antenna's lowest point at the band's first or last step, the curve still
// falling toward it: the resonance lies outside the band (the sweep sends
// only inside it). Its frequency is estimated from the reflection
// coefficient |G| = (SWR-1)/(SWR+1), about linear in the detuning near a
// resonance: a line through the four steps nearest the edge, taken to
// |G| = 0. Shown only when the line fits (R^2 >= 0.9) and lands no further
// out than the band is wide.
struct SweepEdge {
    int side = 0;      // -1 bottom, +1 top, 0 none
    double mhz = 0.0;  // the estimate, 0 when not clear
};
SweepEdge sweepEdge(const QList<QPointF>& ant)
{
    SweepEdge e;
    const int n = int(ant.size());
    if (n < 4) {
        return e;
    }
    int best = 0;
    for (int i = 1; i < n; ++i) {
        if (ant.at(i).y() < ant.at(best).y()) best = i;
    }
    if (best == 0 && ant.at(0).y() < ant.at(1).y() - 0.005) {
        e.side = -1;
    } else if (best == n - 1 && ant.at(n - 1).y() < ant.at(n - 2).y() - 0.005) {
        e.side = 1;
    } else {
        return e;
    }
    const int k = 4;
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (int j = 0; j < k; ++j) {
        const QPointF& p = ant.at(e.side < 0 ? j : n - 1 - j);
        const double rho = (p.y() - 1.0) / (p.y() + 1.0);
        sx += p.x(); sy += rho; sxx += p.x() * p.x(); sxy += p.x() * rho; syy += rho * rho;
    }
    const double den = k * sxx - sx * sx;
    if (std::abs(den) < 1e-12) {
        return e;
    }
    const double b = (k * sxy - sx * sy) / den;
    const double a = (sy - b * sx) / k;
    const double vy = k * syy - sy * sy;
    const double r2 = vy > 1e-12 ? (k * sxy - sx * sy) * (k * sxy - sx * sy) / (den * vy) : 0.0;
    if (std::abs(b) < 1e-9 || r2 < 0.9) {
        return e;
    }
    const double f0 = -a / b;
    const double edge = e.side < 0 ? ant.first().x() : ant.last().x();
    const double width = ant.last().x() - ant.first().x();
    const bool outward = e.side < 0 ? (b > 0 && f0 < edge) : (b < 0 && f0 > edge);
    if (outward && std::abs(f0 - edge) <= width) {
        e.mhz = f0;
    }
    return e;
}
QString edgeText(const SweepEdge& e)
{
    if (e.side == 0) {
        return {};
    }
    QString s = e.side < 0 ? MobileEngine::tr("lowest at the band's bottom edge: the resonance is below the band")
                           : MobileEngine::tr("lowest at the band's top edge: the resonance is above the band");
    if (e.mhz > 0.0) {
        s += MobileEngine::tr(", about %1 MHz").arg(e.mhz, 0, 'f', 2);
    }
    return s;
}
QString summaryOf(const QList<QPointF>& ant, const QList<QPointF>& atu)
{
    QStringList parts;
    if (!ant.isEmpty()) {
        const auto best = std::min_element(ant.begin(), ant.end(), [](const QPointF& a, const QPointF& b) { return a.y() < b.y(); });
        double lo = 0.0, hi = 0.0;
        for (const QPointF& p : ant) {
            if (p.y() < 2.0) {
                if (lo == 0.0) lo = p.x();
                hi = p.x();
            }
        }
        QString s = MobileEngine::tr("Antenna: %1 at %2").arg(best->y(), 0, 'f', 2).arg(best->x(), 0, 'f', 3);
        if (lo > 0.0) {
            s += MobileEngine::tr(", under 2.0 from %1 to %2").arg(lo, 0, 'f', 3).arg(hi, 0, 'f', 3);
        } else {
            s += MobileEngine::tr(", nowhere under 2.0");
        }
        parts << s;
    }
    if (!atu.isEmpty()) {
        const auto worst = std::max_element(atu.begin(), atu.end(), [](const QPointF& a, const QPointF& b) { return a.y() < b.y(); });
        parts << MobileEngine::tr("with the ATU: %1 at most").arg(worst->y(), 0, 'f', 2);
    }
    if (const QString edge = edgeText(sweepEdge(ant)); !edge.isEmpty()) {
        parts << edge;
    }
    return parts.join(QStringLiteral("; "));
}
} // namespace

QVariantMap MobileEngine::swrSweep() const
{
    const bool running = m_swpIndex >= 0;
    QVariantMap out{{QStringLiteral("running"), running},
                    {QStringLiteral("pass"), m_swpPass},
                    {QStringLiteral("index"), running ? m_swpIndex + 1 : 0},
                    {QStringLiteral("total"), int(m_swpPoints.size())},
                    {QStringLiteral("band"), m_swpBand},
                    {QStringLiteral("shown"), m_swpShown},
                    {QStringLiteral("ant"), pointsList(m_swpAnt)},
                    {QStringLiteral("atu"), pointsList(m_swpAtu)},
                    {QStringLiteral("summary"), m_swpSummary},
                    {QStringLiteral("power"), kSweepPowerW}};
    // Roadmap 513: the display marks a resonance outside the band beside the
    // antenna's best point.
    if (!running) {
        const SweepEdge e = sweepEdge(m_swpAnt);
        out.insert(QStringLiteral("edge"), e.side);
        out.insert(QStringLiteral("edgeMhz"), e.mhz);
    }
    if (m_swpMadeMs > 0) {
        out.insert(QStringLiteral("made"), QLocale().toString(QDateTime::fromMSecsSinceEpoch(m_swpMadeMs), QStringLiteral("d.M. HH.mm")));
    }
    return out;
}

QString MobileEngine::swrSweepStart()
{
    if (m_swpIndex >= 0 || m_ptIndex >= 0) {
        return tr("A sweep or a pre-tune is already running.");
    }
    if (!m_connected || !m_caps.canTransmit) {
        return tr("This connection cannot transmit.");
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return other;
    }
    if (txLocked()) {
        return tr("The transmit lock is on (SB): unlock it first.");
    }
    if (linkedAmpOperating()) {
        return tr("The amplifier is in Operate: set it to Standby first.");
    }
    if (radioTransmitting() || m_pttHeld) {
        return tr("Transmitting: try again when it ends.");
    }
    SliceModel* tx = (m_slice && m_slice->isTxSlice()) ? m_slice.data() : nullptr;
    if (!tx) {
        for (SliceModel* s : m_session.radioModel().slices()) {
            if (s && s->isTxSlice()) {
                tx = s;
                break;
            }
        }
    }
    if (!tx) {
        return tr("No slice transmits: make one the TX slice first.");
    }
    // The band plan's part of this band (ATU pre-tune's points span it).
    const QString band = QsoLog::bandOf(tx->frequency());
    double lo = 0.0, hi = 0.0;
    for (const QVariant& v : atuPreTuneBands()) {
        const QVariantMap b = v.toMap();
        if (b.value(QStringLiteral("name")).toString() != band) {
            continue;
        }
        for (const QVariant& mhz : b.value(QStringLiteral("points")).toList()) {
            const double f = mhz.toDouble();
            lo = lo == 0.0 ? f : std::min(lo, f);
            hi = std::max(hi, f);
        }
    }
    if (band.isEmpty() || lo <= 0.0 || hi <= lo) {
        return tr("Tune the transmit slice to an HF band first.");
    }
    m_swpPoints.clear();
    for (int i = 0; i < kSweepPoints; ++i) {
        m_swpPoints << std::round((lo + (hi - lo) * i / (kSweepPoints - 1)) * 1e4) / 1e4;
    }
    TransmitModel& t = m_session.radioModel().transmitModel();
    m_swpSlice = tx;
    m_swpBand = band;
    m_swpStartMhz = tx->frequency();
    m_swpTunePowerBefore = t.tunePower();
    const auto st = t.atuStatus();
    m_swpAtuWasBypassed = !t.hasTuner() || !t.atuEnabled() || st == ATUStatus::Bypass || st == ATUStatus::ManualBypass
                          || st == ATUStatus::FailBypass;
    m_swpAnt.clear();
    m_swpAtu.clear();
    m_swpAtuBypassMhz.clear();
    m_swpAtuFailedMhz.clear();
    m_swpSummary.clear();
    m_swpShown = true;
    m_swpPass = 1;
    m_swpIndex = -1;
    t.setTunePower(kSweepPowerW);
    // The antenna alone: with its memories on the radio puts the ATU back in
    // line at once (on the air 2026-12-23: "bypassed by hand", then "tuned"
    // from memory), so they are off for pass 1 and back for pass 2.
    m_swpMemoriesBefore = t.hasTuner() && hasTunerMemories() && atuMemories();
    if (m_swpMemoriesBefore) {
        t.setAtuMemories(false);
    }
    if (t.hasTuner() && !m_swpAtuWasBypassed) {
        t.atuBypass();
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("SWR sweep: %1, %2 points %3-%4 MHz at %5 W (tune power %6 W before), ATU %7")
                                      .arg(band).arg(kSweepPoints).arg(lo, 0, 'f', 3).arg(hi, 0, 'f', 3).arg(kSweepPowerW)
                                      .arg(m_swpTunePowerBefore).arg(t.hasTuner() ? (m_swpAtuWasBypassed ? "bypassed" : "in line, bypassed for pass 1") : "none");
    // The display over the swept part, so the curves are drawn where seen.
    if (m_pan && m_pan->panId() == tx->panId()) {
        double span = (hi - lo) * 1.15;
        if (m_pan->bandwidthLimitsKnown() && m_pan->minBandwidthMhz() < m_pan->maxBandwidthMhz()) {
            span = std::clamp(span, m_pan->minBandwidthMhz(), m_pan->maxBandwidthMhz());
        }
        m_session.radioModel().requestPanCenter(m_pan->panId(), (lo + hi) / 2.0, span);
    }
    m_swpTimer.setSingleShot(true);
    m_swpTimer.disconnect();
    connect(&m_swpTimer, &QTimer::timeout, this, &MobileEngine::swrSweepPoint);
    m_swpTimer.start(800);
    emit swrSweepChanged();
    return {};
}

void MobileEngine::swrSweepPoint()
{
    if (!m_swpSlice) {
        swrSweepFinish(tr("the transmit slice is gone"));
        return;
    }
    if (++m_swpIndex >= m_swpPoints.size()) {
        TransmitModel& t = m_session.radioModel().transmitModel();
        // Pass 2: with the ATU's memories, only where it keeps them.
        if (m_swpPass == 1 && t.hasTuner() && t.atuEnabled() && m_swpMemoriesBefore) {
            t.setAtuMemories(true);
            m_swpPass = 2;
            m_swpIndex = 0;
        } else {
            swrSweepFinish(m_swpPass == 1 && t.hasTuner() && !m_swpMemoriesBefore
                               ? tr("no ATU pass: MEM is off (ATU pre-tune fills the memories)") : QString());
            return;
        }
    }
    const double mhz = m_swpPoints.at(m_swpIndex);
    m_swpSlice->setFrequency(mhz);
    m_swpTimer.disconnect();
    if (m_swpPass == 1) {
        connect(&m_swpTimer, &QTimer::timeout, this, [this] {
            if (m_swpIndex < 0 || !keyTune()) {
                swrSweepFinish(tr("the radio did not key"));
                return;
            }
            m_swpTimer.disconnect();
            connect(&m_swpTimer, &QTimer::timeout, this, &MobileEngine::swrSweepMeasure);
            m_swpTimer.start(kCarrierMs);
        });
    } else {
        connect(&m_swpTimer, &QTimer::timeout, this, [this] {
            if (m_swpIndex < 0) {
                return;
            }
            m_swpAtuWaiting = true;
            m_swpAtuSeenBusy = false;
            m_atuCycleSwr = 0.0;
            atuTune();
            m_swpTimer.disconnect();
            connect(&m_swpTimer, &QTimer::timeout, this, [this] { swrSweepAtuDone(-1.0); });
            m_swpTimer.start(kAtuTimeoutMs);
        });
    }
    m_swpTimer.start(kSettleMs);
    emit swrSweepChanged();
}

void MobileEngine::swrSweepMeasure()
{
    stopTransmit(QStringLiteral("SWR sweep"));
    m_swpTimer.disconnect();
    connect(&m_swpTimer, &QTimer::timeout, this, [this] {
        if (m_swpIndex < 0 || m_swpIndex >= m_swpPoints.size()) {
            return;
        }
        double peakW = 0.0;
        for (const QPointF& p : std::as_const(m_tuneSamples)) {
            peakW = std::max(peakW, p.x());
        }
        QList<double> near;
        for (const QPointF& p : std::as_const(m_tuneSamples)) {
            if (p.x() >= 0.8 * peakW) {
                near << p.y();
            }
        }
        const double mhz = m_swpPoints.at(m_swpIndex);
        if (!near.isEmpty()) {
            std::sort(near.begin(), near.end());
            const double swr = near.at(near.size() / 2);
            m_swpAnt << QPointF(mhz, swr);
            qCInfo(lcMobile).noquote() << QStringLiteral("SWR sweep: %1 MHz antenna %2 (%3 W, %4 readings)")
                                              .arg(mhz, 0, 'f', 4).arg(swr, 0, 'f', 2).arg(peakW, 0, 'f', 1).arg(near.size());
        } else {
            qCInfo(lcMobile).noquote() << QStringLiteral("SWR sweep: %1 MHz no reading").arg(mhz, 0, 'f', 4);
        }
        swrSweepPoint();
    });
    m_swpTimer.start(kAfterMs);
}

void MobileEngine::swrSweepAtuDone(double swr, bool bypass, bool failed)
{
    if (!m_swpAtuWaiting || m_swpIndex < 0 || m_swpIndex >= m_swpPoints.size()) {
        return;
    }
    m_swpAtuWaiting = false;
    const double mhz = m_swpPoints.at(m_swpIndex);
    if (bypass) {
        // Bypassed: the ATU out of line leaves the antenna's own SWR, as pass
        // 1 read it at 1 W (the meter during the cycle read 1.00 on the
        // FLEX-6600M at 14.3245, the antenna 1.13); the cycle's reading only
        // where pass 1 has none.
        for (const QPointF& p : std::as_const(m_swpAnt)) {
            if (qFuzzyCompare(p.x(), mhz)) swr = p.y();
        }
    }
    if (swr >= 1.0) {
        m_swpAtu << QPointF(mhz, swr);
        if (failed) {
            m_swpAtuFailedMhz << mhz;
        } else if (bypass) {
            m_swpAtuBypassMhz << mhz;
        }
        qCInfo(lcMobile).noquote() << QStringLiteral("SWR sweep: %1 MHz with the ATU %2%3").arg(mhz, 0, 'f', 4).arg(swr, 0, 'f', 2)
                                          .arg(failed ? QStringLiteral(" (no match: the ATU bypassed)")
                                               : bypass ? QStringLiteral(" (bypass: no match needed)") : QString());
    } else {
        if (m_atuInput.valid()) {
            m_atuInput.stop();
        }
        qCInfo(lcMobile).noquote() << QStringLiteral("SWR sweep: %1 MHz with the ATU: no result").arg(mhz, 0, 'f', 4);
    }
    m_swpTimer.disconnect();
    connect(&m_swpTimer, &QTimer::timeout, this, &MobileEngine::swrSweepPoint);
    m_swpTimer.start(kAfterMs);
}

void MobileEngine::swrSweepStop()
{
    if (m_swpIndex < 0) {
        return;
    }
    if (radioTransmitting() || m_session.radioModel().transmitModel().isTuning()) {
        stopTransmit(QStringLiteral("SWR sweep stopped"));
    }
    if (m_atuInput.valid()) {
        m_atuInput.stop();
    }
    swrSweepFinish(tr("stopped"));
}

void MobileEngine::swrSweepFinish(const QString& why)
{
    m_swpTimer.stop();
    m_swpTimer.disconnect();
    const bool was = m_swpIndex >= 0;
    m_swpIndex = -1;
    m_swpAtuWaiting = false;
    if (!was) {
        return;
    }
    TransmitModel& t = m_session.radioModel().transmitModel();
    if (m_swpSlice && m_swpStartMhz > 0.0) {
        m_swpSlice->setFrequency(m_swpStartMhz);
    }
    if (m_swpTunePowerBefore >= 0) {
        t.setTunePower(m_swpTunePowerBefore);
    }
    if (m_swpMemoriesBefore && !atuMemories()) {
        t.setAtuMemories(true);  // a stop in pass 1
    }
    if (t.hasTuner() && m_swpAtuWasBypassed && m_swpPass == 2) {
        t.atuBypass();
    } else if (t.hasTuner() && !m_swpAtuWasBypassed && m_swpPass == 1) {
        // In line before, bypassed for the antenna pass and no ATU pass ran:
        // its match again at the starting frequency (from its memory).
        QTimer::singleShot(1200, this, [this] { if (m_connected) atuTune(); });
    } else if (t.hasTuner() && !m_swpAtuWasBypassed) {
        QTimer::singleShot(1200, this, [this] { if (m_connected) atuTune(); });
    }
    m_swpSlice = nullptr;
    m_swpMadeMs = QDateTime::currentMSecsSinceEpoch();
    m_swpSummary = summaryOf(m_swpAnt, m_swpAtu);
    if (!why.isEmpty()) {
        m_swpSummary += (m_swpSummary.isEmpty() ? QString() : QStringLiteral(" (")) + why + (m_swpSummary.isEmpty() ? QString() : QStringLiteral(")"));
    }
    // Kept per band, to compare with the next.
    QJsonObject o{{QStringLiteral("t"), double(m_swpMadeMs)}};
    QJsonArray a, b;
    for (const QPointF& p : std::as_const(m_swpAnt)) a.append(QJsonArray{p.x(), p.y()});
    for (const QPointF& p : std::as_const(m_swpAtu)) b.append(QJsonArray{p.x(), p.y()});
    o.insert(QStringLiteral("ant"), a);
    o.insert(QStringLiteral("atu"), b);
    QJsonArray byp;
    for (double f : std::as_const(m_swpAtuBypassMhz)) byp.append(f);
    o.insert(QStringLiteral("atuBypass"), byp);
    AppSettings::instance().setValue(sweepKey(m_swpBand), QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "SWR sweep:" << m_swpBand << "done," << m_swpSummary << "; back to" << m_swpStartMhz
                               << "MHz, tune power" << m_swpTunePowerBefore << "W";
    emit swrSweepChanged();
}

void MobileEngine::swrSweepClear()
{
    m_swpShown = false;
    emit swrSweepChanged();
}

void MobileEngine::swrSweepShare()
{
    if (m_swpAnt.isEmpty() && m_swpAtu.isEmpty()) {
        setLastError(tr("No sweep yet."));
        return;
    }
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-SWR-%1-%2.csv").arg(m_swpBand,
        QDateTime::fromMSecsSinceEpoch(m_swpMadeMs).toString(QStringLiteral("yyyyMMdd-HHmm"))));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setLastError(tr("The sweep could not be prepared for sharing."));
        return;
    }
    // Roadmap 511 / 516: the ATU column says how the ATU ended each point:
    // tuned, bypass (the antenna needed no match), failed (no match, the ATU
    // bypassed: the antenna's own SWR) or empty (no ATU pass or result).
    f.write("MHz,SWR antenna,SWR with ATU,ATU\n");
    for (const QPointF& p : std::as_const(m_swpAnt)) {
        QString atu, how;
        for (const QPointF& q : std::as_const(m_swpAtu)) {
            if (qFuzzyCompare(q.x(), p.x())) {
                atu = QString::number(q.y(), 'f', 2);
                how = QStringLiteral("tuned");
            }
        }
        for (double b : std::as_const(m_swpAtuBypassMhz)) {
            if (qFuzzyCompare(b, p.x())) how = QStringLiteral("bypass");
        }
        for (double b : std::as_const(m_swpAtuFailedMhz)) {
            if (qFuzzyCompare(b, p.x())) how = QStringLiteral("failed");
        }
        f.write(QStringLiteral("%1,%2,%3,%4\n").arg(p.x(), 0, 'f', 4).arg(p.y(), 0, 'f', 2).arg(atu, how).toUtf8());
    }
    f.close();
    shareOut(tr("OksaSDR SWR sweep %1").arg(m_swpBand), path, QStringLiteral("text/csv"), true);
}

} // namespace AetherSDR::mobile
