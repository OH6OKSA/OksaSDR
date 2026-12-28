// The FlexControl knob (roadmap 519, Vel Tins DJ3CW: "I neither can add my
// FlexControl ... I used ... the FlexControl with SmartSDR and Aether SDR").
// The FlexControl is a USB serial device (VID 0x2192, PID 0x0010), not MIDI:
// 9600 8N1, semicolon-delimited ASCII, as the desktop's FlexControlManager
// reads it (src/core/FlexControlManager):
//   D; / D02;-D06;  the knob a step down (accelerated 2-6), U the same up
//   X1S;..X3S;      the buttons 1-3 (S tap, C double tap, L hold)
//   S; C; L;        the knob's press (button 4)
//   F0304;          the device's own reset
// Windows and Linux only (SerialLink: the Mac app is the iOS build and has
// no serial port, nor have iOS and Android).
//
// It is another controller on Radio Setup › MIDI/Keys, as the Ulanzi Dial
// is: its port there; until learned otherwise the knob tunes the VFO by the
// step and its press steps larger; Learn on a function takes the next
// FlexControl control as it takes a MIDI one. Its buttons send an event,
// not a press and a release, so a held function (PTT, the paddles, the
// straight key) is not learned for them: MOX is. A transmission it started
// ends when its port goes, as a MIDI controller's does.

#include "MobileEngine.h"

#include "SerialLink.h"
#include "core/AppSettings.h"
#include "core/MidiControlManager.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>
#include <utility>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

#if defined(HAVE_MIDI)

namespace {
const QString kFcPortKey = QStringLiteral("MobileFlexControlPort");
const QString kFcMapKey = QStringLiteral("MobileFlexControlMap");
const QString kFcReverseKey = QStringLiteral("MobileFlexControlReverse");
const QString kFcKnob = QStringLiteral("KNOB");
const QString kFcVfo = QStringLiteral("rx.tuneKnob");
constexpr int kFcBaud = 9600;
constexpr int kFcRetryMs = 5000;

QHash<QString, QString> fcDefaultMap()
{
    return {{kFcKnob, kFcVfo}, {QStringLiteral("4S"), QStringLiteral("rx.stepUp")}};
}
} // namespace

void MobileEngine::setupFlexControl()
{
    if (!SerialLink::supported()) {
        return;
    }
    const QJsonObject saved = QJsonDocument::fromJson(AppSettings::instance().value(kFcMapKey).toString().toUtf8()).object();
    if (saved.isEmpty()) {
        m_fcMap = fcDefaultMap();
    } else {
        for (auto it = saved.constBegin(); it != saved.constEnd(); ++it) {
            const QString id = it.value().toString();
            if (m_midi && m_midi->findParam(id)) {
                m_fcMap.insert(it.key(), id);
            }
        }
    }
    m_fcRetry = new QTimer(this);
    m_fcRetry->setSingleShot(true);
    m_fcRetry->setInterval(kFcRetryMs);
    connect(m_fcRetry, &QTimer::timeout, this, [this] { flexControlOpen(); });
    if (!flexControlPort().isEmpty()) {
        flexControlOpen();
    }
}

QString MobileEngine::flexControlPort() const
{
    return AppSettings::instance().value(kFcPortKey).toString().trimmed();
}

void MobileEngine::setFlexControlPort(const QString& port)
{
    if (!SerialLink::supported()) {
        return;
    }
    const QString p = port.trimmed();
    AppSettings::instance().setValue(kFcPortKey, p);
    AppSettings::instance().save();
    flexControlClose(QStringLiteral("port changed"));
    m_fcError.clear();
    if (!p.isEmpty()) {
        flexControlOpen();
    }
    qCInfo(lcMobile).noquote() << "FlexControl: port" << (p.isEmpty() ? QStringLiteral("none") : p);
    emit midiChanged();
}

