// MIDI controllers (roadmap 54): Lynovation's CTR2-MIDI / CTR2-Dial and any
// other MIDI controller, over Bluetooth LE (paired in the app on an iPhone or
// iPad, in Audio MIDI Setup on a Mac) or USB, as the desktop's MIDI mapping:
// the engine's MidiControlManager (RtMidi on CoreMIDI) reads the controller,
// and MidiSettings keeps the bindings and imports a SmartSDR ".map" (the
// files Lynovation ships for SmartSDR for iOS / macOS) or the desktop's XML
// profile. The functions are the app's own, under the desktop's ids, so the
// same maps work. Transmitting from MIDI (PTT, MOX, TUNE, ATU, the CW
// paddles, the F1-F12 macros) stays off until the operator turns it on, and
// a transmission a controller keyed ends when the controller goes. Android: RtMidi has no
// backend there yet (its AMIDI one needs API 29), so the page says so.

#include "MobileEngine.h"

#include "MidiPairing.h"
#include "QsoLog.h"
#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "gui/ModeFilterPresets.h"

#ifdef HAVE_MIDI
#include "core/MidiControlManager.h"
#include "core/MidiSettings.h"
#endif

#include <QScopedValueRollback>
#include <QDateTime>
#include <QLoggingCategory>
#include <QUrl>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

#if defined(HAVE_MIDI)

namespace {
// Ports are listed again this often while a controller is open or waited
// for, so one switched on (or paired) later is opened by itself and one
// switched off is closed. Each listing makes a CoreMIDI client, so not
// when there is nothing to watch; Radio Setup › MIDI/Keys lists them itself.
constexpr int kMidiWatchMs = 4000;
// The VFO knob tunes from its own target while it turns: the radio's
// frequency echo lags the commands (the desktop's 250 ms).
constexpr int kMidiTuneIdleMs = 250;
// The last-message line is updated at most this often.
constexpr int kMidiActivityMs = 200;
// A turn of the VFO knob starts after this long without its messages; the
// first few messages and steps of each turn go to the log.
constexpr int kMidiVfoTurnGapMs = 1500;
constexpr int kMidiVfoLogPerTurn = 6;
const QString kMidiVfoParam = QStringLiteral("rx.tuneKnob");
// One-count steps in one direction, this many in a row, make a position: a
// CTR2's SliderA sends one a click, a wheel 64 +/- 1, 10 or 50 (its manual),
// and an accelerating encoder seldom ramps by exactly one this long.
constexpr int kMidiVfoPositionRun = 6;
const QString kMidiTransmitKey = QStringLiteral("MobileMidiTransmit");
// Roadmap 433: the ready map in use whose controller folds a layer onto its
// normal controls ("starlight"), or empty.
const QString kMidiAliasKey = QStringLiteral("MobileMidiAlias");
const QString kStarlightMap = QStringLiteral(":/midi/Hercules DJControl Starlight.xml");

// The Hercules DJControl Starlight (Juan Carlos EA5WA's MIDI Scope readings
// and map, GitHub #28 and his mail of 2026-12-18): SHIFT moves deck A from
// channel 2 to 5 and deck B from 3 to 6, same numbers; in its normal layer the
// jog (CC 9) sends nothing for a slow turn, with SHIFT every tick. The pads
// have two pages: Hot Cue (notes 0-3; 8-11 with SHIFT) with FX (0x20-0x23;
// 0x28-0x2B with SHIFT), and Loop (0x10-0x13) with Sampler (0x30-0x33;
// 0x38-0x3B with SHIFT). Folded here, SHIFT gives the same controls and each
// page one set of notes. CC 10 (a jog pressed on top, on units that send it)
// tunes as CC 9. Channels 0-based.
void starlightAlias(int& channel, MidiBinding::MsgType& type, int& number)
{
    if (channel == 4 || channel == 5) {
        channel -= 3;
    }
    if ((channel == 1 || channel == 2) && type == MidiBinding::CC && (number == 10 || number == 2)) {
        // CC 10 tunes as CC 9; the Bass knob (CC 2, his "same as Filter
        // mode") as the Filter knob (CC 1).
        number = number == 10 ? 9 : 1;
    }
    // His map gives both decks' Play (MOX) and Cue (TUNE) one function
    // each: deck B's as deck A's (roadmap 434). The headphones buttons are
    // each deck's own since roadmap 443: they select the deck's slice.
    if (channel == 2 && (type == MidiBinding::NoteOn || type == MidiBinding::NoteOff)
        && (number == 7 || number == 6)) {
        channel = 1;
    }
    if ((channel == 6 || channel == 7) && (type == MidiBinding::NoteOn || type == MidiBinding::NoteOff)
        && number < 0x40) {
        number &= ~0x08;
        if (number >= 0x20) {
            number -= 0x20;
        }
    }
}
// A preference save (the device to return to, connect by itself). MidiSettings
// refuses one while midi.settings cannot be read or parsed, so that a damaged
// file stays for the operator to restore (upstream #6846). On a phone or a
// tablet nobody can reach that file: there the bindings in use replace it, as
// before the refusal, and the preference is saved with them (roadmap 154).
void saveMidiPreferences(MidiControlManager* midi)
{
    if (MidiSettings::instance().save() || !midi) {
        return;
    }
    const bool rewritten = MidiSettings::instance().saveBindings(midi->bindings());
    qCWarning(lcMobile) << "MIDI: midi.settings could not be read; rewritten from the bindings in use:"
                        << (rewritten ? "saved" : "not saved");
}

} // namespace

