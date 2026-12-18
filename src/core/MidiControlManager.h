#pragma once

#ifdef HAVE_MIDI

#include <QObject>
#include <QTimer>
#include <QHash>
#include <QVector>
#include <QString>
#include <functional>
#include <memory>
#include <RtMidi.h>

#include "MidiRelativeCcDecoder.h"
#include "TxCoordinator.h"

namespace AetherSDR {

// ── Data types ──────────────────────────────────────────────────────────────

enum class MidiParamType {
    Slider,    // continuous 0.0–1.0 (CC value / 127, Pitch Bend / 16383)
    Toggle,    // on/off (CC > 63 = on, NoteOn velocity > 0 = toggle)
    Trigger,   // momentary (NoteOn = fire once)
    Gate,      // held on/off (NoteOn vel>0 = 1.0, NoteOff/vel=0 = 0.0) — for CW keying
};

struct MidiParam {
    QString        id;           // e.g., "rx.afGain"
    QString        displayName;  // e.g., "AF Gain"
    QString        category;     // e.g., "RX", "TX", "Phone/CW"
    MidiParamType  type;
    float          rangeMin{0};
    float          rangeMax{100};
    std::function<void(float)>  setter;   // called with scaled value (rangeMin..rangeMax)
    std::function<float()>      getter;   // returns current value (for UI sync)
};

struct MidiBinding {
    enum MsgType { CC = 0, NoteOn = 1, NoteOff = 2, PitchBend = 3 };

    int     channel{-1};     // 0-15, or -1 for "any channel"
    MsgType msgType{CC};
    int     number{0};       // CC# or note# (0-127), ignored for PitchBend
    QString paramId;         // target parameter ID
    bool    inverted{false}; // reverse the value range
    bool    relative{false}; // CC sends relative delta (1-63=CW, 65-127=CCW)

    // Unique key for hash lookup
    quint32 key() const {
        int ch = (channel < 0) ? 0xFF : channel;
        int num = (msgType == PitchBend) ? 0xFF : (number & 0x7F);
        return (ch << 16) | (msgType << 8) | num;
    }

    QString sourceDisplayName() const;
};

// ── Manager ─────────────────────────────────────────────────────────────────

class MidiControlManager;

// A platform's own MIDI input where RtMidi has none (Android's MidiManager:
// RtMidi's AMIDI backend needs API 29 and a Java class of its own): the
// platform lists the controllers by name, opens one for a manager and hands
// its messages to MidiControlManager::deliverPlatformMessage from its own
// thread, one whole message at a time. Set once, before ports are listed.
struct MidiPlatformPorts {
    std::function<QStringList()> list;
    std::function<bool(const QString& name, MidiControlManager* target)> open;
    std::function<void()> close;
    // Still delivering (a Bluetooth controller switched off is not).
    std::function<bool()> isOpen;
};

class MidiControlManager : public QObject {
    Q_OBJECT

public:
    explicit MidiControlManager(QObject* parent = nullptr);
    ~MidiControlManager() override;
    // Configure once before opening a port. The capture callback reads only
    // immutable/atomic producer state on RtMidi's callback thread.
    void setTxInputCallbacks(std::function<TxCoordinator::Request()> capture,
                             std::function<void()> discard)
    {
        m_captureTxInput = std::move(capture);
        m_discardTxInputs = std::move(discard);
    }

    // The platform's own ports in RtMidi's place (MidiPlatformPorts).
    static void setPlatformPorts(MidiPlatformPorts ports);
    // One MIDI message (status and data bytes) from the platform's port, on
    // its thread, as RtMidi's callback hands one.
    static void deliverPlatformMessage(MidiControlManager* target, const unsigned char* data, int size);

    // Device management
    QStringList availablePorts() const;
    bool openPort(int portIndex);
    bool openPortByName(const QString& portName);
    void closePort();
    bool isOpen() const;
    QString currentPortName() const { return m_portName; }

    // Parameter registry
    void registerParam(const MidiParam& param);
    const QVector<MidiParam>& params() const { return m_params; }
    const MidiParam* findParam(const QString& id) const;

    // The VFO tune knob gets special handling in two places that must agree:
    // Learn forces relative=true on its CC captures here, and the manual
    // entry form mirrors that default (MidiMappingDialog).  One definition
    // so the two can't drift.
    static bool isVfoTuneKnob(const QString& paramId);

    // Binding management
    void addBinding(const MidiBinding& binding);
    void removeBinding(const QString& paramId);
    void clearBindings();
    QVector<MidiBinding>& bindings() { return m_bindings; }
    const QVector<MidiBinding>& bindings() const { return m_bindings; }
    void rebuildIndex();

