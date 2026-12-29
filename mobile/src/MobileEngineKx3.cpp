// Roadmap 558 (Ian Gilchrist VK1HF, mail 2026-12-27: "Could you make a KX3
// layout perhaps?"; the user's OK of the pictures the same day): the front
// panel of the Elecraft KX3 as own layout blocks, its keys in their places
// with the tap's name in white and the hold's in yellow, each doing on the
// FLEX what it does on the KX3 (its owner's manual), on the slice in use:
//   BAND+ (RCL)   BAND- (STORE)  FREQ ENT
//   MSG (REC)     ATU TUNE (ANT) XMIT (TUNE)
//   MODE (ALT)    A/B (REV)      DATA (TEXT)   A>B (SPLIT)  RIT (PF1)  XIT (PF2)
//   PRE (NR)      ATTN (NB)      APF (NTCH)    SPOT (CWT)   CMP (PITCH) DLY (VOX)
//   RATE (KHZ)    DISP (MENU)
// The KX3's SCAN has no counterpart here, so FREQ ENT has no hold.
// The knobs are the Maestro blocks' (MobileEngineMaestro.cpp).

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "gui/ModeFilterPresets.h"
#include "models/BandSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
bool isCw(const QString& m) { return m == QLatin1String("CW") || m == QLatin1String("CWL") || m == QLatin1String("CWU"); }
bool isFm(const QString& m) { return m == QLatin1String("FM") || m == QLatin1String("NFM") || m == QLatin1String("DFM"); }
bool isAm(const QString& m) { return m == QLatin1String("AM") || m == QLatin1String("SAM"); }
bool isSsb(const QString& m) { return m == QLatin1String("USB") || m == QLatin1String("LSB"); }
bool isData(const QString& m)
{
    return m == QLatin1String("DIGU") || m == QLatin1String("DIGL") || m == QLatin1String("RTTY");
}
// The nominal bandwidth NORM goes to, as the KX3's: the ladder's nearest.
int normalWidthHz(const QString& mode)
{
    if (isCw(mode) || mode == QLatin1String("RTTY")) return 400;
    if (isAm(mode)) return 6000;
    if (mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL")) return 3000;
    return 2700;
}
} // namespace

QVariantMap MobileEngine::kx3State() const
{
    const QString mode = m_slice ? m_slice->mode() : QString();
    const int gain = rfGain();
    const QVariantMap ph = phone();
    // Split as the KX3 means it: B transmits. (After A>B the app's own split
    // pair is there too, with the transmitter on A.)
    const SliceModel* b = sliceByLetter(QStringLiteral("B"));
    const bool split = splitMethod() == QLatin1String("slice") ? (b && b->isTxSlice()) : splitActive();
    return {{QStringLiteral("cw"), isCw(mode)},
            {QStringLiteral("split"), split},
            {QStringLiteral("data"), isData(mode)},
            {QStringLiteral("nr"), dspOn(QStringLiteral("NR"))},
            {QStringLiteral("nb"), dspOn(QStringLiteral("NB"))},
            {QStringLiteral("notch"), dspOn(QStringLiteral("ANF"))},
            {QStringLiteral("apf"), dspOn(QStringLiteral("APF"))},
            {QStringLiteral("gain"), gain},
            {QStringLiteral("proc"), procEnabled()},
            {QStringLiteral("vox"), isCw(mode) ? cwBreakIn() : ph.value(QStringLiteral("voxOn")).toBool()},
            {QStringLiteral("text"), (isCw(mode) && cwDecoderEnabled()) || (mode == QLatin1String("RTTY") && rttyDecoderEnabled())},
            {QStringLiteral("cwt"), m_kx3SpanBefore > 0.0},
            {QStringLiteral("rev"), m_kx3Rev},
            {QStringLiteral("khz"), m_kx3StepBefore > 0},
            {QStringLiteral("ant"), txAntenna()}};
}