void MobileEngine::setupMidi()
{
    // Android: its MidiManager in RtMidi's place (no backend there).
    setupPlatformMidi();
    m_midi = new MidiControlManager(this);
    registerMidiFunctions();
    MidiSettings::instance().load();
    for (const MidiBinding& b : MidiSettings::instance().loadBindings()) {
        if (m_midi->findParam(b.paramId)) {
            m_midi->addBinding(b);
        }
    }
    midiSetAlias(AppSettings::instance().value(kMidiAliasKey, QString()).toString());
    connect(m_midi, &MidiControlManager::paramActionTrace, this,
            [this](const QString& paramId, float value, quint64, quint64, quint64, const TxCoordinator::Request&) {
                midiAction(paramId, value);
            });
    connect(m_midi, &MidiControlManager::relativeAction, this, [this](const QString& paramId, int steps) {
        if (MidiControlManager::isVfoTuneKnob(paramId)) {
            // A position decodes as steps one way whichever way it turns
            // (Hanno Vogels DK3HV's CTR2 in its knob mode 2): not tuned.
            if (m_midiVfoPosition) {
                return;
            }
            if (m_midiVfoStepsLogged < kMidiVfoLogPerTurn) {
                ++m_midiVfoStepsLogged;
                // Roadmap 430: which knob, when a slice has its own (412).
                qCInfo(lcMobile).noquote() << (paramId.startsWith(QLatin1String("rx.tuneKnobSlice"))
                                                   ? QStringLiteral("MIDI: VFO knob, slice %1").arg(paramId.mid(16))
                                                   : QStringLiteral("MIDI: VFO knob"))
                                           << (steps > 0 ? QStringLiteral("+%1").arg(steps) : QString::number(steps))
                                           << "step(s) of" << stepHz() << "Hz";
            }
            if (paramId.startsWith(QLatin1String("rx.tuneKnobSlice"))) {
                midiTuneSlice(paramId.mid(16), steps);
            } else {
                midiTune(steps);
            }
        }
    });
    connect(m_midi, &MidiControlManager::midiActivity, this, [this](int channel, int type, int number, int value) {
        // The VFO knob's raw values, a few at the start of each turn: the
        // encoding a controller uses (64 +/- n, 1 / 127, 0 / 127 ...) is
        // read from them, and the steps above show how they were taken.
        // Roadmap 430 (Juan Carlos EA5WA's jogs, GitHub #28): the per-slice
        // knobs (412) too, named by their slice.
        for (const MidiBinding& b : m_midi->bindings()) {
            if (!MidiControlManager::isVfoTuneKnob(b.paramId) || static_cast<int>(b.msgType) != type
                || (type != MidiBinding::PitchBend && b.number != number) || (b.channel >= 0 && b.channel != channel)) {
                continue;
            }
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - m_midiVfoLogMs > kMidiVfoTurnGapMs) {
                m_midiVfoRawLogged = 0;
                m_midiVfoStepsLogged = 0;
            }
            m_midiVfoLogMs = now;
            if (m_midiVfoRawLogged < kMidiVfoLogPerTurn) {
                ++m_midiVfoRawLogged;
                qCInfo(lcMobile).noquote() << (b.paramId == kMidiVfoParam
                                                   ? QStringLiteral("MIDI: VFO knob sent")
                                                   : QStringLiteral("MIDI: VFO knob, slice %1 sent").arg(b.paramId.mid(16)))
                                           << (type == MidiBinding::PitchBend ? QStringLiteral("pitch bend = %1").arg(value)
                                                                              : QStringLiteral("CC %1 = %2").arg(number).arg(value))
                                           << QStringLiteral("channel %1,").arg(channel + 1)
                                           << (b.relative ? "relative" : "not relative") + QString(b.inverted ? ", inverted" : "");
            }
            // The position watch stays the main knob's, as before 430.
            if (type == MidiBinding::CC && b.paramId == kMidiVfoParam) {
                midiVfoWatchPosition(number, value);
            }
            break;
        }
        QString what;
        switch (type) {
        case MidiBinding::CC: what = QStringLiteral("CC %1 = %2").arg(number).arg(value); break;
        case MidiBinding::NoteOn: what = value > 0 ? tr("Note %1 on").arg(number) : tr("Note %1 off").arg(number); break;
        case MidiBinding::NoteOff: what = tr("Note %1 off").arg(number); break;
        default: what = tr("Pitch bend = %1").arg(value); break;
        }
        m_midiActivityPending = tr("%1, channel %2").arg(what).arg(channel + 1);
        if (!m_midiActivityTimer.isActive()) {
            m_midiActivityTimer.start();
        }
    });
    m_midiActivityTimer.setSingleShot(true);
    m_midiActivityTimer.setInterval(kMidiActivityMs);
    connect(&m_midiActivityTimer, &QTimer::timeout, this, [this] {
        if (m_midiActivityPending != m_midiActivity) {
            m_midiActivity = m_midiActivityPending;
            emit midiActivityChanged();
        }
    });
    connect(m_midi, &MidiControlManager::learnCompleted, this, [this](const QString& paramId, const MidiBinding& b) {
        m_keyLearnId.clear();
        const MidiParam* p = m_midi->findParam(paramId);
        // A control another function has: the dispatch answers only the one
        // learned last, so the other would stop without a word (Rich Yost
        // N2RY's log, build 170: Slice volume took the VFO knob's CC 100).
        // Undone and asked on the row (roadmap 73); the desktop's typed form
        // asks the same, by the same overlap rule.
        QStringList shadowedIds;
        QStringList shadowedNames;
        for (const MidiBinding& cur : m_midi->bindings()) {
            const bool sameSource = cur.msgType == b.msgType
                && (b.msgType == MidiBinding::PitchBend || cur.number == b.number)
                && (cur.channel < 0 || b.channel < 0 || cur.channel == b.channel);
            if (cur.paramId != paramId && sameSource) {
                const MidiParam* cp = m_midi->findParam(cur.paramId);
                shadowedIds << cur.paramId;
                shadowedNames << (cp ? cp->displayName : cur.paramId);
            }
        }
        if (!shadowedIds.isEmpty()) {
            m_midi->removeBinding(paramId);
            if (m_midiBeforeLearn) {
                for (const MidiBinding& old : std::as_const(*m_midiBeforeLearn)) {
                    if (old.paramId == paramId) {
                        m_midi->addBinding(old);
                    }
                }
            }
            m_midiConflictParam = paramId;
            m_midiConflictBinding = std::make_shared<MidiBinding>(b);
            m_midiConflictIds = shadowedIds;
            m_midiConflictText = tr("%1 is already the %2's.").arg(b.sourceDisplayName(), shadowedNames.join(QStringLiteral(", ")));
            qCInfo(lcMobile).noquote() << QStringLiteral("MIDI: learn %1 caught %2, already the %3's: asked")
                                              .arg(p ? p->displayName : paramId, b.sourceDisplayName(), shadowedNames.join(QStringLiteral(", ")));
            emit midiChanged();
            return;
        }
        qCInfo(lcMobile).noquote() << "MIDI: learned" << b.sourceDisplayName() << "for" << (p ? p->displayName : paramId)
                                   << (b.relative ? "(relative)" : "");
        midiSaveBindings();
        emit midiChanged();
    });
    // Roadmap 432: the rest of the turn that did a VFO knob's Learn waited in
    // the queue while the app saved the binding and redrew the list; dropped,
    // not tuned in one jump (Juan Carlos EA5WA's log: +487 steps at once).
    connect(m_midi, &MidiControlManager::learnTurnDropped, this, [this](const QString& paramId, int messages) {
        const MidiParam* p = m_midi->findParam(paramId);
        qCInfo(lcMobile).noquote() << QStringLiteral("MIDI: %1, %2 message(s) of the turn that did the Learn dropped (they waited for the app)")
                                          .arg(p ? p->displayName : paramId)
                                          .arg(messages);
    });
    connect(m_midi, &MidiControlManager::portOpened, this, [this](const QString& name) {
        qCInfo(lcMobile).noquote() << "MIDI: opened" << name << "," << m_midi->bindings().size() << "bindings";
        for (const MidiBinding& b : m_midi->bindings()) {
            if (b.paramId == kMidiVfoParam) {
                qCInfo(lcMobile).noquote() << "MIDI: VFO knob on" << b.sourceDisplayName()
                                           << QString(b.relative ? "(relative" : "(not relative") + (b.inverted ? ", inverted)" : ")");
            }
        }
        MidiSettings::instance().setLastDevice(name);
        saveMidiPreferences(m_midi);
        emit midiChanged();
    });
    connect(m_midi, &MidiControlManager::portClosed, this, [this] {
        midiEndTransmit(QStringLiteral("MIDI controller gone"));
        emit midiChanged();
    });
    connect(m_midi, &MidiControlManager::portError, this, [this](const QString& error) {
        qCWarning(lcMobile).noquote() << "MIDI:" << error;
        setLastError(tr("MIDI: %1").arg(error));
    });
    m_midiTuneIdle.setSingleShot(true);
    m_midiTuneIdle.setInterval(kMidiTuneIdleMs);
    connect(&m_midiTuneIdle, &QTimer::timeout, this, [this] { m_midiTuneTargetMhz = -1.0; });
    m_midiWatchTimer.setInterval(kMidiWatchMs);
    connect(&m_midiWatchTimer, &QTimer::timeout, this, [this] {
        if (m_midi->isOpen()
            || (MidiSettings::instance().autoConnect() && !MidiSettings::instance().lastDevice().isEmpty())) {
            midiWatch();
        }
    });
    if (m_first) {
        return;   // one MIDI port, the first engine's (413 a)
    }
    m_midiWatchTimer.start();
    qCInfo(lcMobile).noquote() << "MIDI:" << m_midi->bindings().size() << "bindings kept, auto-connect"
                               << MidiSettings::instance().autoConnect() << "to"
                               << (MidiSettings::instance().lastDevice().isEmpty() ? QStringLiteral("(none yet)")
                                                                                   : MidiSettings::instance().lastDevice());
    midiWatch();
}

