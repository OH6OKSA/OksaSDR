// Own keys (roadmap 210, Justin Mann AI5OS: "Is there a way to create
// hotkeys for various functions in the mac version of this app"; his scheme
// ⌘1 to ⌘0 for the bands, Control-Shift with a letter for the modes).
//
// Radio Setup › MIDI/Keys lists the MIDI functions (MobileEngineMidi.cpp);
// Learn on one waits for a MIDI control, the Ulanzi Dial's and, from here,
// a key or a combination on the keyboard, whichever comes first. A function
// takes one key; the key shows under the function's name. The app's own
// keys (the arrows, + and −, F, T, A, F1-F12 and ⌘1-⌘0, Esc, Space) show as
// "(default)" and can be given away: a learned key does its new function
// instead (this filter runs before the page's keys). A key another function
// has, learned or by default, is asked on the row as a MIDI control is
// (Replace / Learn again).
//
// A learned key acts wherever the keyboard is except a text field, which
// keeps its typing; not while an own layout is edited. A key's auto-repeat
// does nothing. A held function (PTT (hold), the CW paddles, the straight
// key) is held as long as its key, and let go when the app leaves the
// front or the window loses the keyboard. Esc while a Learn waits cancels
// it. A knob's or a slider's function (the VFO knob, volume, AGC-T, RF
// power, CW speed) takes no key: a key has no value to give.
//
// Transmitting from a learned key is allowed as from the learned PTT key
// (a key is learned on purpose); Transmit from the controller is MIDI's
// and the dial's switch.
#include "MobileEngine.h"
#include "core/AppSettings.h"
#include "core/MidiControlManager.h"
#include <QCoreApplication>
#include <QGuiApplication>
#include <QInputMethodQueryEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

const QString kKeyMapKey = QStringLiteral("MobileKeyMap");
const Qt::KeyboardModifiers kKeyModMask =
    Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;

bool isModifierKey(int key)
{
    switch (key) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_Meta:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
    case Qt::Key_AltGr:
    case Qt::Key_CapsLock:
        return true;
    default:
        return false;
    }
}

// The key with its modifiers as text that stays the same everywhere
// ("Ctrl+1", "Ctrl+Shift+U"; on Apple's systems Qt's Control is Command).
QString signatureOf(int key, Qt::KeyboardModifiers mods)
{
    if (key == 0 || key == Qt::Key_unknown) {
        return {};
    }
    // Shift with a symbol is the symbol itself (Shift+= is +).
    if ((mods & Qt::ShiftModifier) && key < 0x80 && !QChar(key).isLetterOrNumber() && key != Qt::Key_Space) {
        mods &= ~Qt::KeyboardModifiers(Qt::ShiftModifier);
    }
    return QKeySequence(QKeyCombination(mods & kKeyModMask, Qt::Key(key))).toString(QKeySequence::PortableText);
}

// A text field has the keyboard: its typing is its own.
bool textInputFocused()
{
    QObject* focus = QGuiApplication::focusObject();
    if (!focus) {
        return false;
    }
    QInputMethodQueryEvent query(Qt::ImEnabled);
    QCoreApplication::sendEvent(focus, &query);
    return query.value(Qt::ImEnabled).toBool();
}

} // namespace

// As the key's symbols on Apple's systems (⌘1, ⌃⇧U); elsewhere in the
// same words on every device (Ctrl+Shift+U), not the system's language
// (a Finnish desktop said "Ctrl+Vaihto+U" in an English app).
QString MobileEngine::keyDisplay(const QString& signature)
{
#if defined(Q_OS_MACOS) || defined(Q_OS_IOS)
    const QString native = QKeySequence::fromString(signature, QKeySequence::PortableText).toString(QKeySequence::NativeText);
    return native.isEmpty() ? signature : native;
#else
    return signature;
#endif
}

