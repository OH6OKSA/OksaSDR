// Roadmap 455 (the user, 2026-12-20: a layout in the Maestro C's spirit,
// "vapaasti ohjelmoitavia kuten maestrossa ja pitkä painallus vaihtaa f4-f6",
// "vertaa maestroon"): the controls of the Maestro's front panel as the
// Own layouts blocks Slice knobs, Transmit keys, A / B keys and VFO knob B,
// working as its user guide (chapter 33) has them:
//  - the slice knobs concentric: inner AF, outer AGC-T (squelch in FM);
//    the inner pressed solo (short) or mute (long);
//  - the filter knobs: inner low edge, outer high edge, or after a long
//    press centre and width; a short press the next preset width;
//  - the transmit knob: inner mic level (CW speed in CW), outer RF power;
//    pressed, the TX tab;
//  - RX A / B on and off (a long press RIT), TX A / B the transmitter (a
//    long press XIT; TX B with no B a split), A·B copies A to B (a long
//    press A<>B: the two swapped, as the Maestro's key has it printed under
//    it), Step and Lock per slice;
//  - F1-F3, a long press F4-F6, each with any button function of the MIDI
//    map.

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "core/MidiControlManager.h"
#include "gui/ModeFilterPresets.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// F1-F6, then the KX3 layout's PF1 and PF2 (roadmap 558).
QString fKeyKey(int key)
{
    return key < 6 ? QStringLiteral("MobileMaestroF%1").arg(key + 1) : QStringLiteral("MobileKx3PF%1").arg(key - 5);
}
QString filterModeKey(const QString& letter) { return QStringLiteral("MobileMaestroFilter%1").arg(letter); }
bool isFm(const QString& mode)
{
    return mode == QLatin1String("FM") || mode == QLatin1String("NFM") || mode == QLatin1String("DFM");
}
bool isCw(const QString& mode)
{
    return mode == QLatin1String("CW") || mode == QLatin1String("CWL") || mode == QLatin1String("CWU");
}
// A>B's offset for a new B, as the Maestro's (user guide 33.1).
int abOffsetHz(const QString& mode)
{
    if (mode == QLatin1String("AM") || mode == QLatin1String("SAM") || isFm(mode)) return 10000;
    if (mode == QLatin1String("USB") || mode == QLatin1String("LSB")) return 5000;
    if (isCw(mode) || mode == QLatin1String("RTTY")) return 1000;
    return 500;
}
} // namespace

SliceModel* MobileEngine::sliceByLetter(const QString& letter) const
{
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s && s->letter() == letter) {
            return s;
        }
    }
    return nullptr;
}

QVariantMap MobileEngine::maestroState() const
{
    QVariantMap out;
    for (const QString& letter : {QStringLiteral("A"), QStringLiteral("B")}) {
        const SliceModel* s = sliceByLetter(letter);
        QVariantMap m;
        m.insert(QStringLiteral("exists"), s != nullptr);
        if (s) {
            m.insert(QStringLiteral("active"), s == m_slice.data());
            m.insert(QStringLiteral("tx"), s->isTxSlice());
            m.insert(QStringLiteral("rit"), s->ritOn());
            m.insert(QStringLiteral("xit"), s->xitOn());
            m.insert(QStringLiteral("locked"), s->isLocked());
            m.insert(QStringLiteral("mute"), s->audioMute());
            m.insert(QStringLiteral("gain"), qRound(s->audioGain()));
            m.insert(QStringLiteral("agcT"), s->agcThreshold());
            m.insert(QStringLiteral("fm"), isFm(s->mode()));
            m.insert(QStringLiteral("squelch"), s->squelchLevel());
            m.insert(QStringLiteral("step"), s->stepHz());
            m.insert(QStringLiteral("lo"), s->filterLow());
            m.insert(QStringLiteral("hi"), s->filterHigh());
            m.insert(QStringLiteral("mode"), s->mode());
            m.insert(QStringLiteral("freq"), QString::number(s->frequency(), 'f', 6));
            m.insert(QStringLiteral("ritHz"), s->ritFreq());
            m.insert(QStringLiteral("xitHz"), s->xitFreq());
        }
        m.insert(QStringLiteral("centreWidth"),
                 AppSettings::instance().value(filterModeKey(letter), QStringLiteral("False")).toString() == QLatin1String("True"));
        out.insert(letter, m);
    }
    QStringList names;
    for (int k = 0; k < 6; ++k) {
        const QString id = AppSettings::instance().value(fKeyKey(k), QString()).toString();
        QString name;
        if (m_midi && !id.isEmpty()) {
            for (const MidiParam& p : m_midi->params()) {
                if (p.id == id) {
                    name = p.displayName;
                    break;
                }
            }
        }
        names << name;
    }
    out.insert(QStringLiteral("bank"), m_maestroBank);
    out.insert(QStringLiteral("keys"), names);
    out.insert(QStringLiteral("follow"), m_followId >= 0);
    out.insert(QStringLiteral("cw"), m_slice && isCw(m_slice->mode()));
    return out;
}