void MobileEngine::registerMidiFunctions()
{
    using P = MidiParamType;
    const auto reg = [this](const char* id, const QString& name, const QString& category, P type, float lo, float hi,
                            std::function<void(float)> action, bool tx = false) {
        m_midi->registerParam({QString::fromLatin1(id), name, category, type, lo, hi, {}, {}});
        m_midiActions.insert(QString::fromLatin1(id), std::move(action));
        if (tx) {
            m_midiTxFunctions.insert(QString::fromLatin1(id));
        }
    };
    const QString tuning = tr("Tuning");
    const QString bandMode = tr("Band and mode");
    const QString receive = tr("Receive");
    const QString transmit = tr("Transmit");

    // ---- Tuning ----
    // The knob itself comes through relativeAction (midiTune).
    reg("rx.tuneKnob", tr("VFO knob"), tuning, P::Slider, 0, 127, [](float) {});
    // Roadmap 412 (Juan Carlos EA5WA, GitHub #28: a Hercules DJ Control
    // Starlight's two jogs for two slices): a knob for each slice by its
    // letter, tuning that slice whichever is active.
    for (const char* letter : {"A", "B", "C", "D"}) {
        reg(QByteArray("rx.tuneKnobSlice").append(letter).constData(), tr("VFO knob, slice %1").arg(QLatin1String(letter)),
            tuning, P::Slider, 0, 127, [](float) {});
    }
    const auto stepTo = [this](int direction) {
        QList<int> steps = stepList();
        std::sort(steps.begin(), steps.end());
        if (steps.isEmpty()) {
            return;
        }
        const int now = stepHz();
        int next = now;
        if (direction > 0) {
            const auto it = std::upper_bound(steps.cbegin(), steps.cend(), now);
            next = it != steps.cend() ? *it : steps.last();
        } else {
            const auto it = std::lower_bound(steps.cbegin(), steps.cend(), now);
            next = it != steps.cbegin() ? *(it - 1) : steps.first();
        }
        if (next != now) {
            setStepHz(next);
        }
    };
    reg("rx.stepUp", tr("Step larger"), tuning, P::Trigger, 0, 1, [stepTo](float) { stepTo(1); });
    reg("rx.stepDown", tr("Step smaller"), tuning, P::Trigger, 0, 1, [stepTo](float) { stepTo(-1); });
    // A step down / up, as one detent of the VFO knob: for keys that stand
    // in for a knob (roadmap 286: the Ulanzi Dial's top keys, where an iPad
    // keeps its knob as the volume).
    reg("rx.tuneStepDown", tr("Tune down a step"), tuning, P::Trigger, 0, 1, [this](float) { midiTune(-1); });
    reg("rx.tuneStepUp", tr("Tune up a step"), tuning, P::Trigger, 0, 1, [this](float) { midiTune(1); });
    const auto megahertz = [this](double by) {
        if (m_slice) {
            tuneTo(m_slice->frequency() + by);
        }
    };
    reg("global.tuneUp1mhz", tr("Up 1 MHz"), tuning, P::Trigger, 0, 1, [megahertz](float) { megahertz(1.0); });
    reg("global.tuneDown1mhz", tr("Down 1 MHz"), tuning, P::Trigger, 0, 1, [megahertz](float) { megahertz(-1.0); });
    reg("global.panZoomIn", tr("Zoom in"), tuning, P::Trigger, 0, 1, [this](float) { zoom(0.5); });
    reg("global.panZoomOut", tr("Zoom out"), tuning, P::Trigger, 0, 1, [this](float) { zoom(2.0); });
    reg("global.splitToggle", tr("Split"), tuning, P::Trigger, 0, 1, [this](float) { toggleSplit(); });
    // The frequency entry (the F key's), for an own key or a button (210).
    reg("global.freqEntry", tr("Frequency entry"), tuning, P::Trigger, 0, 1, [this](float) { emit frequencyEntryRequested(); });

    // ---- Band and mode ----
    const auto bandStep = [this](int direction) {
        QStringList list = bands();
        list.removeAll(QStringLiteral("WWV"));
        list.removeAll(QStringLiteral("GEN"));
        if (list.isEmpty() || !m_slice) {
            return;
        }
        const int at = list.indexOf(QsoLog::bandOf(m_slice->frequency()));
        const int next = at < 0 ? 0 : (at + direction + list.size()) % list.size();
        selectBand(list.at(next));
    };
    reg("global.bandUp", tr("Band up"), bandMode, P::Trigger, 0, 1, [bandStep](float) { bandStep(1); });
    reg("global.bandDown", tr("Band down"), bandMode, P::Trigger, 0, 1, [bandStep](float) { bandStep(-1); });
    static const char* const kBandIds[][2] = {{"global.band160m", "160m"}, {"global.band80m", "80m"},
                                              {"global.band60m", "60m"},   {"global.band40m", "40m"},
                                              {"global.band30m", "30m"},   {"global.band20m", "20m"},
                                              {"global.band17m", "17m"},   {"global.band15m", "15m"},
                                              {"global.band12m", "12m"},   {"global.band10m", "10m"},
                                              {"global.band6m", "6m"}};
    for (const auto& b : kBandIds) {
        const QString band = QString::fromLatin1(b[1]);
        reg(b[0], tr("Band %1").arg(band), bandMode, P::Trigger, 0, 1, [this, band](float) { selectBand(band); });
    }
    const auto modeStep = [this](int direction) {
        const QStringList list = modes();
        if (list.isEmpty()) {
            return;
        }
        const int at = list.indexOf(mode());
        chooseMode(list.at(at < 0 ? 0 : (at + direction + list.size()) % list.size()));
    };
    reg("global.modeUp", tr("Mode next"), bandMode, P::Trigger, 0, 1, [modeStep](float) { modeStep(1); });
    reg("global.modeDown", tr("Mode previous"), bandMode, P::Trigger, 0, 1, [modeStep](float) { modeStep(-1); });
    for (const char* m : {"USB", "LSB", "CW", "AM", "SAM", "FM", "DIGU", "DIGL", "RTTY"}) {
        const QString name = QString::fromLatin1(m);
        reg(QByteArray("global.mode").append(m).constData(), tr("Mode %1").arg(name), bandMode, P::Trigger, 0, 1,
            [this, name](float) {
                if (modes().contains(name)) {
                    chooseMode(name);
                }
            });
    }
    const auto filterStep = [this](int direction) {
        QList<int> widths = filterPresets();
        std::sort(widths.begin(), widths.end());
        if (widths.isEmpty()) {
            return;
        }
        const int now = filterWidth();
        if (direction > 0) {
            const auto it = std::upper_bound(widths.cbegin(), widths.cend(), now);
            setFilterWidth(it != widths.cend() ? *it : widths.last());
        } else {
            const auto it = std::lower_bound(widths.cbegin(), widths.cend(), now);
            setFilterWidth(it != widths.cbegin() ? *(it - 1) : widths.first());
        }
    };
    reg("global.filterWiden", tr("Filter wider"), bandMode, P::Trigger, 0, 1, [filterStep](float) { filterStep(1); });
    reg("global.filterNarrow", tr("Filter narrower"), bandMode, P::Trigger, 0, 1,
        [filterStep](float) { filterStep(-1); });

    // ---- Receive ----
    reg("rx.afGain", tr("Slice volume"), receive, P::Slider, 0, 100,
        [this](float v) { setSliceAudio(activeSliceId(), QStringLiteral("gain"), v); });
    // Roadmap 434 (Juan Carlos EA5WA's Hercules DJControl Starlight map: a
    // volume, a filter knob and RIT on the tempo fader for each deck's slice):
    // per slice by its letter, and the filter and RIT knobs for the active one.
    const auto sliceOf = [this](const QString& letter) -> SliceModel* {
        if (letter.isEmpty()) {
            return m_slice;
        }
        for (SliceModel* s : m_session.radioModel().slices()) {
            if (s->letter() == letter) {
                return s;
            }
        }
        return nullptr;
    };
    // A knob across the mode's filter ladder: the narrowest at 0, the widest at 127.
    const auto filterKnob = [this](SliceModel* s, float v) {
        if (!s) {
            return;
        }
        QVector<int> widths = ModeFilters::widthsForMode(s->mode());
        if (widths.isEmpty()) {
            return;
        }
        std::sort(widths.begin(), widths.end());
        const int idx = std::clamp(static_cast<int>(std::lround(v / 127.0f * (widths.size() - 1))), 0,
                                   static_cast<int>(widths.size()) - 1);
        if (ModeFilters::widthForEdges(s->mode(), s->filterLow(), s->filterHigh()) == widths[idx]) {
            return;
        }
        if (s == m_slice) {
            setFilterWidth(widths[idx]);
            return;
        }
        ModeFilters::SliceContext ctx;
        ctx.diguOffset = s->diguOffset();
        ctx.diglOffset = s->diglOffset();
        ctx.rttyShift = s->rttyShift();
        const ModeFilters::Edges e = ModeFilters::edgesForWidth(s->mode(), widths[idx], ctx);
        s->setFilterWidth(e.lo, e.hi);
    };
    // RIT on a centred fader or knob: 64 is off, 20 Hz a step (about ±1.26 kHz).
    const auto ritKnob = [](SliceModel* s, float v) {
        if (!s) {
            return;
        }
        const int hz = (static_cast<int>(std::lround(v)) - 64) * 20;
        if (s->ritFreq() == hz && s->ritOn() == (hz != 0)) {
            return;
        }
        s->setRit(hz != 0, hz);
    };
    reg("rx.filterWidth", tr("Filter width (knob)"), receive, P::Slider, 0, 127,
        [sliceOf, filterKnob](float v) { filterKnob(sliceOf(QString()), v); });
    reg("rx.rit", tr("RIT (knob, centre off)"), receive, P::Slider, 0, 127,
        [sliceOf, ritKnob](float v) { ritKnob(sliceOf(QString()), v); });
    for (const char* letter : {"A", "B", "C", "D"}) {
        const QString l = QString::fromLatin1(letter);
        reg(QByteArray("rx.afGainSlice").append(letter).constData(), tr("Slice %1 volume").arg(l), receive, P::Slider, 0,
            100, [this, sliceOf, l](float v) {
                if (SliceModel* s = sliceOf(l)) {
                    setSliceOwnGain(s, v);
                }
            });
        reg(QByteArray("rx.filterWidthSlice").append(letter).constData(), tr("Filter width, slice %1").arg(l), receive,
            P::Slider, 0, 127, [sliceOf, filterKnob, l](float v) { filterKnob(sliceOf(l), v); });
        reg(QByteArray("rx.ritSlice").append(letter).constData(), tr("RIT, slice %1").arg(l), receive, P::Slider, 0, 127,
            [sliceOf, ritKnob, l](float v) { ritKnob(sliceOf(l), v); });
        // Roadmap 443 (Juan Carlos EA5WA, GitHub #28: "use the headphones
        // buttons to select the VFO"): that slice active, as a tap on its chip.
        reg(QByteArray("rx.selectSlice").append(letter).constData(), tr("Select slice %1").arg(l), receive, P::Trigger, 0,
            1, [this, sliceOf, l](float) {
                if (SliceModel* s = sliceOf(l)) {
                    chooseSlice(s->sliceId());
                }
            });
    }
    // Roadmap 446 (Juan Carlos EA5WA, GitHub #28: "is it possible to use the
    // crossfader to select the audio"): left slice A, right slice B, both in
    // the middle.
    reg("rx.crossfadeAB", tr("Crossfader A \u2194 B"), receive, P::Slider, 0, 100,
        [this](float v) { setCrossfade(v / 100.0); });
    reg("rx.mute", tr("Slice mute"), receive, P::Toggle, 0, 1, [this](float) {
        if (m_slice) {
            setSliceAudio(activeSliceId(), QStringLiteral("mute"), m_slice->audioMute() ? 0.0 : 1.0);
        }
    });
    // SmartSDR's main mute (a CTR2 map's "mainmute"): this app's mute is the
    // slice's, as the speaker icon's.
    reg("global.masterMute", tr("Mute"), receive, P::Toggle, 0, 1, [this](float) { setMuted(!muted()); });
    reg("rx.agcThreshold", tr("AGC-T"), receive, P::Slider, 0, 100, [this](float v) { setAgcThreshold(qRound(v)); });
    reg("rx.nbEnable", tr("NB"), receive, P::Toggle, 0, 1, [this](float) { setNb(!nb()); });
    reg("rx.nrEnable", tr("NR"), receive, P::Toggle, 0, 1, [this](float) { setNr(!nr()); });
    reg("rx.anfEnable", tr("ANF"), receive, P::Toggle, 0, 1, [this](float) { setAnf(!anf()); });
    // Roadmap 358 (Peter W2JV, CTR2-MIDI on an iPad): the DSP chooser's
    // other kinds on a button too, the radio's noise reductions (NRL, NRS,
    // RNN, NRF), its notches and peaking filter, the panadapter's WNB and
    // this app's beat cancel. NR2, DFNR and NNR, which he asked for, are the
    // desktop AetherSDR's own computer-side ones, not in this app. A kind
    // this radio or mode does not offer (dspKeys, as the chooser) is left
    // alone and logged.
    const auto dspToggle = [this](const QString& key) {
        if (!dspKeys().contains(key)) {
            qCInfo(lcMobile) << "MIDI:" << key << "is not offered on this radio or mode";
            return;
        }
        // BC idles while a slice that is heard is in CW or data, and the
        // chooser dims it then: left alone too (its on state reads off there,
        // so a toggle would only ever turn the setting on).
        if (key == QLatin1String("BC") && !beatCancelMode()) {
            qCInfo(lcMobile) << "MIDI: BC idles in CW and data modes";
            return;
        }
        setDsp(key, !dspOn(key));
    };
    reg("rx.nrlEnable", tr("NRL"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NRL")); });
    reg("rx.nrsEnable", tr("NRS"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NRS")); });
    reg("rx.rnnEnable", tr("RNN"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("RNN")); });
    reg("rx.nrfEnable", tr("NRF"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NRF")); });
    reg("rx.anflEnable", tr("ANFL"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("ANFL")); });
    reg("rx.anftEnable", tr("ANFT"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("ANFT")); });
    reg("rx.apfEnable", tr("APF"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("APF")); });
    reg("rx.wnbEnable", tr("WNB"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("WNB")); });
    reg("rx.bcEnable", tr("BC"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("BC")); });
    // This device's own noise reduction (381), one at a time.
    reg("rx.nr2Enable", tr("NR2"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NR2")); });
    reg("rx.nr4Enable", tr("NR4"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NR4")); });
    reg("rx.rn2Enable", tr("RN2"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("RN2")); });
    reg("rx.nnrEnable", tr("NNR"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("NNR")); });
#ifdef HAVE_DFNR
    reg("rx.dfnrEnable", tr("DFNR"), receive, P::Toggle, 0, 1, [dspToggle](float) { dspToggle(QStringLiteral("DFNR")); });
#endif
    // The View tab's Slice centred (359), under the desktop's id.
    reg("rx.centerLock", tr("Slice centred"), receive, P::Toggle, 0, 1, [this](float) { setCentreLock(!centreLock()); });

    // ---- Transmit ----
    // A setting, not a transmission: allowed with transmitting from MIDI off.
    reg("tx.rfPower", tr("RF power"), transmit, P::Slider, 0, 100, [this](float v) { setRfPower(qRound(v)); });
    // Roadmap 434: the speech processor and the monitor (settings, not transmitting).
    reg("tx.procEnable", tr("PROC on / off"), transmit, P::Toggle, 0, 1, [this](float) { setProcEnabled(!procEnabled()); });
    reg("tx.procLevel", tr("PROC level, next"), transmit, P::Trigger, 0, 1,
        [this](float) { setProcLevel(procLevel() >= procLevelMax() ? 0 : procLevel() + 1); });
    reg("tx.monitor", tr("MON on / off"), transmit, P::Toggle, 0, 1, [this](float) { setMonitor(!monitor()); });
    reg("cw.speed", tr("CW speed"), transmit, P::Slider, 5, 60, [this](float v) { setCwSpeed(qRound(v)); });
    reg("tx.mox", tr("MOX"), transmit, P::Toggle, 0, 1, [this](float) {
        if (!midiTransmitRefused()) {
            m_midiKeyed = true;
            toggleMox();
        }
    }, true);
    reg("tx.tune", tr("TUNE"), transmit, P::Toggle, 0, 1, [this](float) {
        if (!midiTransmitRefused()) {
            m_midiKeyed = true;
            toggleTune();
        }
    }, true);
    reg("tx.atuStart", tr("ATU"), transmit, P::Trigger, 0, 1, [this](float) {
        if (!midiTransmitRefused()) {
            atuPressed();
        }
    }, true);
    // The Tuner Genius XL's own Tune, as the Amp tab's Tune without its
    // question (the button is the operator's choice): the tuner keys the
    // radio itself and ends the cycle; a press while it tunes stops it
    // (Hanno Vogels DK3HV, build 182: MIDI TUNE was the radio's carrier).
    reg("tx.tgxlTune", tr("Tuner Genius XL Tune"), transmit, P::Trigger, 0, 1, [this](float) {
        if (!midiTransmitRefused()) {
            qCInfo(lcMobile) << "MIDI: Tuner Genius XL Tune";
            tgxlTune();
        }
    }, true);
    // Held: down while the button is held, as the PTT button.
    reg("cw.ptt", tr("PTT (hold)"), transmit, P::Gate, 0, 1, [this](float v) {
        if (v > 0.5f) {
            if (!midiTransmitRefused()) {
                m_midiKeyed = true;
                setPtt(true, QStringLiteral("MIDI"));
            }
        } else {
            setPtt(false, QStringLiteral("MIDI released"));
        }
    }, true);
    // The CW paddles into the app's keyer, as the on-screen paddles.
    const auto paddles = [this](bool dit, bool dah) {
        if ((dit || dah) && midiTransmitRefused()) {
            return;
        }
        m_midiDit = dit;
        m_midiDah = dah;
        m_midiKeyed = m_midiKeyed || dit || dah;
        setCwPaddleState(dit, dah);
    };
    reg("cwdit", tr("CW paddle dit"), transmit, P::Gate, 0, 1,
        [this, paddles](float v) { paddles(v > 0.5f, m_midiDah); }, true);
    reg("cwdah", tr("CW paddle dah"), transmit, P::Gate, 0, 1,
        [this, paddles](float v) { paddles(m_midiDit, v > 0.5f); }, true);
    reg("cwkey", tr("CW straight key"), transmit, P::Gate, 0, 1, [this](float v) {
        if (v > 0.5f) {
            if (!midiTransmitRefused()) {
                m_midiKeyed = true;
                setCwKey(true, QStringLiteral("MIDI"));
            }
        } else {
            setCwKey(false, QStringLiteral("MIDI released"));
        }
    }, true);

    // ---- Macros (roadmap 68, Christoph Steinert DM5HF) ----
    // F1-F12 as the keyboard's F-keys (OperateKeys.qml): the voice keyer's
    // file in a voice mode (a press while it plays stops it), the CW memory
    // in CW, the Digi tab's macro (F1-F8) in RTTY and PSK. Neither the
    // desktop nor a SmartSDR map names these, so the ids are the app's own.
    const QString macros = tr("Macros");
    const auto macro = [this](int index) {
        if (midiTransmitRefused()) {
            return;
        }
        // Any key ends a repeating macro, as on the keyboard.
        cancelMacroRepeat(QStringLiteral("a MIDI button"));
        m_midiKeyed = true;
        if (cwMode()) {
            qCInfo(lcMobile).noquote() << "MIDI: F" + QString::number(index + 1) << "sends CW memory" << index + 1;
            sendCwMemory(index);
        } else if (textModeActive()) {
            if (index < 8) {
                qCInfo(lcMobile).noquote() << "MIDI: F" + QString::number(index + 1) << "sends the Digi macro";
                sendTextMacro(index);
            }
        } else {
            qCInfo(lcMobile).noquote() << "MIDI: F" + QString::number(index + 1) << "plays the voice keyer";
            dvkPlay(index + 1);
        }
    };
    for (int i = 0; i < 12; ++i) {
        reg(QByteArray("macro.f").append(QByteArray::number(i + 1)).constData(), tr("F%1").arg(i + 1), macros,
            P::Trigger, 0, 1, [macro, i](float) { macro(i); }, true);
    }
    // Esc: stops, never keys.
    reg("macro.stop", tr("Stop (Esc)"), macros, P::Trigger, 0, 1, [this](float) {
        stopCwx();
        dvkStop();
        stopTextTx();
    });
}

void MobileEngine::midiAction(const QString& paramId, float value)
{
    // With two radios (413 a): what transmits goes to the radio with TX, all
    // else to the one in view.
    MobileEngine* const target = m_midiTxFunctions.contains(paramId) ? (!m_first && m_peer && !m_txHere ? m_peer.data() : this)
                                                                     : radioInView();
    if (target != this) {
        const QScopedValueRollback<bool> ownKey(target->m_keyActionRunning, m_keyActionRunning);
        target->midiAction(paramId, value);
        // What the controller keyed ends here when it goes (midiEndTransmit).
        m_midiKeyed = std::exchange(target->m_midiKeyed, false) || m_midiKeyed;
        return;
    }
    const auto it = m_midiActions.constFind(paramId);
    if (it != m_midiActions.cend() && *it) {
        (*it)(value);
    }
}

void MobileEngine::midiTune(int steps)
{
    if (MobileEngine* shown = radioInView(); shown != this) {
        shown->midiTune(steps);
        return;
    }
    if (!m_slice || steps == 0) {
        return;
    }
    const int step = stepHz();
    if (step <= 0) {
        return;
    }
    // From the knob's own target while it turns: the radio's echo of the
    // last command would pull the next step back (the desktop's way).
    if (m_midiTuneTargetMhz < 0.0
        || (!m_midiTuneIdle.isActive() && std::abs(m_midiTuneTargetMhz - m_slice->frequency()) > 0.001)) {
        const qint64 hz = std::llround(m_slice->frequency() * 1e6);
        m_midiTuneTargetMhz = static_cast<double>(((hz + step / 2) / step) * step) / 1e6;
    }
    m_midiTuneTargetMhz += steps * step / 1e6;
    m_midiTuneIdle.start();
    tuneTo(m_midiTuneTargetMhz);
}

void MobileEngine::midiTuneSlice(const QString& letter, int steps)
{
    if (MobileEngine* shown = radioInView(); shown != this) {
        shown->midiTuneSlice(letter, steps);
        return;
    }
    if (steps == 0) {
        return;
    }
    SliceModel* target = nullptr;
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s->letter() == letter) {
            target = s;
            break;
        }
    }
    if (!target) {
        return;
    }
    // The active slice as its own knob does (the view follows it).
    if (target == m_slice) {
        midiTune(steps);
        return;
    }
    const int step = stepHz();
    if (step <= 0) {
        return;
    }
    // From the knob's own target while it turns (the radio's echo of the
    // last command would pull the next step back), as midiTune.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    auto it = m_midiSliceTargets.find(letter);
    double mhz = 0.0;
    if (it != m_midiSliceTargets.end() && now - it->second < 400 && std::abs(it->first - target->frequency()) < 0.01) {
        mhz = it->first;
    } else {
        const qint64 hz = std::llround(target->frequency() * 1e6);
        mhz = static_cast<double>(((hz + step / 2) / step) * step) / 1e6;
    }
    mhz += steps * step / 1e6;
    m_midiSliceTargets.insert(letter, {mhz, now});
    target->setFrequency(mhz);
    // Roadmap 445 (Juan Carlos EA5WA, GitHub #28: "the waterfall doesnt
    // follow the jog and you loose the slice pointer"): its own view follows
    // it near an edge, as the active slice's does.
    keepSliceInView(target, mhz);
}