void MobileEngine::setFlexControlReverse(bool on)
{
    AppSettings::instance().setValue(kFcReverseKey, on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    emit midiChanged();
}

void MobileEngine::refreshFlexControlPorts()
{
    emit midiChanged();
}

void MobileEngine::flexControlOpen()
{
    const QString port = flexControlPort();
    if (port.isEmpty() || !SerialLink::supported()) {
        return;
    }
    if (!m_fcLink) {
        m_fcLink = new SerialLink(this);
        connect(m_fcLink, &SerialLink::received, this, [this](const QByteArray& data) { flexControlRead(data); });
        connect(m_fcLink, &SerialLink::lost, this, [this](const QString& why) {
            flexControlClose(why);
            m_fcError = why;
            emit midiChanged();
            if (m_fcRetry && !flexControlPort().isEmpty()) {
                m_fcRetry->start();
            }
        });
    }
    if (m_fcLink->isOpen()) {
        return;
    }
    if (m_fcLink->open(port, kFcBaud)) {
        m_fcError.clear();
        m_fcBuffer.clear();
        qCInfo(lcMobile).noquote() << "FlexControl: open on" << port;
    } else {
        // Held by another program (SmartSDR, the desktop AetherSDR) or not
        // plugged in: tried again every few seconds while a port is set.
        const QString was = m_fcError;
        m_fcError = m_fcLink->error();
        if (m_fcError != was) {
            qCInfo(lcMobile).noquote() << "FlexControl: not opened on" << port << ":" << m_fcError;
        }
        if (m_fcRetry) {
            m_fcRetry->start();
        }
    }
    emit midiChanged();
}

void MobileEngine::flexControlClose(const QString& why)
{
    if (m_fcRetry) {
        m_fcRetry->stop();
    }
    if (m_fcLink && m_fcLink->isOpen()) {
        m_fcLink->close();
        qCInfo(lcMobile).noquote() << "FlexControl: closed (" << why << ")";
    }
    m_fcBuffer.clear();
    // A transmission it started ends with it (MOX, TUNE, a macro).
    if (std::exchange(m_fcKeyed, false)) {
        qCInfo(lcMobile) << "FlexControl: gone, what it keyed ends";
        midiEndTransmit(QStringLiteral("FlexControl gone"));
    }
}

void MobileEngine::flexControlRead(const QByteArray& data)
{
    m_fcBuffer.append(data);
    int end = -1;
    while ((end = m_fcBuffer.indexOf(';')) >= 0) {
        const QByteArray cmd = m_fcBuffer.left(end).trimmed();
        m_fcBuffer.remove(0, end + 1);
        if (!cmd.isEmpty()) {
            flexControlCommand(cmd);
        }
    }
    // Garbage without a ';' does not grow for ever.
    if (m_fcBuffer.size() > 256) {
        m_fcBuffer.clear();
    }
}

void MobileEngine::flexControlCommand(const QByteArray& cmd)
{
    const bool reverse = AppSettings::instance().value(kFcReverseKey).toString() == QLatin1String("1");
    if (cmd.startsWith('D') || cmd.startsWith('U')) {
        // The desktop's reading: D a step down, U up; 2-6 when turned fast.
        const int accel = cmd.size() > 1 ? std::clamp(cmd.mid(1).toInt(), 1, 6) : 1;
        int steps = cmd.startsWith('D') ? -accel : accel;
        if (reverse) {
            steps = -steps;
        }
        flexControlEvent(kFcKnob, steps);
        return;
    }
    int button = 0;
    char action = 0;
    if (cmd.startsWith('X') && cmd.size() >= 3) {
        button = cmd.at(1) - '0';
        action = cmd.at(2);
    } else if (cmd == "S" || cmd == "C" || cmd == "L") {
        button = 4;  // the knob's press
        action = cmd.at(0);
    }
    if (button >= 1 && button <= 4 && (action == 'S' || action == 'C' || action == 'L')) {
        flexControlEvent(QStringLiteral("%1%2").arg(button).arg(QLatin1Char(action)), 0);
    }
    // F...: the device reset itself; nothing to restore here (no LEDs driven).
}

void MobileEngine::flexControlEvent(const QString& signature, int steps)
{
    if (!m_midi) {
        return;
    }
    const bool knob = signature == kFcKnob;
    const QString last = knob ? tr("%1 %2").arg(flexControlName(kFcKnob), steps > 0 ? QStringLiteral("+") : QStringLiteral("−"))
                              : flexControlName(signature);
    if (last != m_midiActivity) {
        m_midiActivity = last;
        emit midiActivityChanged();
    }
    if (m_midi->isLearning()) {
        flexControlLearn(signature);
        return;
    }
    const QString id = m_fcMap.value(signature);
    const MidiParam* p = id.isEmpty() ? nullptr : m_midi->findParam(id);
    if (!p) {
        return;
    }
    if (knob) {
        if (id == kFcVfo) {
            midiTune(steps);
            return;
        }
        double now = 0.0;
        MobileEngine* const shown = radioInView();
        if (id == QLatin1String("rx.afGain")) {
            now = shown->afGain();
        } else if (id == QLatin1String("rx.agcThreshold")) {
            now = shown->agcThreshold();
        } else if (id == QLatin1String("tx.rfPower")) {
            now = shown->rfPower();
        } else if (id == QLatin1String("cw.speed")) {
            now = shown->cwSpeed();
        } else {
            return;
        }
        midiAction(id, float(std::clamp(now + steps, double(p->rangeMin), double(p->rangeMax))));
        return;
    }
    // A button's event: a trigger or a toggle runs once.
    const bool keyedBefore = std::exchange(m_midiKeyed, false);
    midiAction(id, 1.0f);
    if (m_midiKeyed && m_midiTxFunctions.contains(id)) {
        m_fcKeyed = true;
    }
    m_midiKeyed = m_midiKeyed || keyedBefore;
}

// The learn's function takes this control: the knob a knob's function (the
// VFO or a level), a button a button's, never a held one (the buttons send
// no release). A control another function had moves here, and the note
// says so (roadmap 73: never silently).
bool MobileEngine::flexControlLearn(const QString& signature)
{
    const QString id = m_midi->learningParamId();
    const MidiParam* p = m_midi->findParam(id);
    if (!p) {
        return false;
    }
    const bool knob = signature == kFcKnob;
    const bool knobFunction = p->type == MidiParamType::Slider;
    if (knob != knobFunction) {
        m_fcNote = knob ? tr("The FlexControl's knob turns the VFO or a level: press a button of the FlexControl for %1.").arg(p->displayName)
                        : tr("%1 is a knob's function: turn the FlexControl's knob for it.").arg(p->displayName);
        emit midiChanged();
        return false;
    }
    if (knob && id != kFcVfo && id != QLatin1String("rx.afGain") && id != QLatin1String("rx.agcThreshold")
        && id != QLatin1String("tx.rfPower") && id != QLatin1String("cw.speed")) {
        m_fcNote = tr("The FlexControl's knob cannot run %1.").arg(p->displayName);
        emit midiChanged();
        return false;
    }
    if (!knob && p->type == MidiParamType::Gate) {
        m_fcNote = tr("The FlexControl's buttons send a press, no hold: learn MOX instead of %1.").arg(p->displayName);
        emit midiChanged();
        return false;
    }
    const QString before = m_fcMap.value(signature);
    for (auto it = m_fcMap.begin(); it != m_fcMap.end();) {
        it = it.value() == id && it.key() != signature ? m_fcMap.erase(it) : std::next(it);
    }
    m_fcMap.insert(signature, id);
    m_midi->cancelLearn();
    if (!before.isEmpty() && before != id) {
        const MidiParam* o = m_midi->findParam(before);
        m_fcNote = tr("%1 moved from %2 to %3.").arg(flexControlName(signature), o ? o->displayName : before, p->displayName);
    } else {
        m_fcNote = tr("%1 runs %2.").arg(flexControlName(signature), p->displayName);
    }
    qCInfo(lcMobile).noquote() << "FlexControl: learned" << signature << "for" << p->displayName;
    flexControlSave();
    emit midiChanged();
    return true;
}

void MobileEngine::flexControlSave()
{
    QJsonObject o;
    for (auto it = m_fcMap.cbegin(); it != m_fcMap.cend(); ++it) {
        o.insert(it.key(), it.value());
    }
    // A cleared map saved as "none" (an empty one would read back as the defaults).
    if (o.isEmpty()) {
        o.insert(QStringLiteral("none"), QString());
    }
    AppSettings::instance().setValue(kFcMapKey, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}

void MobileEngine::flexControlUnbind(const QString& paramId)
{
    for (auto it = m_fcMap.begin(); it != m_fcMap.end();) {
        it = it.value() == paramId ? m_fcMap.erase(it) : std::next(it);
    }
    flexControlSave();
}

void MobileEngine::flexControlClearAll()
{
    m_fcMap.clear();
    m_fcNote.clear();
    flexControlSave();
}

QString MobileEngine::flexControlName(const QString& signature) const
{
    if (signature == kFcKnob) {
        return tr("FlexControl knob");
    }
    const int button = signature.left(1).toInt();
    const QChar a = signature.size() > 1 ? signature.at(1) : QLatin1Char('S');
    const QString how = a == QLatin1Char('C') ? tr("double tap") : a == QLatin1Char('L') ? tr("hold") : tr("tap");
    return button == 4 ? tr("FlexControl press (%1)").arg(how) : tr("FlexControl %1 (%2)").arg(button).arg(how);
}

QString MobileEngine::flexControlSource(const QString& paramId) const
{
    if (flexControlPort().isEmpty()) {
        return {};
    }
    for (auto it = m_fcMap.cbegin(); it != m_fcMap.cend(); ++it) {
        if (it.value() == paramId) {
            return flexControlName(it.key());
        }
    }
    return {};
}

void MobileEngine::flexControlStatus(QVariantMap& m) const
{
    const bool supported = SerialLink::supported();
    m.insert(QStringLiteral("fcSupported"), supported);
    if (!supported) {
        return;
    }
    m.insert(QStringLiteral("fcPorts"), SerialLink::ports());
    m.insert(QStringLiteral("fcPort"), flexControlPort());
    m.insert(QStringLiteral("fcOpen"), m_fcLink && m_fcLink->isOpen());
    m.insert(QStringLiteral("fcError"), m_fcError);
    m.insert(QStringLiteral("fcNote"), m_fcNote);
    m.insert(QStringLiteral("fcReverse"), AppSettings::instance().value(kFcReverseKey).toString() == QLatin1String("1"));
}

#else

void MobileEngine::setupFlexControl() {}
QString MobileEngine::flexControlPort() const { return {}; }
void MobileEngine::setFlexControlPort(const QString&) {}
void MobileEngine::setFlexControlReverse(bool) {}
void MobileEngine::refreshFlexControlPorts() {}
void MobileEngine::flexControlOpen() {}
void MobileEngine::flexControlClose(const QString&) {}
void MobileEngine::flexControlRead(const QByteArray&) {}
void MobileEngine::flexControlCommand(const QByteArray&) {}
void MobileEngine::flexControlEvent(const QString&, int) {}
bool MobileEngine::flexControlLearn(const QString&) { return false; }
void MobileEngine::flexControlSave() {}
void MobileEngine::flexControlUnbind(const QString&) {}
void MobileEngine::flexControlClearAll() {}
QString MobileEngine::flexControlName(const QString&) const { return {}; }
QString MobileEngine::flexControlSource(const QString&) const { return {}; }
void MobileEngine::flexControlStatus(QVariantMap& m) const { m.insert(QStringLiteral("fcSupported"), false); }

#endif

} // namespace AetherSDR::mobile