void MobileEngine::maestroKnob(const QString& letter, const QString& what, int steps)
{
    if (steps == 0) {
        return;
    }
    if (what == QLatin1String("mic")) {
        if (m_slice && isCw(m_slice->mode())) {
            setCwSpeed(std::clamp(cwSpeed() + steps, 5, 60));
        } else {
            setMicGainDb(std::clamp(micGainDb() + 0.5 * steps, -40.0, 30.0));
        }
        return;
    }
    if (what == QLatin1String("power")) {
        setRfPower(std::clamp(rfPower() + steps, 0, 100));
        return;
    }
    if (what == QLatin1String("vfo")) {
        midiTuneSlice(letter, steps);  // the VFO B knob (412's rule)
        return;
    }
    SliceModel* s = sliceByLetter(letter);
    if (!s) {
        return;
    }
    if (what == QLatin1String("af")) {
        s->setAudioGain(std::clamp(s->audioGain() + 2.0f * steps, 0.0f, 100.0f));
        if (s->audioMute()) {
            s->setAudioMute(false);  // the Maestro: a level change unmutes
        }
    } else if (what == QLatin1String("agc")) {
        if (isFm(s->mode())) {
            s->setSquelch(true, std::clamp(s->squelchLevel() + 2 * steps, 0, 100));
        } else {
            s->setAgcThreshold(std::clamp(s->agcThreshold() + 2 * steps, 0, 100));
        }
    } else {
        int lo = s->filterLow();
        int hi = s->filterHigh();
        constexpr int kStepHz = 50;
        if (what == QLatin1String("low")) {
            lo += kStepHz * steps;
        } else if (what == QLatin1String("high")) {
            hi += kStepHz * steps;
        } else if (what == QLatin1String("shift")) {
            lo += kStepHz * steps;
            hi += kStepHz * steps;
        } else if (what == QLatin1String("width")) {
            lo -= kStepHz / 2 * steps;
            hi += kStepHz / 2 * steps;
        } else {
            return;
        }
        if (hi - lo < 50) {
            return;  // never a filter narrower than 50 Hz or turned inside out
        }
        lo = std::clamp(lo, -12000, 12000);
        hi = std::clamp(hi, -12000, 12000);
        s->setFilterWidth(lo, hi);
    }
}