void MobileEngine::midiWatch()
{
    // ALSA's "Midi Through" (Linux) is a loopback, never a controller.
    QStringList ports = m_midi->availablePorts();
    ports.erase(std::remove_if(ports.begin(), ports.end(),
                               [](const QString& p) { return p.startsWith(QLatin1String("Midi Through")); }),
                ports.end());
    if (ports != m_midiPorts) {
        qCInfo(lcMobile).noquote() << "MIDI ports:" << (ports.isEmpty() ? QStringLiteral("none") : ports.join(QStringLiteral(", ")));
        m_midiPorts = ports;
        emit midiChanged();
    }
    // A Bluetooth controller switched off leaves its port open but gone from
    // the list: closed, so what it keyed ends.
    if (m_midi->isOpen() && !ports.contains(m_midi->currentPortName())) {
        qCInfo(lcMobile).noquote() << "MIDI:" << m_midi->currentPortName() << "gone";
        m_midi->closePort();
    }
    const QString last = MidiSettings::instance().lastDevice();
    if (!m_midi->isOpen() && MidiSettings::instance().autoConnect() && !last.isEmpty()
        && std::any_of(ports.cbegin(), ports.cend(), [&last](const QString& p) { return p == last; })) {
        m_midi->openPortByName(last);
    }
}