// Whose the key is by default: the page's keys (OperateKeys.qml) and
// operateKey's F-keys. "tune10" is Up / Down, ten steps, no function.
QString MobileEngine::keyDefaultOwner(int key, Qt::KeyboardModifiers mods)
{
    mods &= kKeyModMask;
    const bool ctrl = mods & Qt::ControlModifier;
    if (mods & (Qt::AltModifier | Qt::MetaModifier)) {
        return {};
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12 && !ctrl) {
        return QStringLiteral("macro.f%1").arg(key - Qt::Key_F1 + 1);
    }
    if (ctrl) {
        if (key >= Qt::Key_0 && key <= Qt::Key_9 && !(mods & Qt::ShiftModifier)) {
            return QStringLiteral("macro.f%1").arg(key == Qt::Key_0 ? 10 : key - Qt::Key_0);
        }
        return {};
    }
    switch (key) {
    case Qt::Key_Left:
        return QStringLiteral("rx.tuneStepDown");
    case Qt::Key_Right:
        return QStringLiteral("rx.tuneStepUp");
    case Qt::Key_Up:
    case Qt::Key_Down:
        return QStringLiteral("tune10");
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        return QStringLiteral("global.panZoomIn");
    case Qt::Key_Minus:
        return QStringLiteral("global.panZoomOut");
    case Qt::Key_F:
        return mods == Qt::NoModifier ? QStringLiteral("global.freqEntry") : QString();
    case Qt::Key_T:
        return QStringLiteral("tx.tune");
    case Qt::Key_A:
        return mods == Qt::NoModifier ? QStringLiteral("tx.atuStart") : QString();
    case Qt::Key_Escape:
        return QStringLiteral("macro.stop");
    case Qt::Key_Space:
        return QStringLiteral("cw.ptt");
    default:
        return {};
    }
}

void MobileEngine::setupKeyMap()
{
    const QJsonObject o = QJsonDocument::fromJson(AppSettings::instance().value(kKeyMapKey).toString().toUtf8()).object();
    for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
        if (m_midi && m_midi->findParam(it.value().toString())) {
            m_keyMap.insert(it.key(), it.value().toString());
        }
    }
    if (!m_keyMap.isEmpty()) {
        QStringList parts;
        for (auto it = m_keyMap.constBegin(); it != m_keyMap.constEnd(); ++it) {
            parts << it.key() + QStringLiteral(" ") + it.value();
        }
        qCInfo(lcMobile).noquote() << "keys:" << m_keyMap.size() << "learned:" << parts.join(QStringLiteral(", "));
    }
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            keyMapRelease(QStringLiteral("app not in front"));
        }
    });
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow* window) {
        if (!window) {
            keyMapRelease(QStringLiteral("window lost the keyboard"));
        }
    });
}