void MobileEngine::maestroPress(const QString& letter, const QString& what, bool hold)
{
    if (what == QLatin1String("tx")) {
        emit controlsSectionRequested(QStringLiteral("TX"), true);
        return;
    }
    SliceModel* s = sliceByLetter(letter);
    if (what == QLatin1String("filter")) {
        if (hold) {
            const bool cw = AppSettings::instance().value(filterModeKey(letter), QStringLiteral("False")).toString() == QLatin1String("True");
            AppSettings::instance().setValue(filterModeKey(letter), cw ? QStringLiteral("False") : QStringLiteral("True"));
            AppSettings::instance().save();
            return;
        }
        if (!s) {
            return;
        }
        // The next width of the mode's ladder after the one in use.
        const QVector<int> widths = ModeFilters::widthsForMode(s->mode());
        if (widths.isEmpty()) {
            return;
        }
        const int now = s->filterHigh() - s->filterLow();
        int next = widths.first();
        for (int w : widths) {
            if (w > now + 10) {
                next = w;
                break;
            }
        }
        ModeFilters::SliceContext ctx;
        ctx.diguOffset = s->diguOffset();
        ctx.diglOffset = s->diglOffset();
        ctx.rttyShift = s->rttyShift();
        const ModeFilters::Edges e = ModeFilters::edgesForWidth(s->mode(), next, ctx);
        s->setFilterWidth(e.lo, e.hi);
        return;
    }
    if (!s) {
        return;
    }
    if (what == QLatin1String("af")) {
        if (hold) {
            s->setAudioMute(!s->audioMute());
            return;
        }
        // Solo: the other slice muted, again unmuted.
        const QString other = letter == QLatin1String("A") ? QStringLiteral("B") : QStringLiteral("A");
        SliceModel* o = sliceByLetter(other);
        if (!o) {
            return;
        }
        if (m_maestroSoloOther == other && o->audioMute()) {
            o->setAudioMute(false);
            m_maestroSoloOther.clear();
        } else {
            o->setAudioMute(true);
            s->setAudioMute(false);
            m_maestroSoloOther = other;
        }
    } else if (what == QLatin1String("vfo")) {
        // Menu / Clr: an RIT or XIT offset back to zero; else the slice
        // becomes the one the screen works on.
        if (s->ritOn() || s->xitOn()) {
            if (s->ritOn()) s->setRit(true, 0);
            if (s->xitOn()) s->setXit(true, 0);
        } else if (s != m_slice.data()) {
            selectSlice(s->sliceId());
        }
    }
}