void MobileEngine::midiRefresh()
{
    midiWatch();
}

void MobileEngine::midiSaveBindings()
{
    MidiSettings::instance().saveBindings(m_midi->bindings());
    // Learned, cleared or imported again: the VFO knob is watched afresh.
    m_midiVfoPrev = -1;
    m_midiVfoRun = 0;
    m_midiVfoSame = 0;
    m_midiVfoPosition = false;
}

// Roadmap 60's second part: a knob learned for the VFO that sends where it
// is (0-127) rather than which way it turned. A CTR2-MIDI's knob modes 1-3
// do (its manual: Map 1 makes only the Home mode's CC 100 a WheelA, the rest
// SliderA); learned for the VFO, a position below the middle decodes as
// "down" both ways. Seen from runs of one-count steps; cleared by two equal
// values in a row (a wheel's repeated detent; a slider never repeats one,
// except held at its 0 or 127).
void MobileEngine::midiVfoWatchPosition(int number, int value)
{
    if (m_midiVfoPrev >= 0) {
        const int d = value - m_midiVfoPrev;
        if (d == 1 || d == -1) {
            m_midiVfoRun = d == m_midiVfoRunSign ? m_midiVfoRun + 1 : 1;
            m_midiVfoRunSign = d;
        } else {
            m_midiVfoRun = 0;
        }
        m_midiVfoSame = d == 0 && value != 0 && value != 127 ? m_midiVfoSame + 1 : 0;
    }
    m_midiVfoPrev = value;
    if (!m_midiVfoPosition && m_midiVfoRun >= kMidiVfoPositionRun) {
        m_midiVfoPosition = true;
        m_midiVfoPositionCc = number;
        qCInfo(lcMobile).noquote() << "MIDI: the VFO knob sends a position, not turns: CC" << number
                                   << "in one-count steps, now" << value
                                   << "- not tuned with it (a CTR2: its knob's Home mode sends CC 100)";
        setLastError(tr("The MIDI controller's VFO knob sends a position, not turns: see Radio Setup › MIDI/Keys."));
        emit midiChanged();
    } else if (m_midiVfoPosition && m_midiVfoSame >= 2) {
        m_midiVfoPosition = false;
        qCInfo(lcMobile) << "MIDI: the VFO knob sends turns again";
        emit midiChanged();
    }
}