void MobileEngine::kx3Key(const QString& key, bool hold)
{
    if (!m_slice || !m_connected) {
        return;
    }
    qCInfo(lcMobile).noquote() << "KX3 key:" << key << (hold ? "held" : "tapped");
    const QString mode = m_slice->mode();
    const auto tab = [this](const char* name) { emit controlsSectionRequested(QLatin1String(name), true); };
    // Where a message is recorded or written, and the delay's own place.
    const char* txTab = isCw(mode) ? "CW" : isData(mode) ? "RTTY" : "TX";
    const auto dspToggle = [this](const QString& name, const QString& why) {
        if (dspKeys().contains(name)) {
            setDsp(name, !dspOn(name));
        } else {
            setLastError(why);
        }
    };

    if (key == QLatin1String("bandUp") || key == QLatin1String("bandDown")) {
        if (hold) {
            tab("Memory");  // RCL and STORE: the memories
            return;
        }
        QStringList bands = shownBands();
        bands.removeAll(QStringLiteral("WWV"));
        bands.removeAll(QStringLiteral("GEN"));
        if (bands.isEmpty()) {
            return;
        }
        // The band list runs from the lowest band up.
        const qsizetype at = bands.indexOf(BandSettings::bandForFrequency(m_slice->frequency()));
        const qsizetype n = bands.size();
        const bool up = key == QLatin1String("bandUp");
        selectBand(bands.at(at < 0 ? 0 : (at + (up ? 1 : n - 1)) % n));
    } else if (key == QLatin1String("freqEnt")) {
        emit frequencyEntryRequested();
    } else if (key == QLatin1String("rec")) {
        tab(txTab);
    } else if (key == QLatin1String("atu")) {
        if (!hold) {
            atuPressed();
            return;
        }
        // ANT: the next of the radio's antenna sockets, the receiver with it
        // where it was on the same one; never while transmitting.
        if (radioTransmitting() || transmitting()) {
            return;
        }
        QStringList ants;
        for (const QString& a : txAntennas()) {
            if (a.startsWith(QLatin1String("ANT"))) ants << a;
        }
        const QString now = txAntenna();
        if (ants.size() < 2) {
            return;
        }
        const QString next = ants.at((ants.indexOf(now) + 1) % ants.size());
        const bool both = rxAntenna() == now;
        setTxAntenna(next);
        if (both) setRxAntenna(next);
    } else if (key == QLatin1String("xmit")) {
        if (hold) {
            toggleTune();
        } else if (tuning()) {
            // As on the KX3, a tap ends TUNE (it does not key over it).
            toggleTune();
        } else {
            togglePtt();
        }
    } else if (key == QLatin1String("mode")) {
        const bool low = m_slice->frequency() < 10.0
            && BandSettings::bandForFrequency(m_slice->frequency()) != QLatin1String("60m");
        const QStringList offered = modes();
        if (hold) {
            // ALT: the other of a pair.
            static const QHash<QString, QString> other{
                {QStringLiteral("USB"), QStringLiteral("LSB")}, {QStringLiteral("LSB"), QStringLiteral("USB")},
                {QStringLiteral("DIGU"), QStringLiteral("DIGL")}, {QStringLiteral("DIGL"), QStringLiteral("DIGU")},
                {QStringLiteral("AM"), QStringLiteral("SAM")}, {QStringLiteral("SAM"), QStringLiteral("AM")},
                {QStringLiteral("FM"), QStringLiteral("NFM")}, {QStringLiteral("NFM"), QStringLiteral("FM")},
                {QStringLiteral("CWU"), QStringLiteral("CWL")}, {QStringLiteral("CWL"), QStringLiteral("CWU")}};
            const QString to = other.value(mode);
            if (offered.contains(to)) {
                chooseMode(to);
            } else {
                setLastError(tr("%1 has no alternate mode on this radio.").arg(mode));
            }
            return;
        }
        // The KX3's round: SSB, CW, AM, FM (its manual, page 10); data has a
        // key of its own.
        const QStringList round{low ? QStringLiteral("LSB") : QStringLiteral("USB"), QStringLiteral("CW"),
                                QStringLiteral("AM"), QStringLiteral("FM")};
        int at = isSsb(mode) ? 0 : isCw(mode) ? 1 : isAm(mode) ? 2 : isFm(mode) ? 3 : -1;
        for (int i = 0; i < round.size(); ++i) {
            at = (at + 1) % int(round.size());
            if (offered.contains(round.at(at))) {
                chooseMode(round.at(at));
                return;
            }
        }
    } else if (key == QLatin1String("data")) {
        if (!hold) {
            chooseMode(mode == QLatin1String("DIGU") ? QStringLiteral("RTTY") : QStringLiteral("DIGU"));
        } else if (isCw(mode)) {
            setCwDecoderEnabled(!cwDecoderEnabled());
        } else if (mode == QLatin1String("RTTY")) {
            setRttyDecoderEnabled(!rttyDecoderEnabled());
        } else {
            tab("RTTY");
        }
    } else if (key == QLatin1String("ab")) {
        if (!sliceByLetter(QStringLiteral("B"))) {
            setLastError(tr("There is no slice B yet: A▸B makes one."));
            return;
        }
        maestroKey(QStringLiteral("ab"), QString(), true);  // A<>B
    } else if (key == QLatin1String("rev")) {
        // REV: slice B heard alone while the key is held down, then back.
        if (hold == m_kx3Rev) {
            return;
        }
        SliceModel* a = sliceByLetter(QStringLiteral("A"));
        SliceModel* b = sliceByLetter(QStringLiteral("B"));
        if (hold) {
            if (!a || !b) {
                setLastError(tr("There is no slice B yet: A▸B makes one."));
                return;
            }
            m_kx3RevMuteA = a->audioMute();
            m_kx3RevMuteB = b->audioMute();
            a->setAudioMute(true);
            b->setAudioMute(false);
        } else {
            if (a) a->setAudioMute(m_kx3RevMuteA);
            if (b) b->setAudioMute(m_kx3RevMuteB);
        }
        m_kx3Rev = hold;
    } else if (key == QLatin1String("aToB")) {
        if (hold) {
            // SPLIT: with both VFOs there, B transmits, or A again; without a
            // B the app's own split makes one. (Its split by XIT as it is.)
            const SliceModel* a = sliceByLetter(QStringLiteral("A"));
            const SliceModel* b = sliceByLetter(QStringLiteral("B"));
            if (a && b && splitMethod() == QLatin1String("slice")) {
                makeTxSlice(b->isTxSlice() ? a->sliceId() : b->sliceId());
            } else {
                toggleSplit();
            }
        } else {
            const SliceModel* from = sliceByLetter(QStringLiteral("A"));
            SliceModel* to = sliceByLetter(QStringLiteral("B"));
            // Tapped again: A's mode and filter too (its manual, page 11).
            if (from && to && std::abs(from->frequency() - to->frequency()) < 1e-6) {
                const int lo = from->filterLow(), hi = from->filterHigh();
                const bool other = to->mode() != from->mode();
                if (other) to->setMode(from->mode());
                const QPointer<SliceModel> keep(to);
                QTimer::singleShot(other ? 400 : 0, this, [keep, lo, hi] {
                    if (keep) keep->setFilterWidth(lo, hi);
                });
                return;
            }
            const bool newB = !to;
            maestroKey(QStringLiteral("ab"), QString(), false);
            // On the KX3 A>B copies the frequency as it is and the large knob
            // stays on A: a B made now comes above A and becomes the slice in
            // use (the Maestro's way), so it is put right once it is there.
            for (int ms : {700, 1400, 2200}) {
                if (!newB) break;
                QTimer::singleShot(ms, this, [this] {
                    const SliceModel* a = sliceByLetter(QStringLiteral("A"));
                    SliceModel* b = sliceByLetter(QStringLiteral("B"));
                    if (a && b && m_slice.data() == b) {
                        b->setFrequency(a->frequency());
                        selectSlice(a->sliceId());
                    }
                });
            }
        }
    } else if (key == QLatin1String("rit")) {
        if (hold) runFunctionKey(kFnKx3First);
        else setRitOn(!ritOn());
    } else if (key == QLatin1String("xit")) {
        if (hold) runFunctionKey(kFnKx3First + 1);
        else setXitOn(!xitOn());
    } else if (key == QLatin1String("pre")) {
        if (hold) {
            dspToggle(QStringLiteral("NR"), tr("Noise reduction is not offered in %1.").arg(mode));
            return;
        }
        // The next preamp step up, after the highest off.
        const int next = std::max(0, rfGain()) + rfGainStep();
        setRfGain(next > rfGainHigh() ? 0 : next);
    } else if (key == QLatin1String("attn")) {
        if (hold) {
            dspToggle(QStringLiteral("NB"), tr("The noise blanker is not offered in %1.").arg(mode));
        } else if (rfGainLow() < 0) {
            setRfGain(rfGain() < 0 ? 0 : -rfGainStep());
        } else {
            setLastError(tr("This radio has no attenuator."));
        }
    } else if (key == QLatin1String("apf")) {
        if (hold) dspToggle(QStringLiteral("ANF"), tr("The automatic notch is not offered in %1.").arg(mode));
        else dspToggle(QStringLiteral("APF"), tr("The audio peak filter works in CW."));
    } else if (key == QLatin1String("spot")) {
        if (hold) {
            // CWT, the KX3's tuning aid: the display close in on the filter,
            // again back to the span it had.
            const double now = panBandwidthMhz();
            if (now <= 0.0) {
                return;
            }
            if (m_kx3SpanBefore > 0.0) {
                zoom(m_kx3SpanBefore / now);
                m_kx3SpanBefore = 0.0;
                return;
            }
            const double wanted = std::max(0.004, 4.0 * (m_slice->filterHigh() - m_slice->filterLow()) / 1e6);
            if (wanted < now) {
                m_kx3SpanBefore = now;
                zoom(wanted / now);
            }
        } else if (isCw(mode)) {
            requestCwAutotune();
        } else if (mode == QLatin1String("RTTY")) {
            rttyAutotune();
        } else {
            setLastError(tr("SPOT tunes onto a signal in CW and RTTY."));
        }
    } else if (key == QLatin1String("cmp")) {
        if (hold) tab("CW");  // PITCH
        else setProcEnabled(!procEnabled());
    } else if (key == QLatin1String("dly")) {
        if (!hold) {
            tab(isCw(mode) ? "CW" : "TX");
        } else if (isCw(mode)) {
            setCwBreakIn(!cwBreakIn());
        } else {
            setPhone(QStringLiteral("voxOn"), phone().value(QStringLiteral("voxOn")).toBool() ? 0 : 1);
        }
    } else if (key == QLatin1String("rate")) {
        if (!hold) {
            m_kx3StepBefore = 0;
            maestroKey(QStringLiteral("step"), m_slice->letter(), false);
        } else if (m_kx3StepBefore > 0) {
            setStepHz(m_kx3StepBefore);  // KHZ again: the step it had
            m_kx3StepBefore = 0;
        } else if (stepHz() != 1000) {
            m_kx3StepBefore = stepHz();
            setStepHz(1000);
        }
    } else if (key == QLatin1String("disp")) {
        if (hold) openSetup(0);
        else tab("View");
    } else if (key == QLatin1String("mon")) {
        if (isCw(mode)) setCwSidetone(!cwSidetone());
        else setMonitor(!monitor());
    } else if (key == QLatin1String("norm")) {
        const QVector<int> widths = ModeFilters::widthsForMode(mode);
        if (widths.isEmpty()) {
            return;
        }
        // Held again: the filter it had before (its manual, page 12).
        const int lo = m_slice->filterLow(), hi = m_slice->filterHigh();
        if (m_kx3Norm.slice == m_slice->sliceId() && m_kx3Norm.mode == mode && lo == m_kx3Norm.setLo && hi == m_kx3Norm.setHi) {
            m_slice->setFilterWidth(m_kx3Norm.lo, m_kx3Norm.hi);
            m_kx3Norm = {};
            return;
        }
        m_kx3Norm = {m_slice->sliceId(), mode, lo, hi, 0, 0};
        const int nominal = normalWidthHz(mode);
        setFilterWidth(*std::min_element(widths.cbegin(), widths.cend(), [nominal](int a, int b) {
            return std::abs(a - nominal) < std::abs(b - nominal);
        }));
        m_kx3Norm.setLo = m_slice->filterLow();
        m_kx3Norm.setHi = m_slice->filterHigh();
    }
}

} // namespace AetherSDR::mobile