void MobileEngine::maestroKey(const QString& key, const QString& letter, bool hold, int index)
{
    if (key == QLatin1String("mox")) {
        togglePtt();
        return;
    }
    if (key == QLatin1String("tune")) {
        toggleTune();
        return;
    }
    if (key == QLatin1String("atu")) {
        if (hold) {
            m_session.radioModel().transmitModel().atuBypass();
        } else {
            atuPressed();
        }
        return;
    }
    if (key == QLatin1String("f")) {
        if (hold) {
            m_maestroBank = 1 - m_maestroBank;
            return;
        }
        runFunctionKey(m_maestroBank * 3 + std::clamp(index, 0, 2));
        return;
    }
    SliceModel* s = sliceByLetter(letter);
    SliceModel* a = sliceByLetter(QStringLiteral("A"));
    SliceModel* b = sliceByLetter(QStringLiteral("B"));
    if (key == QLatin1String("rx")) {
        if (hold) {
            if (s) s->setRit(!s->ritOn(), s->ritFreq());
            return;
        }
        if (s) {
            removeSlice(s->sliceId());
        } else if (letter == QLatin1String("A") || a) {
            addSlice();  // the Maestro: no B without A
        }
        return;
    }
    if (key == QLatin1String("tx")) {
        if (hold) {
            if (s) s->setXit(!s->xitOn(), s->xitFreq());
            return;
        }
        if (s) {
            s->setTxSlice(true);
        } else if (letter == QLatin1String("B") && a) {
            if (a != m_slice.data()) selectSlice(a->sliceId());
            toggleSplitUpHz(abOffsetHz(a->mode()));  // B made above A, TX on it
        }
        return;
    }
    if (key == QLatin1String("ab")) {
        if (!a) {
            return;
        }
        if (hold) {
            // A<>B: frequency, mode and filter swapped (the user's photo of
            // the Maestro, 2026-12-20: "A<>B" under the A·B key).
            if (!b) {
                return;
            }
            const double fa = a->frequency(), fb = b->frequency();
            const QString ma = a->mode(), mb = b->mode();
            const int la = a->filterLow(), ha = a->filterHigh(), lb = b->filterLow(), hb = b->filterHigh();
            if (ma != mb) {
                a->setMode(mb);
                b->setMode(ma);
            }
            a->setFrequency(fb);
            b->setFrequency(fa);
            // The mode's own filter comes with the mode: the swapped edges after it.
            const QPointer<SliceModel> pa(a), pb(b);
            QTimer::singleShot(ma != mb ? 400 : 0, this, [pa, pb, la, ha, lb, hb] {
                if (pa) pa->setFilterWidth(lb, hb);
                if (pb) pb->setFilterWidth(la, ha);
            });
            qCInfo(lcMobile).noquote() << "Maestro A<>B:" << fb << mb << "/" << fa << ma;
            return;
        }
        if (b) {
            b->tuneAndRecenter(a->frequency());
        } else {
            // A new B above A in A's mode; the transmitter stays on A.
            if (a != m_slice.data()) selectSlice(a->sliceId());
            const bool aTx = a->isTxSlice();
            toggleSplitUpHz(abOffsetHz(a->mode()));
            if (aTx) {
                const QPointer<SliceModel> keep(a);
                QTimer::singleShot(1500, this, [keep] {
                    if (keep) keep->setTxSlice(true);
                });
            }
        }
        return;
    }
    if (!s) {
        return;
    }
    if (key == QLatin1String("step")) {
        QVector<int> list = s->stepList();
        std::sort(list.begin(), list.end());
        if (list.isEmpty()) {
            return;
        }
        const int now = s->stepHz();
        int at = int(std::find(list.cbegin(), list.cend(), now) - list.cbegin());
        if (at >= list.size()) at = 0;
        const int next = list.at((at + (hold ? list.size() - 1 : 1)) % list.size());
        if (s == m_slice.data()) {
            setStepHz(next);
        } else {
            m_session.radioModel().sendCmdPublic(QStringLiteral("slice set %1 step=%2").arg(s->sliceId()).arg(next), nullptr);
        }
    } else if (key == QLatin1String("lock")) {
        s->setLocked(!s->isLocked());
    }
}

void MobileEngine::runFunctionKey(int key)
{
    const QString id = AppSettings::instance().value(fKeyKey(key), QString()).toString();
    const auto it = m_midiActions.constFind(id);
    if (id.isEmpty() || it == m_midiActions.cend()) {
        setLastError(key < kFnKx3First
                         ? tr("F%1 has no function yet: choose one in Radio Setup › MIDI/Keys › Maestro keys.").arg(key + 1)
                         : tr("PF%1 has no function yet: choose one in Radio Setup › MIDI/Keys › KX3 keys.").arg(key - kFnKx3First + 1));
        return;
    }
    qCInfo(lcMobile).noquote() << "function key" << key + 1 << id;
    it.value()(1.0f);
}

QString MobileEngine::functionKeyId(int key) const
{
    return AppSettings::instance().value(fKeyKey(key), QString()).toString();
}

QVariantList MobileEngine::maestroFunctions() const
{
    QVariantList out;
    if (!m_midi) {
        return out;
    }
    for (const MidiParam& p : m_midi->params()) {
        if (p.type != MidiParamType::Toggle && p.type != MidiParamType::Trigger) {
            continue;
        }
        out.append(QVariantMap{{QStringLiteral("id"), p.id}, {QStringLiteral("name"), p.displayName},
                               {QStringLiteral("category"), p.category}});
    }
    return out;
}

void MobileEngine::setMaestroFunction(int key, const QString& id)
{
    if (key < 0 || key >= kFnKx3First + 2) {
        return;
    }
    AppSettings::instance().setValue(fKeyKey(key), id);
    AppSettings::instance().save();
}

} // namespace AetherSDR::mobile