bool MobileEngine::midiTransmitRefused()
{
    // An own key (roadmap 210) is learned on purpose, as the PTT key.
    if (m_keyActionRunning) {
        return false;
    }
    if (AppSettings::instance().value(kMidiTransmitKey, false).toBool()) {
        return false;
    }
    setLastError(tr("Transmitting from the controller (MIDI or the Ulanzi Dial) is off: turn it on in Radio Setup › MIDI/Keys."));
    return true;
}

void MobileEngine::midiEndTransmit(const QString& why)
{
    m_midiDit = false;
    m_midiDah = false;
    if (!m_midiKeyed) {
        return;
    }
    m_midiKeyed = false;
    setCwPaddleState(false, false);
    setCwKey(false, why);
    if (transmitting() || (m_peer && m_peer->transmitting())) {
        stopTransmit(why);
    }
}

QVariantMap MobileEngine::midi() const
{
    QVariantMap m{{QStringLiteral("supported"), m_midi != nullptr}};
    if (!m_midi) {
        return m;
    }
    QVariantList functions;
    for (const MidiParam& p : m_midi->params()) {
        QString source;
        for (const MidiBinding& b : m_midi->bindings()) {
            if (b.paramId == p.id) {
                source = b.sourceDisplayName();
            }
        }
        // A Ulanzi Dial control learned for it too (MobileEngineUlanzi.cpp).
        const QString dial = ulanziSource(p.id);
        if (!dial.isEmpty()) {
            source = source.isEmpty() ? dial : source + QStringLiteral(" · ") + dial;
        }
        // And a FlexControl control (roadmap 519, MobileEngineFlexControl.cpp).
        const QString fc = flexControlSource(p.id);
        if (!fc.isEmpty()) {
            source = source.isEmpty() ? fc : source + QStringLiteral(" · ") + fc;
        }
        // Something × can clear: a MIDI control, the dial's, a learned key.
        bool bound = !source.isEmpty() || std::any_of(m_keyMap.cbegin(), m_keyMap.cend(),
                                                       [&p](const QString& id) { return id == p.id; });
        // And its own key, learned or the app's default (roadmap 210).
        const QString key = keyMapSource(p.id);
        if (!key.isEmpty()) {
            source = source.isEmpty() ? key : source + QStringLiteral(" · ") + key;
        }
        functions << QVariantMap{{QStringLiteral("id"), p.id},
                                 {QStringLiteral("name"), p.displayName},
                                 {QStringLiteral("category"), p.category},
                                 {QStringLiteral("source"), source},
                                 {QStringLiteral("tx"), m_midiTxFunctions.contains(p.id)},
                                 {QStringLiteral("keyable"), p.type != MidiParamType::Slider},
                                 {QStringLiteral("bound"), bound}};
    }
    m.insert(QStringLiteral("ports"), m_midiPorts);
    m.insert(QStringLiteral("port"), m_midi->isOpen() ? m_midi->currentPortName() : QString());
    m.insert(QStringLiteral("lastDevice"), MidiSettings::instance().lastDevice());
    m.insert(QStringLiteral("autoConnect"), MidiSettings::instance().autoConnect());
    m.insert(QStringLiteral("transmit"), AppSettings::instance().value(kMidiTransmitKey, false).toBool());
    m.insert(QStringLiteral("learning"), m_midi->isLearning() ? m_midi->learningParamId() : m_keyLearnId);
    m.insert(QStringLiteral("conflict"), m_midiConflictParam);
    m.insert(QStringLiteral("conflictText"), m_midiConflictText);
    m.insert(QStringLiteral("pairing"), bluetoothMidiPairingAvailable());
    m.insert(QStringLiteral("searching"), bluetoothMidiSearching());
    m.insert(QStringLiteral("onMac"), runningOnMac());
    m.insert(QStringLiteral("functions"), functions);
    m.insert(QStringLiteral("bound"), static_cast<int>(m_midi->bindings().size()));
    m.insert(QStringLiteral("import"), m_midiImport);
    m.insert(QStringLiteral("readyMap"), midiReadyMapFor(m_midi->isOpen() ? m_midi->currentPortName()
                                                                          : MidiSettings::instance().lastDevice()));
    m.insert(QStringLiteral("alias"), m_midiAlias);
    m.insert(QStringLiteral("vfoPosition"), m_midiVfoPosition);
    m.insert(QStringLiteral("vfoPositionCc"), m_midiVfoPositionCc);
    ulanziStatus(m);
    flexControlStatus(m);
    return m;
}