void MobileEngine::keyMapSave()
{
    QJsonObject o;
    for (auto it = m_keyMap.constBegin(); it != m_keyMap.constEnd(); ++it) {
        o.insert(it.key(), it.value());
    }
    if (o.isEmpty()) {
        AppSettings::instance().remove(kKeyMapKey);
    } else {
        AppSettings::instance().setValue(kKeyMapKey, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    }
    AppSettings::instance().save();
}

// A held function's key whose release will not come: let go.
void MobileEngine::keyMapRelease(const QString& why)
{
    if (m_keyGateId.isEmpty()) {
        return;
    }
    const QString id = m_keyGateId;
    m_keyGateId.clear();
    m_keyGateKey = 0;
    qCInfo(lcMobile).noquote() << "keys:" << id << "let go," << why;
    m_keyActionRunning = true;
    midiAction(id, 0.0f);
    m_keyActionRunning = false;
}

// What the row shows for the key: the learned one, else the app's own
// "(default)" while no learned key has taken it.
QString MobileEngine::keyMapSource(const QString& paramId) const
{
    for (auto it = m_keyMap.constBegin(); it != m_keyMap.constEnd(); ++it) {
        if (it.value() == paramId) {
            return keyDisplay(it.key());
        }
    }
    QStringList defaults;
    const auto add = [this, &defaults](int key, Qt::KeyboardModifiers mods, const QString& shown) {
        if (!m_keyMap.contains(signatureOf(key, mods))) {
            defaults << (shown.isEmpty() ? keyDisplay(signatureOf(key, mods)) : shown);
        }
    };
    if (paramId == QLatin1String("rx.tuneStepDown")) {
        add(Qt::Key_Left, {}, QStringLiteral("←"));
    } else if (paramId == QLatin1String("rx.tuneStepUp")) {
        add(Qt::Key_Right, {}, QStringLiteral("→"));
    } else if (paramId == QLatin1String("global.panZoomIn")) {
        add(Qt::Key_Plus, {}, QStringLiteral("+"));
    } else if (paramId == QLatin1String("global.panZoomOut")) {
        add(Qt::Key_Minus, {}, QStringLiteral("−"));
    } else if (paramId == QLatin1String("global.freqEntry")) {
        add(Qt::Key_F, {}, QStringLiteral("F"));
    } else if (paramId == QLatin1String("tx.tune")) {
        add(Qt::Key_T, {}, QStringLiteral("T"));
    } else if (paramId == QLatin1String("tx.atuStart")) {
        add(Qt::Key_A, {}, QStringLiteral("A"));
    } else if (paramId == QLatin1String("macro.stop")) {
        add(Qt::Key_Escape, {}, QString());
    } else if (paramId == QLatin1String("cw.ptt")) {
        add(Qt::Key_Space, {}, QString());
    } else if (paramId.startsWith(QLatin1String("macro.f"))) {
        const int n = paramId.mid(7).toInt();
        if (n >= 1 && n <= 12) {
            add(Qt::Key_F1 + n - 1, {}, QString());
            if (n <= 10) {
                add(n == 10 ? Qt::Key_0 : Qt::Key_0 + n, Qt::ControlModifier, QString());
            }
        }
    }
    return defaults.isEmpty() ? QString() : defaults.join(QStringLiteral(" · ")) + QStringLiteral(" ") + tr("(default)");
}

bool MobileEngine::keyMapEvent(QKeyEvent* event)
{
    if (!m_midi) {
        return false;
    }
    const bool press = event->type() == QEvent::KeyPress;
    const int key = event->key();
    const Qt::KeyboardModifiers mods = event->modifiers() & kKeyModMask;

    // A Learn waiting for a key: the next key (with its modifiers) is it.
    if (!m_keyLearnId.isEmpty()) {
        if (isModifierKey(key)) {
            return false;
        }
        if (!press || event->isAutoRepeat()) {
            return true;
        }
        if (key == Qt::Key_Escape && mods == Qt::NoModifier) {
            qCInfo(lcMobile) << "keys: learning cancelled (Esc)";
            midiCancelLearn();
            return true;
        }
        const QString sig = signatureOf(key, mods);
        const MidiParam* p = m_midi->findParam(m_keyLearnId);
        if (sig.isEmpty() || !p) {
            return true;
        }
        const QString learnId = m_keyLearnId;
        m_keyLearnId.clear();
        m_midi->cancelLearn();
        // Whose the key is now: a learned function's, else the app's own.
        QString owner = m_keyMap.value(sig);
        bool byDefault = false;
        if (owner.isEmpty()) {
            owner = keyDefaultOwner(key, mods);
            byDefault = !owner.isEmpty();
        }
        if (!owner.isEmpty() && owner != learnId) {
            const MidiParam* o = m_midi->findParam(owner);
            const QString ownerName = owner == QLatin1String("tune10") ? tr("Tune 10 steps") : (o ? o->displayName : owner);
            m_midiConflictParam = learnId;
            m_midiConflictIsKey = true;
            m_keyConflictSig = sig;
            m_midiConflictIds = byDefault ? QStringList() : QStringList{owner};
            m_midiConflictText = byDefault ? tr("%1 is %2's key (default).").arg(keyDisplay(sig), ownerName)
                                           : tr("%1 is already the %2's.").arg(keyDisplay(sig), ownerName);
            qCInfo(lcMobile).noquote() << QStringLiteral("keys: learn %1 caught %2, %3's%4: asked")
                                              .arg(p->displayName, sig, ownerName,
                                                   byDefault ? QStringLiteral(" (default)") : QString());
            emit midiChanged();
            return true;
        }
        for (auto it = m_keyMap.begin(); it != m_keyMap.end();) {
            it = it.value() == learnId ? m_keyMap.erase(it) : std::next(it);
        }
        m_keyMap.insert(sig, learnId);
        keyMapSave();
        qCInfo(lcMobile).noquote() << "keys: learned" << sig << "for" << p->displayName;
        emit midiChanged();
        return true;
    }

    // A held function's key let go (also with its modifiers changed).
    if (!press && !m_keyGateId.isEmpty() && key == m_keyGateKey) {
        if (!event->isAutoRepeat()) {
            keyMapRelease(QStringLiteral("key released"));
        }
        return true;
    }
    if (m_keyMap.isEmpty() || isModifierKey(key)) {
        return false;
    }
    const QString sig = signatureOf(key, mods);
    const QString id = m_keyMap.value(sig);
    if (id.isEmpty()) {
        return false;
    }
    // A text field types it; an own layout being edited keys nothing.
    if (textInputFocused()) {
        return false;
    }
    if (!press || event->isAutoRepeat() || m_layoutEditing) {
        return true;
    }
    const MidiParam* p = m_midi->findParam(id);
    if (!p) {
        return false;
    }
    qCInfo(lcMobile).noquote() << "keys:" << sig << "->" << p->displayName;
    m_keyActionRunning = true;
    if (p->type == MidiParamType::Gate) {
        keyMapRelease(QStringLiteral("another held key"));
        m_keyGateId = id;
        m_keyGateKey = key;
        midiAction(id, 1.0f);
    } else {
        midiAction(id, 1.0f);
    }
    m_keyActionRunning = false;
    return true;
}

} // namespace AetherSDR::mobile
