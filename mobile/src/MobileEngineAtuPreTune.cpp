// ATU band pre-tune (roadmap 296): upstream's Tools › Pre-tune ATU Bands
// (AtuPreTuneDialog, #2624) on the TX tab. The transmit slice steps through
// the chosen bands' points (atuPreTuneBands(): IARU R1 segments within the
// band plan); at each the ATU's tune cycle runs at the tune power and its
// result is awaited, so the tuner's memories hold a match for the whole
// band afterwards. Ask at each point (upstream's Step) waits for Tune, the
// operator having checked the frequency is clear; Automatic runs through.

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kSettleMs = 1000;        // the slice tuned, before the ATU starts
constexpr int kPointTimeoutMs = 30000; // upstream's per-point limit
constexpr int kNextPointMs = 600;      // after a result, before the next point
} // namespace

void MobileEngine::setupPreTune()
{
    m_ptTimer.setSingleShot(true);
    connect(&m_session.radioModel().transmitModel(), &TransmitModel::atuStateChanged, this, [this] {
        // Roadmap 499: the SWR sweep's ATU pass waits for the cycle's end.
        if (m_swpAtuWaiting) {
            using S2 = ATUStatus;
            const auto st = m_session.radioModel().transmitModel().atuStatus();
            if (st == S2::InProgress) {
                m_swpAtuSeenBusy = true;
            } else if (st == S2::FailBypass) {
                // Roadmap 516 (the user's 160 m sweep, iPad, 1.8533 MHz): no
                // match, the ATU bypassed: the antenna's own SWR, not the
                // meter's 1.00 during the cycle.
                QTimer::singleShot(0, this, [this] { swrSweepAtuDone(-1.0, true, true); });
            } else if (st == S2::Successful || st == S2::OK || st == S2::Fail || st == S2::Aborted) {
                const double swr = m_atuCycleSwr;
                QTimer::singleShot(0, this, [this, swr] { swrSweepAtuDone(swr >= 1.0 ? swr : -1.0); });
            } else if (st == S2::Bypass && m_swpAtuSeenBusy) {
                // Roadmap 511 (Vesa Laulumaa OH6HPS): the antenna good enough
                // already, the radio's cycle ends in TUNE_BYPASS (as ATU
                // pre-tune's "bypassed"); before, the sweep waited out its
                // timeout and the point had no ATU reading.
                const double swr = m_atuCycleSwr;
                QTimer::singleShot(0, this, [this, swr] { swrSweepAtuDone(swr >= 1.0 ? swr : -1.0, true); });
            }
        }
        if (m_ptIndex < 0 || !m_ptTuning) {
            return;
        }
        using S = ATUStatus;
        switch (m_session.radioModel().transmitModel().atuStatus()) {
        case S::InProgress:
            m_ptSeenBusy = true;
            break;
        case S::Successful:
        case S::OK:
            preTuneResult(tr("matched"), 1);
            break;
        case S::Fail:
        case S::FailBypass:
            preTuneResult(tr("no match"), 0);
            break;
        case S::Aborted:
            preTuneResult(tr("aborted"), 0);
            break;
        case S::Bypass:
        case S::ManualBypass:
            // Before the cycle has run this is the state it started from.
            if (m_ptSeenBusy) {
                preTuneResult(tr("bypassed"), 0);
            }
            break;
        case S::None:
        case S::NotStarted:
            break;
        }
    });
    // A lost connection ends the run (nothing to put back).
    connect(this, &MobileEngine::connectionStateChanged, this, [this] {
        if (m_ptIndex >= 0 && !m_connected) {
            m_ptSlice = nullptr;
            preTuneFinish(tr("the connection was lost"));
        }
    });
}

QVariantMap MobileEngine::preTune() const
{
    const bool running = m_ptIndex >= 0 && m_ptIndex < m_ptPoints.size();
    QVariantMap out{{QStringLiteral("running"), running},
                    {QStringLiteral("ask"), m_ptAsk},
                    {QStringLiteral("waiting"), m_ptWaiting},
                    {QStringLiteral("tuning"), m_ptTuning},
                    {QStringLiteral("total"), int(m_ptPoints.size())},
                    {QStringLiteral("last"), m_ptLast}};
    if (running) {
        const PreTunePoint& p = m_ptPoints.at(m_ptIndex);
        out.insert(QStringLiteral("index"), m_ptIndex + 1);
        out.insert(QStringLiteral("band"), p.band);
        out.insert(QStringLiteral("mhz"), p.mhz);
    }
    return out;
}

QString MobileEngine::preTuneStart(const QStringList& bands, bool askFirst)
{
    if (m_ptIndex >= 0) {
        return tr("A pre-tune is already running.");
    }
    if (!m_connected || !hasTuner()) {
        return tr("The radio has no ATU.");
    }
    if (!m_caps.canTransmit) {
        return tr("This connection cannot transmit.");
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return other;
    }
    if (txLocked()) {
        return tr("The transmit lock is on (SB): unlock it first.");
    }
    if (hasTunerMemories() && !atuMemories()) {
        return tr("Turn MEM on first: without it the tuner keeps nothing.");
    }
    // The transmit slice (the active one when it transmits).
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
    m_ptPoints.clear();
    for (const QVariant& v : atuPreTuneBands()) {
        const QVariantMap band = v.toMap();
        const QString name = band.value(QStringLiteral("name")).toString();
        if (!bands.contains(name)) {
            continue;
        }
        for (const QVariant& mhz : band.value(QStringLiteral("points")).toList()) {
            m_ptPoints.append({name, mhz.toDouble()});
        }
    }
    if (m_ptPoints.isEmpty()) {
        return tr("Choose a band first.");
    }
    m_ptSlice = tx;
    m_ptStartMhz = tx->frequency();
    m_ptAsk = askFirst;
    m_ptOk = m_ptFailed = m_ptSkipped = 0;
    m_ptLast.clear();
    m_ptIndex = -1;
    qCInfo(lcMobile).noquote() << "ATU pre-tune: start," << m_ptPoints.size() << "points on" << bands.join(QLatin1Char(' '))
                               << (askFirst ? "(ask at each point)" : "(automatic)") << "from" << m_ptStartMhz << "MHz, tune power"
                               << m_session.radioModel().transmitModel().tunePower();
    preTuneNext();
    return {};
}