void MobileEngine::midiOpen(const QString& port)
{
    if (m_midi->openPortByName(port)) {
        MidiSettings::instance().setAutoConnect(true);
        saveMidiPreferences(m_midi);
    }
    emit midiChanged();
}

void MobileEngine::midiClose()
{
    // Not opened again by itself until chosen again.
    MidiSettings::instance().setAutoConnect(false);
    saveMidiPreferences(m_midi);
    m_midi->closePort();
    qCInfo(lcMobile) << "MIDI: closed by the operator";
    emit midiChanged();
}

void MobileEngine::midiLearn(const QString& paramId)
{
    if (!m_midi->findParam(paramId)) {
        return;
    }
    m_midiConflictParam.clear();
    m_midiConflictIsKey = false;
    m_midiBeforeLearn = std::make_shared<QVector<MidiBinding>>(m_midi->bindings());
    m_midi->startLearn(paramId);
    // A key or a combination too (roadmap 210), except for a knob's or a
    // slider's function: a key has no value to give.
    m_keyLearnId = m_midi->findParam(paramId)->type != MidiParamType::Slider ? paramId : QString();
    qCInfo(lcMobile).noquote() << "MIDI: learn" << m_midi->findParam(paramId)->displayName;
    emit midiChanged();
}

void MobileEngine::midiCancelLearn()
{
    m_midi->cancelLearn();
    m_keyLearnId.clear();
    m_midiConflictIsKey = false;
    m_ulanziNote.clear();
    m_midiConflictParam.clear();
    emit midiChanged();
}