    // A controller's other layer folded onto its normal controls before Learn
    // and the dispatch see a message (roadmap 433: the Hercules DJControl
    // Starlight's SHIFT layer moves its decks to other channels and its pads
    // to other notes). Empty: messages as they come.
    using MessageAlias = std::function<void(int& channel, MidiBinding::MsgType& type, int& number)>;
    void setMessageAlias(MessageAlias alias) { m_messageAlias = std::move(alias); }

    // Automation-only injection point used by the agent bridge to exercise the
    // same learned VFO-relative decoder without requiring physical MIDI input.
    Q_INVOKABLE bool injectVfoCcForAutomation(int value);

    // MIDI Learn
    void startLearn(const QString& paramId);
    void cancelLearn();
    bool isLearning() const { return m_learning; }
    QString learningParamId() const { return m_learnParamId; }

signals:
    void portOpened(const QString& name);
    void portClosed();
    void portError(const QString& error);
    void midiActivity(int channel, int msgType, int number, int value);
    void paramValueChanged(const QString& paramId, float normalizedValue);
    // Emitted with the final scaled value plus trace metadata for
    // MainWindow to dispatch the setter on the main thread (#502) and
    // correlate the event for the CW/netCW diagnostic trail (#2336).
    void paramActionTrace(const QString& paramId, float scaledValue,
                          quint64 traceId, quint64 midiCallbackMs,
                          quint64 midiDispatchMs, const TxCoordinator::Request& input);
    // Emitted for relative knobs: accumulated steps with acceleration.
    // Positive = clockwise, negative = counter-clockwise.
    void relativeAction(const QString& paramId, int steps);
    void learnCompleted(const QString& paramId, const MidiBinding& binding);
    // Roadmap 432: messages of the learned knob's turn that waited in the queue
    // during the Learn's own work and were not tuned (reported once, when the
    // short watch after the Learn ends).
    void learnTurnDropped(const QString& paramId, int messages);
    void learnCancelled();

private:
    static void rtmidiCallback(double deltatime,
                               std::vector<unsigned char>* message,
                               void* userData);
    void onMidiMessage(int status, int data1, int data2,
                       quint64 traceId, quint64 midiCallbackMs,
                       double rtDeltaSeconds, const TxCoordinator::Request& input);
    std::function<TxCoordinator::Request()> m_captureTxInput;
    std::function<void()> m_discardTxInputs;

    std::unique_ptr<RtMidiIn> m_midiIn;
    bool m_platformOpen{false};   // a MidiPlatformPorts port, not RtMidi's
    QString m_portName;

    QVector<MidiParam>   m_params;
    QHash<QString, int>  m_paramIndex;  // paramId → index into m_params

    QVector<MidiBinding> m_bindings;
    QHash<quint32, int>  m_bindingIndex; // binding key → index into m_bindings
    QHash<quint32, MidiRelativeCcEncoding> m_relativeCcEncodings;
    // Encoding state for the automation-only injectVfoCcForAutomation() path,
    // kept separate from m_relativeCcEncodings so a test injection can never
    // collide with (and mis-lock) a real controller's binding key.
    MidiRelativeCcEncoding m_automationCcEncoding{MidiRelativeCcEncoding::Undetermined};

    bool    m_learning{false};
    QString m_learnParamId;
    // OksaSDR roadmap 432: right after a VFO knob's Learn the GUI thread is
    // busy for ~400 ms (the binding saved, the MIDI list rebuilt), and the
    // rest of the turn that did the Learn waits in the queue; dispatched
    // together it came out as one jump (Juan Carlos EA5WA's DJ jog: +487
    // steps, 243.5 kHz). For a short while after a Learn, the learned knob's
    // steps that waited in the queue are dropped.
    quint32 m_learnSettleKey{0};
    quint64 m_learnSettleUntilMs{0};
    int     m_learnSettleDropped{0};
    int     m_learnSettleGeneration{0};
    QString m_learnSettleParamId;
    MessageAlias m_messageAlias;

    QTimer* m_hotplugTimer;

    // Relative knob coalescing: accumulate steps over 20ms, apply acceleration
    struct RelativeAccum {
        int   steps{0};
        int   eventCount{0};     // events in this 20ms window for rate detection
        qint64 lastEventMs{0};   // for inter-event rate measurement
    };
    QHash<QString, RelativeAccum> m_relativeAccum; // paramId → accum
    QTimer* m_relativeTimer{nullptr};
    void accumulateRelativeStep(const QString& paramId, int delta);
    void flushRelativeAccum();
    void dispatchRelativeCc(const MidiBinding& binding, int value);
};

} // namespace AetherSDR

#endif // HAVE_MIDI