void MobileEngine::preTuneNext()
{
    m_ptTimer.stop();
    m_ptTimer.disconnect();
    m_ptWaiting = false;
    m_ptTuning = false;
    if (++m_ptIndex >= m_ptPoints.size()) {
        preTuneFinish(QString());
        return;
    }
    if (!m_ptSlice) {
        preTuneFinish(tr("the transmit slice is gone"));
        return;
    }
    const PreTunePoint& p = m_ptPoints.at(m_ptIndex);
    m_ptSlice->setFrequency(p.mhz);
    qCInfo(lcMobile).noquote() << QStringLiteral("ATU pre-tune: point %1/%2 %3 %4 MHz")
                                      .arg(m_ptIndex + 1).arg(m_ptPoints.size()).arg(p.band).arg(p.mhz, 0, 'f', 4);
    // The radio settles on the frequency, then (Automatic) the ATU starts.
    connect(&m_ptTimer, &QTimer::timeout, this, [this] {
        if (m_ptAsk) {
            m_ptWaiting = true;
            emit preTuneChanged();
        } else {
            preTuneBegin();
        }
    });
    m_ptTimer.start(kSettleMs);
    emit preTuneChanged();
}

void MobileEngine::preTuneBegin()
{
    if (m_ptIndex < 0 || m_ptTuning) {
        return;
    }
    m_ptWaiting = false;
    m_ptTuning = true;
    m_ptSeenBusy = false;
    atuTune();
    // No answer in time: the cycle is stopped and the point counted failed.
    m_ptTimer.stop();
    m_ptTimer.disconnect();
    connect(&m_ptTimer, &QTimer::timeout, this, [this] {
        if (m_atuInput.valid()) {
            m_atuInput.stop();
        }
        preTuneResult(tr("no answer in 30 s"), 0);
    });
    m_ptTimer.start(kPointTimeoutMs);
    emit preTuneChanged();
}

void MobileEngine::preTuneTune()
{
    if (m_ptIndex >= 0 && m_ptWaiting) {
        preTuneBegin();
    }
}

void MobileEngine::preTuneSkip()
{
    if (m_ptIndex < 0) {
        return;
    }
    if (m_ptTuning && m_atuInput.valid()) {
        m_atuInput.stop();
    }
    preTuneResult(tr("skipped"), -1);
}

void MobileEngine::preTuneResult(const QString& result, int kind)
{
    if (m_ptIndex < 0 || m_ptIndex >= m_ptPoints.size()) {
        return;
    }
    const PreTunePoint& p = m_ptPoints.at(m_ptIndex);
    m_ptTuning = false;
    m_ptWaiting = false;
    (kind > 0 ? m_ptOk : kind == 0 ? m_ptFailed : m_ptSkipped)++;
    m_ptLast = tr("%1 %2 MHz: %3").arg(p.band).arg(p.mhz, 0, 'f', 4).arg(result);
    qCInfo(lcMobile).noquote() << "ATU pre-tune:" << m_ptLast;
    m_ptTimer.stop();
    m_ptTimer.disconnect();
    connect(&m_ptTimer, &QTimer::timeout, this, &MobileEngine::preTuneNext);
    m_ptTimer.start(kNextPointMs);
    emit preTuneChanged();
}

void MobileEngine::preTuneStop()
{
    if (m_ptIndex < 0) {
        return;
    }
    if (m_ptTuning && m_atuInput.valid()) {
        m_atuInput.stop();
    }
    preTuneFinish(tr("stopped"));
}

void MobileEngine::preTuneFinish(const QString& why)
{
    m_ptTimer.stop();
    m_ptTimer.disconnect();
    const bool wasRunning = m_ptIndex >= 0;
    m_ptIndex = -1;
    m_ptWaiting = false;
    m_ptTuning = false;
    if (!wasRunning) {
        return;
    }
    // The frequency the run started from.
    if (m_ptSlice && m_ptStartMhz > 0.0) {
        m_ptSlice->setFrequency(m_ptStartMhz);
    }
    m_ptSlice = nullptr;
    m_ptLast = (why.isEmpty() ? tr("Done") : tr("Ended: %1").arg(why))
               + QStringLiteral(". ") + tr("%1 matched, %2 not, %3 skipped.").arg(m_ptOk).arg(m_ptFailed).arg(m_ptSkipped);
    qCInfo(lcMobile).noquote() << "ATU pre-tune:" << m_ptLast << "back to" << m_ptStartMhz << "MHz";
    emit preTuneChanged();
}

} // namespace AetherSDR::mobile