// The learned control takes over: the other function loses it.
void MobileEngine::midiConflictReplace()
{
    // A key another function had (roadmap 210): it is this one's now, and
    // a key that was the app's own does the new function instead.
    if (m_midiConflictIsKey && !m_midiConflictParam.isEmpty()) {
        const QString id = m_midiConflictParam;
        for (auto it = m_keyMap.begin(); it != m_keyMap.end();) {
            it = it.value() == id || it.key() == m_keyConflictSig ? m_keyMap.erase(it) : std::next(it);
        }
        m_keyMap.insert(m_keyConflictSig, id);
        keyMapSave();
        const MidiParam* p = m_midi->findParam(id);
        qCInfo(lcMobile).noquote() << QStringLiteral("keys: learned %1 for %2, taken over").arg(m_keyConflictSig, p ? p->displayName : id);
        m_midiConflictIsKey = false;
        m_midiConflictParam.clear();
        emit midiChanged();
        return;
    }
    if (m_midiConflictParam.isEmpty() || !m_midiConflictBinding) {
        return;
    }
    for (const QString& id : std::as_const(m_midiConflictIds)) {
        m_midi->removeBinding(id);
    }
    m_midi->addBinding(*m_midiConflictBinding);
    const MidiParam* p = m_midi->findParam(m_midiConflictParam);
    QStringList from;
    for (const QString& id : std::as_const(m_midiConflictIds)) {
        const MidiParam* o = m_midi->findParam(id);
        from << (o ? o->displayName : id);
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("MIDI: learned %1 for %2, taken from %3")
                                      .arg(m_midiConflictBinding->sourceDisplayName(), p ? p->displayName : m_midiConflictParam,
                                           from.join(QStringLiteral(", ")));
    m_midiConflictParam.clear();
    midiSaveBindings();
    emit midiChanged();
}

// The other function keeps its control: the learn waits for another one.
void MobileEngine::midiConflictLearnAgain()
{
    if (m_midiConflictParam.isEmpty()) {
        return;
    }
    const QString paramId = m_midiConflictParam;
    m_midiConflictParam.clear();
    m_midiConflictIsKey = false;
    m_midi->startLearn(paramId);
    m_keyLearnId = m_midi->findParam(paramId)->type != MidiParamType::Slider ? paramId : QString();
    qCInfo(lcMobile).noquote() << "MIDI: learn" << m_midi->findParam(paramId)->displayName << "again";
    emit midiChanged();
}

void MobileEngine::midiUnbind(const QString& paramId)
{
    m_midi->removeBinding(paramId);
    // And its own key (roadmap 210).
    for (auto it = m_keyMap.begin(); it != m_keyMap.end();) {
        it = it.value() == paramId ? m_keyMap.erase(it) : std::next(it);
    }
    keyMapSave();
    // And the dial's control for it.
    for (auto it = m_ulanziMap.begin(); it != m_ulanziMap.end();) {
        it = it.value() == paramId ? m_ulanziMap.erase(it) : std::next(it);
    }
    ulanziSave();
    flexControlUnbind(paramId);
    midiSaveBindings();
    qCInfo(lcMobile).noquote() << "MIDI: unbound" << paramId;
    emit midiChanged();
}

void MobileEngine::midiClearAll()
{
    m_midi->clearBindings();
    midiSetAlias(QString());
    m_keyMap.clear();
    keyMapSave();
    m_ulanziMap.clear();
    m_ulanziNote.clear();
    ulanziSave();
    flexControlClearAll();
    midiSaveBindings();
    qCInfo(lcMobile) << "MIDI: every binding cleared";
    emit midiChanged();
}

void MobileEngine::midiImport(const QUrl& url)
{
    midiImportPath(url.isLocalFile() ? url.toLocalFile() : url.toString(), QString());
}

// Roadmap 433: a map the app carries for a controller it knows by name.
QString MobileEngine::midiReadyMapFor(const QString& port) const
{
    const QString test = qEnvironmentVariable("OKSASDR_MIDI_READY_AS");
    if (!test.isEmpty() && !port.isEmpty()) {
        return test;
    }
    return port.contains(QLatin1String("DJControl Starlight"), Qt::CaseInsensitive) ? QStringLiteral("starlight")
                                                                                   : QString();
}

void MobileEngine::midiUseReadyMap(const QString& name)
{
    if (name == QLatin1String("starlight")) {
        midiImportPath(kStarlightMap, name);
    }
}

void MobileEngine::midiSetAlias(const QString& name)
{
    m_midiAlias = name == QLatin1String("starlight") ? name : QString();
    m_midi->setMessageAlias(m_midiAlias.isEmpty() ? MidiControlManager::MessageAlias{} : starlightAlias);
    if (AppSettings::instance().value(kMidiAliasKey, QString()).toString() != m_midiAlias) {
        AppSettings::instance().setValue(kMidiAliasKey, m_midiAlias);
        AppSettings::instance().save();
    }
    if (!m_midiAlias.isEmpty()) {
        qCInfo(lcMobile).noquote() << "MIDI: the Starlight's SHIFT layer folded onto its normal controls";
    }
}

void MobileEngine::midiImportPath(const QString& path, const QString& alias)
{
    const MidiImportResult r = MidiSettings::instance().importProfile(
        path, [this](const QString& id) { return m_midi->findParam(id) != nullptr; });
    if (!r.ok()) {
        m_midiImport = {{QStringLiteral("error"), r.errors.join(QStringLiteral(" "))}};
        qCWarning(lcMobile).noquote() << "MIDI import failed:" << r.errors.join(QStringLiteral(" "));
        emit midiChanged();
        return;
    }
    m_midi->clearBindings();
    for (const MidiBinding& b : MidiSettings::instance().loadProfile(r.profileName)) {
        if (m_midi->findParam(b.paramId)) {
            m_midi->addBinding(b);
        }
    }
    midiSaveBindings();
    midiSetAlias(alias);
    QStringList skipped = r.skippedUnknownParam;
    skipped << r.skippedBadType;
    m_midiImport = {{QStringLiteral("name"), r.profileName},
                    {QStringLiteral("imported"), r.importedCount},
                    {QStringLiteral("skipped"), skipped},
                    {QStringLiteral("duplicates"), r.duplicates},
                    {QStringLiteral("alias"), !alias.isEmpty()}};
    qCInfo(lcMobile).noquote() << "MIDI import" << r.profileName << ":" << r.importedCount << "bindings, skipped"
                               << (skipped.isEmpty() ? QStringLiteral("none") : skipped.join(QStringLiteral("; ")));
    emit midiChanged();
}

void MobileEngine::midiPair()
{
    if (!showBluetoothMidiPairing()) {
        const QString why = bluetoothMidiPairingProblem();
        setLastError(!why.isEmpty() ? why
                     : runningOnMac() ? tr("On a Mac, pair the Bluetooth MIDI controller in Audio MIDI Setup.")
                                      : tr("Bluetooth MIDI pairing is not available here."));
    }
    emit midiChanged();
}

void MobileEngine::setMidiAutoConnect(bool on)
{
    MidiSettings::instance().setAutoConnect(on);
    saveMidiPreferences(m_midi);
    emit midiChanged();
    if (on) {
        midiWatch();
    }
}

void MobileEngine::setMidiTransmit(bool on)
{
    AppSettings::instance().setValue(kMidiTransmitKey, on);
    AppSettings::instance().save();
    qCInfo(lcMobile) << "MIDI: transmitting from the controller" << (on ? "allowed" : "off");
    if (!on) {
        midiEndTransmit(QStringLiteral("MIDI transmit turned off"));
    }
    emit midiChanged();
}

#else

// Builds without MIDI.
void MobileEngine::setupMidi() {}
void MobileEngine::registerMidiFunctions() {}
void MobileEngine::midiAction(const QString&, float) {}
void MobileEngine::midiTune(int) {}
void MobileEngine::midiTuneSlice(const QString&, int) {}
void MobileEngine::midiWatch() {}
void MobileEngine::midiRefresh() {}
void MobileEngine::midiSaveBindings() {}
bool MobileEngine::midiTransmitRefused() { return true; }
void MobileEngine::midiEndTransmit(const QString&) {}
QVariantMap MobileEngine::midi() const { return {{QStringLiteral("supported"), false}}; }
void MobileEngine::midiOpen(const QString&) {}
void MobileEngine::midiClose() {}
void MobileEngine::midiLearn(const QString&) {}
void MobileEngine::midiCancelLearn() {}
void MobileEngine::midiConflictReplace() {}
void MobileEngine::midiConflictLearnAgain() {}
void MobileEngine::midiUnbind(const QString&) {}
void MobileEngine::midiClearAll() {}
void MobileEngine::midiImport(const QUrl&) {}
void MobileEngine::midiUseReadyMap(const QString&) {}
void MobileEngine::midiPair() {}
void MobileEngine::setMidiAutoConnect(bool) {}
void MobileEngine::setMidiTransmit(bool) {}

#endif

// Roadmap 446: the crossfader between slices A and B. Within this much of
// the middle both play at their own volume (the user, 2026-12-19: a smooth
// fade, both full in the middle, the recommended +/- 10 %).
namespace {
constexpr double kCrossfadeMiddle = 0.1;
}

double MobileEngine::crossfadeFactor(const QString& letter) const
{
    const double x = m_crossfade;
    const double ramp = 0.5 - kCrossfadeMiddle;
    double f = 1.0;
    if (letter == QLatin1String("A")) {
        f = x <= 0.5 + kCrossfadeMiddle ? 1.0 : (1.0 - x) / ramp;
    } else if (letter == QLatin1String("B")) {
        f = x >= 0.5 - kCrossfadeMiddle ? 1.0 : x / ramp;
    }
    f = std::clamp(f, 0.0, 1.0);
    // The fader's last count at its end is silence.
    return f < 0.02 ? 0.0 : f;
}

void MobileEngine::setCrossfade(double position)
{
    position = std::clamp(position, 0.0, 1.0);
    if (std::abs(position - m_crossfade) < 1e-6) {
        return;
    }
    m_crossfade = position;
    // Roadmap 458 (Juan Carlos EA5WA's log, a Galaxy Tab and the Starlight):
    // a crossfader sweep sent a volume command for every step, some 50 a
    // second, and the tablet's screen stood still for a second at a time.
    // The volumes now go at most every kCrossfadeStepMs, the newest
    // position each time; an end (a slice muted) and the middle (both at
    // their own volume) go at once, so the fader never lags where it acts.
    const bool atOnce = position <= 0.0 || position >= 1.0 || std::abs(position - 0.5) < 1e-6;
    if (atOnce || !m_crossfadeTimer.isActive()) {
        m_crossfadePending = false;
        applyCrossfade();
        m_crossfadeTimer.start(kCrossfadeStepMs);
    } else {
        m_crossfadePending = true;
    }
}

void MobileEngine::crossfadeTick()
{
    if (m_crossfadePending) {
        m_crossfadePending = false;
        applyCrossfade();
        m_crossfadeTimer.start(kCrossfadeStepMs);
    }
}

void MobileEngine::applyCrossfade()
{
    for (SliceModel* s : m_session.radioModel().slices()) {
        const QString l = s->letter();
        if (l != QLatin1String("A") && l != QLatin1String("B")) {
            continue;
        }
        const double f = crossfadeFactor(l);
        if (f >= 1.0) {
            // In the middle (or on its own side): its own volume again, and
            // the radio's level is its own from here on (a change made in
            // another program meanwhile is kept).
            if (m_crossfadeOwn.contains(l)) {
                const double own = m_crossfadeOwn.take(l);
                if (std::abs(s->audioGain() - own) >= 1.0) {
                    s->setAudioGain(static_cast<float>(own));
                }
                qCInfo(lcMobile).noquote() << "MIDI: crossfader: slice" << l << "at its own volume" << qRound(own);
            }
            if (m_crossfadeMuted.remove(l) && s->audioMute()) {
                s->setAudioMute(false);
            }
            continue;
        }
        if (!m_crossfadeOwn.contains(l)) {
            m_crossfadeOwn.insert(l, s->audioGain());
        }
        const double own = m_crossfadeOwn.value(l);
        if (f <= 0.0) {
            if (!s->audioMute()) {
                s->setAudioMute(true);
                m_crossfadeMuted.insert(l);
                qCInfo(lcMobile).noquote() << "MIDI: crossfader: slice" << l << "muted at the end (own volume" << qRound(own) << "kept)";
            }
            if (std::abs(s->audioGain() - own) >= 1.0) {
                s->setAudioGain(static_cast<float>(own));
            }
            continue;
        }
        if (m_crossfadeMuted.remove(l) && s->audioMute()) {
            s->setAudioMute(false);
            qCInfo(lcMobile).noquote() << "MIDI: crossfader: slice" << l << "back from the end";
        }
        const double heard = std::round(own * f);
        if (std::abs(s->audioGain() - heard) >= 1.0) {
            s->setAudioGain(static_cast<float>(heard));
        }
    }
}

void MobileEngine::noteSliceGain(SliceModel* slice, double heard)
{
    if (!slice || !m_crossfadeOwn.contains(slice->letter())) {
        return;
    }
    const double f = crossfadeFactor(slice->letter());
    m_crossfadeOwn.insert(slice->letter(), f > 0.0 ? std::min(100.0, heard / f) : heard);
}

void MobileEngine::setSliceOwnGain(SliceModel* slice, double own)
{
    if (!slice) {
        return;
    }
    own = std::clamp(own, 0.0, 100.0);
    if (m_crossfadeOwn.contains(slice->letter())) {
        m_crossfadeOwn.insert(slice->letter(), own);
        applyCrossfade();
        return;
    }
    slice->setAudioGain(static_cast<float>(own));
}

} // namespace AetherSDR::mobile
