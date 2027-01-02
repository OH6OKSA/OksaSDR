#include "MobileEngine.h"
#include "MidiPairing.h"

#include "FlexReceiver.h"
#include "FramePacer.h"
#include "gui/AtuPreTuneCenters.h"
#include "MiniMqtt.h"
#include "MobileWorkspace.h"

#ifdef HAVE_MIDI
#include "core/AetherDspModePolicy.h"
#include "core/MidiControlManager.h"
#endif
#include "TextScale.h"
#include "core/PgxlConnection.h"
#include <QAccessible>
#include <QQmlContext>
#include <QQmlEngine>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <QCoreApplication>

#include "gui/ModeFilterPresets.h"
#include "core/SystemInfo.h"
#include "core/NetworkMtuPolicy.h"
#include "gui/VoiceModeGate.h"

#include "AudioSession.h"
#include "QsoLog.h"
#ifdef Q_OS_ANDROID
#include <QtCore/private/qandroidextras_p.h>
#include <QtCore/qcoreapplication_platform.h>
#include <QCoreApplication>
#include <QJniObject>
#endif
#include <QSet>
#include <QLocale>
#include <QRegularExpression>
#include <QTime>
#include <QUrl>
#include "Ft8Engine.h"
#include "Js8Engine.h"
#include "ShareText.h"
#include "Haptics.h"

#include "ScreenAwake.h"
#include "SecureStore.h"
#include "SideKeys.h"
#include "KeyboardGuard.h"
#include "RightClick.h"

#include "core/AppActivity.h"
#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/DxClusterClient.h"
#include "core/DxSpot.h"
#include "core/SpotModeResolver.h"
#include "core/ClientComp.h"
#include "core/ClientDeEss.h"
#include "core/ClientEq.h"
#include "core/ClientFinalLimiter.h"
#include "core/ClientGate.h"
#include "core/ClientPudu.h"
#include "core/ClientReverb.h"
#include "core/ClientDelay.h"
#include "core/ClientTube.h"
#include "core/RadioDiscovery.h"
#include "core/backends/IRadioBackend.h"
#include "core/backends/flex/PanadapterStream.h"
#include "core/discovery/RadioDiscoverySource.h"
#include "core/CtcssTones.h"
#include "core/MemoryRecallPolicy.h"
#include "core/CallsignInfo.h"
#include "core/CallsignLookupService.h"
#include "core/CtyDatParser.h"
#include "core/QrzLookupSettings.h"
#include "core/CwSidetoneGenerator.h"
#include "core/CwxLocalKeyer.h"
#include "core/IambicKeyer.h"
#include "models/ProfileLoadCommand.h"
#include "models/CwRxModel.h"
#include "core/OliviaDecoder.h"
#include "core/RsidCodec.h"
#include "core/PskDecoder.h"
#include "core/SstvDecoder.h"
#include "core/RttyDecoder.h"
#include "models/EqualizerModel.h"
#include "gui/MemoryCommands.h"
#include "models/CwxModel.h"
#include "models/DecoderAudioModel.h"
#include "models/MeterModel.h"
#include "models/PanadapterModel.h"
#include "models/SliceModel.h"
#include "models/SpotModel.h"
#include "models/TnfModel.h"
#include "models/TransmitModel.h"
#include "models/TuningIndicatorModel.h"
#include "models/XvtrPolicy.h"
#include "models/BandSettings.h"
#include "models/BandDefs.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include <QInputMethodQueryEvent>
#include <QQuickItem>
#include <QQuickWindow>
#ifdef Q_OS_IOS
#include <qpa/qwindowsysteminterface.h>
#endif
#include <QElapsedTimer>
#include <QDesktopServices>
#include "core/KiwiSdrClient.h"
#include <QStyleHints>
#include <QKeyEvent>
#include <QPointer>
#include <QHostAddress>
#include <QtEndian>
#include <QHostInfo>
#include <QJsonArray>
#include <QClipboard>
#include <QJsonDocument>
#include <QSysInfo>
#include <QJsonObject>
#include <QPermissions>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QThread>
#include <QDateTime>
#include <QMetaEnum>
#include <QNetworkInformation>
#include <QNetworkProxy>
#include <QNetworkInterface>
#include <QTimer>
#include <QTimeZone>
#include <QMediaDevices>
#include <QMutex>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID)
#include <cerrno>
#include <cstring>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#if defined(Q_OS_IOS) || defined(Q_OS_MACOS)
#include <mach/mach.h>
#endif

Q_LOGGING_CATEGORY(lcMobile, "aether.mobile")

namespace AetherSDR::mobile {

namespace {
QVariantList wanClients(const WanRadioInfo& radio);
} // namespace

namespace {
// Transmit lock: armed for five minutes after the last transmission, by a
// press held for a second.
constexpr qint64 kTxArmMs = 5 * 60 * 1000;
constexpr int kTxArmHoldMs = 1000;
}

namespace {

MobileEngine* s_instance = nullptr;

constexpr double kS9Dbm = -73.0;
// The radio's remote_audio_tx VITA-49 port (FlexLib).
constexpr quint16 kRadioTxAudioPort = 4991;
const QString kLastAddressKey = QStringLiteral("MobileLastRadioAddress");
const QString kSavedRadiosKey = QStringLiteral("MobileSavedRadios");
constexpr int kMaxSavedRadios = 30;

// An IP address or a host name (RFC 1123 labels), as a radio may be entered.
bool isAddressOrHostName(const QString& entered)
{
    static const QRegularExpression kHostName(QStringLiteral(
        "^(?=.{1,253}$)[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?(\\.[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*\\.?$"));
    return !QHostAddress(entered).isNull() || kHostName.match(entered).hasMatch();
}
// Roadmap 536: the day the battery notice was last shown (once a week at most).
const QString kBatteryNoticeKey = QStringLiteral("MobileBatteryNoticeDay");
const QString kControlsVisibleKey = QStringLiteral("MobileControlsVisible");
const QString kControlsDetachedKey = QStringLiteral("MobileControlsDetached");
const QString kControlsFloatOpenKey = QStringLiteral("MobileControlsFloatOpen");
const QString kControlsOwnWindowKey = QStringLiteral("MobileControlsOwnWindow");
const QString kControlsWindowRectKey = QStringLiteral("MobileControlsWindowRect");
const QString kControlsFloatRectKey = QStringLiteral("MobileControlsFloatRect_%1");
const QString kTuneRowsShownKey = QStringLiteral("MobileTuneRowsShown");
const QString kRadioStepButtonsKey = QStringLiteral("MobileRadioStepButtons");
const QString kDeviceMicSelection = QStringLiteral("PC");
// The microphone is kept open the whole time the app is connected and in
// front (roadmap 216), on every device: iOS since build 221, Android and the
// desktops since Android beta 123. OKSASDR_TEST_MIC_ALWAYS=0 turns it off
// for a test run (a comparison with how it was).
bool micAlwaysOpenHere()
{
    static const bool off = qEnvironmentVariable("OKSASDR_TEST_MIC_ALWAYS") == QLatin1String("0");
    return !off;
}
// In receive the open microphone's audio is not processed or sent (roadmap
// 319 b). OKSASDR_TEST_MIC_IDLE=0 sends it the whole time, as builds 221-239
// did, for a comparison.
bool micIdleInReceiveHere()
{
    static const bool off = qEnvironmentVariable("OKSASDR_TEST_MIC_IDLE") == QLatin1String("0");
    return !off;
}
// In front for that microphone: on the screen, also while something lies over
// the app for a moment (the control centre, a banner: inactive), so that it
// is not closed and opened for those.
bool appInFrontForMic()
{
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    return state == Qt::ApplicationActive || state == Qt::ApplicationInactive;
}
constexpr int kPanPixelsSettleMs = 400;
// The radio's FFT vertical encoding, the same in every orientation and on
// every device: the desktop's 700 rows, also the decoder's default. It used
// to follow the view's height (226 rows in iPad landscape, 406 in portrait);
// when the radio's y_pixels echo for a rotation was missed, the decoder kept
// the old height and the trace and 3D view drew flat until the next resend.
constexpr int kPanYPixels = 700;
// A pan not shown: the radio's own width for a new panadapter, its FFT and
// waterfall rows a few hundred bytes, the slices on it still decoding from
// their DAX (narrowHiddenPans).
constexpr int kHiddenPanPixels = 50;
// The pan's dBm scale the radio encodes against. Bins below the bottom are
// pinned there, and narrow FFT bins on a quiet band with RF gain 0 sit near
// -140 dBm, under the radio's usual -135 bottom: the trace and the 3D view
// then drew a flat line. The app scales the view itself, so ask for a scale
// wide enough to hold the noise and the strongest signals.
constexpr float kPanMinDbm = -165.0f;
constexpr float kPanMaxDbm = -20.0f;
// SmartLink UDP port when the radio reports none (FlexLib default).
constexpr quint16 kDefaultWanUdpPort = 4993;
constexpr int kWanReconnectMs = 5000;
// The SmartLink server answers a connect request within a second or two.
constexpr int kConnectReadyMs = 10000;
// Wait for the network to settle after a change (a hotspot comes up in steps).
constexpr int kNetworkSettleMs = 1500;
// Roadmap 366: packets from the radio in the settling wait that show the
// session still works on the network it has (its FFT, meters and audio
// bring dozens a second; a session left on a network that went brings none).
constexpr int kNetworkAlivePackets = 5;
// Fraction of the span kept between the passband and the edge while tuning.
constexpr double kPanFollowEdge = 0.1;
// Coalescing interval for pan moves during a drag.
constexpr int kPanMoveMs = 40;
// A chosen frequency's centring waits this long after the radio's last
// report of the slice (a memory brings frequency, mode and filter one by
// one; RADE switches the mode 400 ms after a FreeDV station), and gives up
// after kCentreWithinMs.
constexpr int kCentreSettleMs = 600;
constexpr int kCentreWithinMs = 4000;
// How long a dragged pan centre is shown before the radio's echo rules again.
constexpr int kPanPreviewHoldMs = 700;
// A spot from the Log tab: its echo from the cluster waited for this long,
// then the outcome shown this long (roadmap 67).
constexpr int kDxSpotEchoMs = 30000;
constexpr int kDxSpotStatusMs = 120000;
constexpr double kDbPerSUnit = 6.0;

// The app's memory in MB: on iOS and macOS its physical footprint (what
// Xcode shows, and what the system's memory limit for the app counts),
// elsewhere the resident set; 0 where it cannot be read.
double processMemoryMB()
{
#if defined(Q_OS_IOS) || defined(Q_OS_MACOS)
    task_vm_info_data_t info{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS) {
        return 0.0;
    }
    return info.phys_footprint / (1024.0 * 1024.0);
#elif defined(Q_OS_LINUX)
    // /proc/self/statm: total and resident size in pages.
    QFile statm(QStringLiteral("/proc/self/statm"));
    if (!statm.open(QIODevice::ReadOnly)) {
        return 0.0;
    }
    const QList<QByteArray> fields = statm.readAll().split(' ');
    return fields.size() > 1 ? fields.at(1).toDouble() * sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0) : 0.0;
#else
    return 0.0;
#endif
}

} // namespace

namespace {
// Keyboard diagnostics (Pentti's MacBook: no typing into any field): which
// item has focus, and whether Qt sees key or input-method events for it;
// summed up when a text field lets go. A few lines per field, not per key.
class KeyboardDiag : public QObject {
public:
    explicit KeyboardDiag(QObject* parent) : QObject(parent) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        const QEvent::Type t = event->type();
        if ((t == QEvent::KeyPress || t == QEvent::InputMethod) && receiver == QGuiApplication::focusObject()) {
            if (t == QEvent::KeyPress) {
                ++keys;
                // Navigation keys by their codes (nothing typed): which an
                // arrow reaches a field as (Christoph Steinert DM5HF's Mac,
                // build 170: the arrows did not move the cursor).
                const auto* nk = static_cast<QKeyEvent*>(event);
                const int code = nk->key();
                const bool navigation = (code >= Qt::Key_Home && code <= Qt::Key_PageDown) || code == Qt::Key_Delete
                    || (code >= 0xF700 && code <= 0xF8FF) || (code == 0 && nk->text().size() == 1 && nk->text().at(0).unicode() >= 0xF700);
                if (navigation && ++navigationKeys <= 4) {
                    qCInfo(lcMobile).noquote() << QStringLiteral("keyboard: navigation key 0x%1 (text %2) reached %3")
                                                      .arg(code, 0, 16)
                                                      .arg(nk->text().isEmpty() ? QStringLiteral("none") : QStringLiteral("0x%1").arg(int(nk->text().at(0).unicode()), 0, 16))
                                                      .arg(QString::fromLatin1(receiver->metaObject()->className()));
                }
                if (keys <= 3) {
                    // Not the key itself: what is typed may be a password.
                    const auto* k = static_cast<QKeyEvent*>(event);
                    qCInfo(lcMobile).noquote() << QStringLiteral("keyboard: a key (%1) reached %2")
                                                      .arg(k->text().isEmpty() ? QStringLiteral("no text") : QStringLiteral("with text"),
                                                           QString::fromLatin1(receiver->metaObject()->className()));
                }
            } else {
                ++inputMethod;
            }
        }
        return false;
    }
    int keys{0};
    int navigationKeys{0};
    int inputMethod{0};
};

// On a Mac an iPad app gets the keyboard as key presses only: the typed text
// never reached Qt's text responder (build 108, a tester's MacBook: no key or
// text event at the focused field, the GameController handler already off).
// There the text fields report no input method, so Qt's view sends each press
// with its text (from the Mac's layout: ä, ö, /) as a key event, the way the
// desktop types.
class MacTextKeys : public QObject {
public:
    explicit MacTextKeys(QObject* parent) : QObject(parent) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (event->type() != QEvent::InputMethodQuery
            || !(receiver->inherits("QQuickTextInput") || receiver->inherits("QQuickTextEdit"))) {
            return false;
        }
        // Answered as QQuickItem::event does, ImEnabled excepted.
        const auto* item = static_cast<QQuickItem*>(receiver);
        auto* query = static_cast<QInputMethodQueryEvent*>(event);
        const uint queries = uint(query->queries());
        for (uint i = 0; i < 32; ++i) {
            const auto q = static_cast<Qt::InputMethodQuery>(int(queries & (1u << i)));
            if (q) {
                query->setValue(q, q == Qt::ImEnabled ? QVariant(false) : item->inputMethodQuery(q));
            }
        }
        query->accept();
        return true;
    }
};

// A press anywhere outside the focused text field lets go of the keyboard.
// The field kept it whatever else was pressed (the app's buttons take no
// focus), so on an iPad with a Magic Keyboard Space typed into the Log
// tab's callsign field instead of keying PTT, and neither PTT, the display
// nor the panel gave it back (the user, build 139). Let go, the page takes
// the keyboard again (OperateKeys); a press inside the field (or its eye
// button) keeps typing.
class TextFocusRelease : public QObject {
public:
    explicit TextFocusRelease(QObject* parent) : QObject(parent) {}
    // PTT (keepsTextFocus) keeps the field and its keyboard: the operator
    // keys between typing a call and logging it (roadmap 142, the user on
    // the iPad, build 203's preview). The deepest visible item under the
    // point, topmost first (the controls drawer's items are in the overlay,
    // a child of the content item), and its parents.
    static QQuickItem* deepestAt(QQuickItem* item, const QPointF& scenePos, int depth = 0)
    {
        if (depth > 64) {
            return nullptr;
        }
        QList<QQuickItem*> children = item->childItems();
        std::stable_sort(children.begin(), children.end(),
                         [](const QQuickItem* a, const QQuickItem* b) { return a->z() < b->z(); });
        for (auto it = children.crbegin(); it != children.crend(); ++it) {
            QQuickItem* child = *it;
            if (!child->isVisible() || child->opacity() <= 0.0 || child->property("passesPresses").toBool()) {
                continue;   // also the render tool's stand-ins (keyboard, bars), which only draw
            }
            // As Qt delivers a press: a child may lie outside its parent (the
            // room to press under PTT, PttButton.touchBelow), unless the
            // parent clips.
            const bool inside = child->contains(child->mapFromScene(scenePos));
            if (!inside && child->clip()) {
                continue;
            }
            if (QQuickItem* deeper = deepestAt(child, scenePos, depth + 1)) {
                return deeper;
            }
            if (!inside) {
                continue;
            }
            // Only what takes a press or draws counts: an empty container
            // is passed through (the popups' layer and the page's layout
            // loaders cover the window), as Qt passes a press below it.
            if (child->inherits("QQuickOverlay")) {
                continue;   // takes presses only to close popups; its popups count
            }
            if (child->acceptedMouseButtons() != Qt::NoButton || child->acceptTouchEvents()
                || child->flags().testFlag(QQuickItem::ItemHasContents)) {
                return child;
            }
        }
        return nullptr;
    }
    // Whether the item under the point, or one it is in, asks for the right
    // mouse button (roadmap 533).
    static bool takesRightClickAt(QQuickItem* root, const QPointF& scenePos)
    {
        for (QQuickItem* up = deepestAt(root, scenePos); up; up = up->parentItem()) {
            if (up->property("takesRightClick").toBool()) {
                return true;
            }
        }
        return false;
    }
    static bool keepsTextFocusAt(QQuickItem* root, const QPointF& scenePos)
    {
        QElapsedTimer walk;
        walk.start();
        QQuickItem* deepest = deepestAt(root, scenePos);
        if (qEnvironmentVariableIsSet("OKSASDR_DEBUG_PRESS")) {
            qInfo().noquote() << "press: the walk over the items took" << QString::number(walk.nsecsElapsed() / 1000) << "us";
            QStringList chain;
            for (QQuickItem* up = deepest; up && chain.size() < 8; up = up->parentItem()) {
                chain << QString::fromLatin1(up->metaObject()->className()) + QLatin1Char(':') + up->objectName();
            }
            qInfo().noquote() << "press over a text field's page:" << chain.join(QStringLiteral(" < "));
        }
        for (QQuickItem* up = deepest; up; up = up->parentItem()) {
            if (up->property("keepsTextFocus").toBool()) {
                return true;
            }
        }
        return false;
    }
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::TouchBegin) {
            return false;
        }
        auto* window = qobject_cast<QQuickWindow*>(receiver);
        auto* field = qobject_cast<QQuickItem*>(QGuiApplication::focusObject());
        if (!window || !field || field->window() != window
            || !(field->inherits("QQuickTextInput") || field->inherits("QQuickTextEdit"))) {
            return false;
        }
        const auto* press = static_cast<QPointerEvent*>(event);
        if (press->points().isEmpty()) {
            return false;
        }
        const QPointF at = press->points().first().scenePosition();
        if (!field->contains(field->mapFromScene(at)) && !keepsTextFocusAt(window->contentItem(), at)) {
            // What the press landed on, in the log (the iPad, build 210: in
            // landscape a tap on PTT above the on-screen keyboard let the
            // field go and keyed nothing, which the render tool does not do).
            QStringList chain;
            for (QQuickItem* up = deepestAt(window->contentItem(), at); up && chain.size() < 5; up = up->parentItem()) {
                chain << QString::fromLatin1(up->metaObject()->className()).section(QLatin1Char('_'), 0, 0)
                             + (up->objectName().isEmpty() ? QString() : QLatin1Char(':') + up->objectName());
            }
            // With the press as the screen has it and where the window is
            // on its screen (an iPad in landscape with its keyboard up,
            // build 213: eight presses meant for PTT and one for a field
            // landed just under their targets; whether the view and the
            // touches disagree there shows in these numbers).
            const QPointF global = press->points().first().globalPosition();
            const QRect screen = window->screen() ? window->screen()->geometry() : QRect();
            qCInfo(lcMobile).noquote() << QStringLiteral("keyboard: a press at %1,%2 let the field go%10: %3 (on the screen %4,%5; the window at %6,%7 of %8x%9)")
                                              .arg(qRound(at.x())).arg(qRound(at.y()))
                                              .arg(chain.isEmpty() ? QStringLiteral("nothing under it") : chain.join(QStringLiteral(" < ")))
                                              .arg(qRound(global.x())).arg(qRound(global.y()))
                                              .arg(window->x()).arg(window->y()).arg(screen.width()).arg(screen.height())
                                              .arg(deferRelease() ? QStringLiteral(" in a moment, unless its text changes") : QString());
            // Roadmap 247 (Ranjith Unnikrishnan's iPhone, build 224: a key
            // copied to the clipboard never pasted): the system's edit menu
            // (Paste, Copy, Select All) lies over the page, and the tap on
            // its Paste came here as a press outside the field, which let
            // the field go before the text arrived ("0 key and 1 input-method
            // events reached it"). The field goes a moment later instead,
            // and stays when its text changed meanwhile (the paste landed);
            // while the system asks "Allow Paste" the app is inactive, and
            // the wait goes on until it is back.
            if (deferRelease()) {
                releaseLater(field, field->property("text").toString(), 0);
            } else {
                releaseNow(field);
            }
        }
        return false;
    }

private:
    // The phones' and tablets' edit menus; a desktop releases at once (its
    // context menu is a window of its own). OKSASDR_DEFER_FOCUS_RELEASE=MS
    // tests the deferred path on a desktop, waiting MS (100 or more).
    static int testDelayMs()
    {
        static const int ms = qEnvironmentVariableIntValue("OKSASDR_DEFER_FOCUS_RELEASE");
        return ms >= 100 ? ms : 0;
    }
    static bool deferRelease()
    {
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
        return true;
#else
        return testDelayMs() > 0;
#endif
    }
    static void releaseNow(QQuickItem* field)
    {
        field->setFocus(false);
        // And the on-screen keyboard goes (roadmap 142, Robin Bishop
        // G5OUT's iPhone: an iPhone's keyboard has no key to hide it,
        // and Return in the Log tab's call logs the contact).
        QGuiApplication::inputMethod()->hide();
    }
    void releaseLater(QQuickItem* field, const QString& textAtPress, int waited)
    {
        QTimer::singleShot(testDelayMs() > 0 ? testDelayMs() : kReleaseDelayMs, this, [this, guard = QPointer<QQuickItem>(field), textAtPress, waited] {
            QQuickItem* f = guard.data();
            if (!f || !f->hasActiveFocus()) {
                return;   // gone, or let go meanwhile (another field took it)
            }
            if (QGuiApplication::applicationState() != Qt::ApplicationActive && waited < kMaxInactiveWaits) {
                releaseLater(f, textAtPress, waited + 1);   // the system's "Allow Paste" is up
                return;
            }
            // A paste adds text; on an iPad the CW field's text changed after
            // every press with nothing pasted (roadmap 410, Ian Gilchrist
            // VK1HF's log, build 254: "keeps its focus ... (a paste)" at each
            // press, so the keyboard never went), so only a gain of two or
            // more characters counts as one.
            const QString now = f->property("text").toString();
            if (now != textAtPress) {
                const bool paste = now.size() >= textAtPress.size() + 2;
                qCInfo(lcMobile).noquote() << QStringLiteral("keyboard: the field's text changed after the press, %1 -> %2 characters%3: %4")
                                                  .arg(textAtPress.size())
                                                  .arg(now.size())
                                                  .arg(now.startsWith(textAtPress) ? QStringLiteral(", added at the end") : QString())
                                                  .arg(paste ? QStringLiteral("a paste, the field keeps its focus") : QStringLiteral("no paste, let go"));
                if (paste) {
                    return;
                }
            }
            releaseNow(f);
        });
    }
    static constexpr int kReleaseDelayMs = 300;
    static constexpr int kMaxInactiveWaits = 200;   // 60 s at most for the system's question
};

// The developer link's press marks ("pressmarks on" in a plan): each press
// at a window goes to the log with what is under it and is marked on the
// screen. On the user's iPad in landscape (build 213) the presses meant for
// PTT above the on-screen keyboard came in 0-24 pt under the button: with
// the marks a tester sees whether the app takes a press where the finger is.
class PressMarks : public QObject {
public:
    explicit PressMarks(MobileEngine* engine) : QObject(engine), m_engine(engine) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (!m_engine->pressMarks()
            || (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::TouchBegin)) {
            return false;
        }
        auto* window = qobject_cast<QQuickWindow*>(receiver);
        const auto* press = static_cast<QPointerEvent*>(event);
        if (!window || press->points().isEmpty()) {
            return false;
        }
        const QPointF at = press->points().first().scenePosition();
        QStringList chain;
        for (QQuickItem* up = TextFocusRelease::deepestAt(window->contentItem(), at); up && chain.size() < 4;
             up = up->parentItem()) {
            chain << QString::fromLatin1(up->metaObject()->className()).section(QLatin1Char('_'), 0, 0)
                         + (up->objectName().isEmpty() ? QString() : QLatin1Char(':') + up->objectName());
        }
        m_engine->markPress(at, chain.isEmpty() ? QStringLiteral("nothing") : chain.join(QStringLiteral(" < ")));
        return false;
    }

private:
    MobileEngine* m_engine;
};

// The operator is there: a touch, a click, a wheel or a key on any of the
// app's windows (counted once, at the window). FT8 / FT4's Answer CQ and
// Keep CQ start no new QSO after the presence limit without one.
class OperatorPresence : public QObject {
public:
    explicit OperatorPresence(MobileEngine* engine) : QObject(engine), m_engine(engine) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::TouchBegin:
        case QEvent::Wheel:
        case QEvent::KeyPress:
            if (receiver->isWindowType()) {
                m_engine->noteOperator();
            }
            break;
        default:
            break;
        }
        return false;
    }

private:
    MobileEngine* m_engine;
};

// Backspace from a hardware keyboard where the input method is off (a Mac's
// text fields, MacTextKeys; an iPad's keypads and the operate page): Qt's
// UIKit key mapping has no entry for it, so it arrives as key 8 with the
// text "\b" (0x7F from some keyboards), which a text field does not take
// as a deletion and refuses as text. Typing worked on Pentti Pärnänen
// OH6PP's MacBook (build 140) but Backspace did nothing. Sent on as
// Key_Backspace, as Qt's own AppKit mapping does on macOS.
class AppleControlKeys : public QObject {
public:
    explicit AppleControlKeys(QObject* parent) : QObject(parent) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease) {
            return false;
        }
        const auto* key = static_cast<QKeyEvent*>(event);
        // A key Qt's UIKit mapping does not know arrives as its character's
        // code: Backspace as 8, and a Mac's arrows, Home, End and forward
        // Delete would as AppKit's function-key characters (0xF700...), as
        // its own AppKit mapping takes them on macOS.
        int code = key->key();
        if ((code == 0 || code == Qt::Key_unknown) && key->text().size() == 1) {
            code = key->text().at(0).unicode();
        }
        int mapped = 0;
        switch (code) {
        case 0x08: case 0x7F: mapped = Qt::Key_Backspace; break;
        case 0xF700: mapped = Qt::Key_Up; break;
        case 0xF701: mapped = Qt::Key_Down; break;
        case 0xF702: mapped = Qt::Key_Left; break;
        case 0xF703: mapped = Qt::Key_Right; break;
        case 0xF728: mapped = Qt::Key_Delete; break;
        case 0xF729: mapped = Qt::Key_Home; break;
        case 0xF72B: mapped = Qt::Key_End; break;
        case 0xF72C: mapped = Qt::Key_PageUp; break;
        case 0xF72D: mapped = Qt::Key_PageDown; break;
        // Esc as its character, and F1-F12 as AppKit's (0xF704...): an F-key
        // from a Mac's keyboard or Ulanzi Studio did nothing on the page and
        // was typed into a text field (Christoph Steinert DM5HF, build 181).
        case 0x1B: mapped = Qt::Key_Escape; break;
        default:
            if (code >= 0xF704 && code <= 0xF70F) {
                mapped = Qt::Key_F1 + (code - 0xF704);
                break;
            }
            return false;
        }
        QKeyEvent sent(event->type(), mapped, key->modifiers(), QString(), key->isAutoRepeat());
        QCoreApplication::sendEvent(receiver, &sent);
        return true;
    }
};

// Press and hold a text field on a Mac (0.6 s, the pointer still): Apple's
// text box, for a Mac where typed keys do not reach the field. A drag
// (selecting text) does not open it, nor does a double click (it did for
// Pentti Pärnänen OH6PP, build 140: the second click's release did not
// always reach the field, so the timer ran on): any release anywhere, and a
// double click, stop it, and a press soon after a release arms nothing.
void offerMacTextEntry(QObject* obj);
// The Mac's lost key routing repaired at once (roadmap 122; Christoph
// Steinert DM5HF's Mac, builds 197 and 199: the Ulanzi D100 and the
// keyboard's Space dead some of the time, macOS beeping at each key; Pentti
// Pärnänen OH6PP's MacBook, build 146). The app's window not the key window,
// or no first responder: UIKit hands the keys to no one. Repaired before only
// when a text field took focus; now also when the app comes to the front and
// on any press on its window, at most once a second, each repair logged
// with the routing before and after.
void repairMacKeyRouting(const char* why)
{
    static QElapsedTimer last;
    if (last.isValid() && last.elapsed() < 1000) {
        return;
    }
    last.start();
    if (!macKeyRoutingLost()) {
        return;
    }
    QWindow* window = QGuiApplication::focusWindow();
    if (!window && !QGuiApplication::topLevelWindows().isEmpty()) {
        window = QGuiApplication::topLevelWindows().constFirst();
    }
    qCInfo(lcMobile).noquote() << "keyboard: no key routing on the Mac (" << why << "):" << macKeyRouting()
                               << "- activating the window";
    if (window) {
        window->requestActivate();
    }
    QTimer::singleShot(0, qApp, [] { qCInfo(lcMobile).noquote() << "keyboard: key routing now:" << macKeyRouting(); });
}

class MacRoutingOnPress : public QObject {
public:
    explicit MacRoutingOnPress(QObject* parent) : QObject(parent) {}
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if ((event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin)
            && receiver->isWindowType()) {
            repairMacKeyRouting("a press");
        }
        return false;
    }
};

class MacTextHold : public QObject {
public:
    explicit MacTextHold(QObject* parent) : QObject(parent)
    {
        m_timer.setSingleShot(true);
        m_timer.setInterval(600);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            if (m_field) {
                offerMacTextEntry(m_field);
            }
        });
    }
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::TouchBegin:
            if ((receiver->inherits("QQuickTextInput") || receiver->inherits("QQuickTextEdit"))
                && !(m_released.isValid()
                     && m_released.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval())) {
                m_field = receiver;
                m_pressedAt = static_cast<QPointerEvent*>(event)->points().value(0).globalPosition();
                m_timer.start();
            }
            break;
        case QEvent::MouseButtonDblClick:
            m_timer.stop();
            m_field = nullptr;
            break;
        case QEvent::MouseMove:
        case QEvent::TouchUpdate:
            if (receiver == m_field && m_timer.isActive()) {
                const QPointF at = static_cast<QPointerEvent*>(event)->points().value(0).globalPosition();
                if ((at - m_pressedAt).manhattanLength() > 12) {
                    m_timer.stop();
                }
            }
            break;
        case QEvent::MouseButtonRelease:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel:
        case QEvent::UngrabMouse:
            m_timer.stop();
            m_field = nullptr;
            if (event->type() != QEvent::UngrabMouse) {
                m_released.start();
            }
            break;
        default:
            break;
        }
        return false;
    }

private:
    QElapsedTimer m_released;
    QTimer m_timer;
    QPointer<QObject> m_field;
    QPointF m_pressedAt;
};

// Puts text into a Qt text field as typing does: the old text selected and
// replaced key by key (validators and textEdited see a user's edit). No
// Return: in the Log tab's callsign field it logged the contact at once
// (Pentti Pärnänen OH6PP, build 139: half-typed calls in the log), and in the
// CW text field it would send; the field's own button does that. The focus
// leaving afterwards gives editingFinished.
void typeIntoField(QQuickItem* field, const QString& text)
{
    const auto send = [field](int key, const QString& keyText) {
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, keyText);
        QCoreApplication::sendEvent(field, &press);
        QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, keyText);
        QCoreApplication::sendEvent(field, &release);
    };
    QMetaObject::invokeMethod(field, "selectAll");
    send(Qt::Key_Backspace, QString());
    for (const QChar ch : text) {
        send(ch.toUpper().unicode(), QString(ch));
    }
}

// Apple's text box for a Mac where typed keys do not reach Qt (build 108, a
// MacBook then). Since keys do reach the fields (MacTextKeys; build 139 on
// macOS 27, the same MacBook typed straight into the field) it opens only
// when a field is pressed and held (MacTextHold), not on every focus: a
// click that landed on the field's text opened it, a click beside it typed
// directly, and testers could not tell why. Once per press: the field lets
// go of focus afterwards.
void offerMacTextEntry(QObject* obj)
{
    static bool open = false;
    static QElapsedTimer openedAt;
    static QPointer<QObject> lastField;
    static QElapsedTimer closedAt;
    // A box that never showed must not block the rest for good.
    if (open && openedAt.elapsed() < 30000) {
        return;
    }
    auto* field = qobject_cast<QQuickItem*>(obj);
    if (!field || field->property("readOnly").toBool()) {
        return;
    }
    if (field == lastField && closedAt.isValid() && closedAt.elapsed() < 1500) {
        return;
    }
    open = true;
    openedAt.start();
    qCInfo(lcMobile).noquote() << "keyboard: key routing:" << macKeyRouting();
    QString title = field->property("placeholderText").toString();
    if (title.isEmpty()) {
        title = MobileEngine::tr("Text");
    }
    const bool secret = field->property("echoMode").toInt() != 0;  // TextInput.Normal is 0
    const QPointer<QQuickItem> guard(field);
    QTimer::singleShot(0, qApp, [guard, title, secret] {
        if (!guard) {
            open = false;
            return;
        }
        showMacTextEntry(title, MobileEngine::tr("Type here; Return puts the text in the field."),
                         guard->property("text").toString(), secret, MobileEngine::tr("OK"),
                         MobileEngine::tr("Cancel"), [guard](bool ok, const QString& typed) {
                             open = false;
                             lastField = guard.data();
                             closedAt.start();
                             qCInfo(lcMobile).noquote() << "keyboard: text box" << (ok ? "OK," : "cancelled,")
                                                        << typed.size() << "characters";
                             if (!guard) {
                                 return;
                             }
                             if (ok) {
                                 typeIntoField(guard, typed);
                             }
                             guard->setFocus(false);
                         });
    });
}
}  // namespace

#ifdef Q_OS_ANDROID
namespace {
// Qt's lists of audio devices, read on the audio calls' thread and waited
// for a moment only (roadmap 221). Qt reads them from Android when it is
// asked, on the asking thread, and that question stands with the rest while
// Android's audio service is slow (a headset with a music link switched
// off stopped the app for 15 s; the device change is told on the GUI
// thread at that very moment). The lists as last read when it does not
// answer.
struct AndroidAudioDevices {
    QList<QAudioDevice> outputs;
    QList<QAudioDevice> inputs;
    QAudioDevice defaultOutput;
    QAudioDevice defaultInput;
};

AndroidAudioDevices androidAudioDevices()
{
    static QMutex mutex;
    static AndroidAudioDevices known;
    if (!androidAudioBusy()) {
        auto read = std::make_shared<AndroidAudioDevices>();
        if (runAndroidAudioCall([read] {
                read->outputs = QMediaDevices::audioOutputs();
                read->inputs = QMediaDevices::audioInputs();
                read->defaultOutput = QMediaDevices::defaultAudioOutput();
                read->defaultInput = QMediaDevices::defaultAudioInput();
            }, 150)) {
            QMutexLocker lock(&mutex);
            known = *read;
        }
    }
    QMutexLocker lock(&mutex);
    return known;
}
} // namespace
#endif

QVariantMap MobileEngine::itemSays(QQuickItem* item) const
{
    QVariantMap says{{QStringLiteral("file"), QString()}, {QStringLiteral("name"), QString()}, {QStringLiteral("description"), QString()}};
    if (!item) {
        return says;
    }
    if (const QQmlContext* context = QQmlEngine::contextForObject(item)) {
        says[QStringLiteral("file")] = QFileInfo(context->baseUrl().path()).completeBaseName();
    }
    if (QAccessibleInterface* reader = QAccessible::queryAccessibleInterface(item)) {
        says[QStringLiteral("name")] = reader->text(QAccessible::Name);
        says[QStringLiteral("description")] = reader->text(QAccessible::Description);
    }
    return says;
}

QQuickItem* MobileEngine::itemAt(QQuickItem* item, qreal x, qreal y) const
{
    QQuickWindow* window = item ? item->window() : nullptr;
    return window ? TextFocusRelease::deepestAt(window->contentItem(), QPointF(x, y)) : nullptr;
}

MobileEngine::MobileEngine(QObject* parent)
    : MobileEngine(nullptr, parent)
{
}

MobileEngine::MobileEngine(MobileEngine* first, QObject* parent)
    : QObject(parent)
    , m_first(first)
{
    Q_ASSERT(first || !s_instance);
    if (!first) {
        s_instance = this;
    }
    m_bandPlan.loadPlans();
    connect(this, &MobileEngine::radeChanged, this, &MobileEngine::bandPlanRegionChanged);
    connect(this, &MobileEngine::radeChanged, this, &MobileEngine::radeStatusChanged);
    // Roadmap 458: the crossfader's volumes at most every kCrossfadeStepMs.
    m_crossfadeTimer.setSingleShot(true);
    connect(&m_crossfadeTimer, &QTimer::timeout, this, &MobileEngine::crossfadeTick);
    // Roadmap 328: the heard calls follow the decoders' text, coalesced.
    connect(this, &MobileEngine::cwDecoderChanged, this, &MobileEngine::queueCallsRefresh);
    connect(this, &MobileEngine::rttyDecoderChanged, this, &MobileEngine::queueCallsRefresh);
    // Roadmap 334: the contest exchange's {NR} follows the serial number.
    connect(this, &MobileEngine::cwSerialChanged, this, &MobileEngine::contestChanged);
    // The slice ids for the chips' and markers' Repeaters: renewed only when
    // the set or its order changes (2026-12-07: every Ulanzi Dial step on
    // Linux made the chips again through slicesChanged, ~0.1 s each).
    connect(this, &MobileEngine::slicesChanged, this, [this] {
        QVariantList ids;
        for (const QVariant& v : slices()) {
            ids.append(v.toMap().value(QStringLiteral("id")));
        }
        if (ids != m_sliceIds) {
            m_sliceIds = ids;
            emit sliceIdsChanged();
        }
        // Roadmap 269: the pans' order for their views.
        updatePanIds();
        // Roadmap 342: whether the transmit slice is in DIGU / DIGL.
        bool digital = false;
        for (SliceModel* s : m_session.radioModel().slices()) {
            if (s && s->isTxSlice() && (s->mode() == QLatin1String("DIGU") || s->mode() == QLatin1String("DIGL"))) {
                digital = true;
            }
        }
        if (digital != m_txSliceInDigu) {
            m_txSliceInDigu = digital;
            emit txSliceInDiguChanged();
        }
    });
    if (!bandPlan().isEmpty()) {
        m_bandPlan.setActivePlan(bandPlan());
    }
    RadioModel& rm = m_session.radioModel();
    m_session.setSessionId(1);

    // AudioEngine reads AppSettings in its constructor; main() loads them first.
    m_audioThread = new QThread(this);
    m_audioThread->setObjectName(QStringLiteral("AudioEngine"));
    // Roadmap 492 (Vesa OH6HPS): the iPad app on a Mac reads its microphone
    // in push mode, as the Mac build does: Qt's pull mode delivered about 72 %
    // of the microphone's rate there, less the busier the app (an iPhone or
    // iPad gives its full rate).
    AudioEngine::setPushCapture(runningOnMac());
    m_audio = new AudioEngine;
    m_audio->moveToThread(m_audioThread);
    // DFNR comes on on the audio thread once its model is loaded (381).
    connect(m_audio, &AudioEngine::dfnrEnabledChanged, this, &MobileEngine::dspChanged, Qt::QueuedConnection);
    connect(m_audio, &AudioEngine::txClipRecorded, this, &MobileEngine::onVoiceClipRecorded);
    m_speechTimer.setSingleShot(true);
    connect(&m_speechTimer, &QTimer::timeout, this, &MobileEngine::voiceInputStop);
    connect(m_audio, &AudioEngine::txClipFinished, this, &MobileEngine::onVoiceClipFinished);
    connect(m_audio, &AudioEngine::essbRecorded, this, &MobileEngine::onEssbRecorded);
    connect(m_audio, &AudioEngine::essbReplayFinished, this, &MobileEngine::onEssbReplayFinished);
    connect(m_audio, &AudioEngine::localPlaybackFinished, this, &MobileEngine::onEssbLocalPlaybackFinished);
    // Receive that could not be opened is tried again: once after 5 s, then
    // at twice the wait each time up to once a minute, and at once (with the
    // audio engine's own few seconds of tries) when the app comes to the
    // front (roadmap 181 b, 201). Roadmap 357 (Mikko Lahti's OnePlus,
    // beta 140): a 5 s timer that each time began the engine's seven tries
    // in 3 s opened a broken route 1.4 times a second for minutes.
    m_rxRetryTimer.setSingleShot(true);
    connect(&m_rxRetryTimer, &QTimer::timeout, this, [this] { retryReceiveOpen(nullptr); });
    connect(m_audio, &AudioEngine::rxOpenFailed, this, [this] {
        if (!m_connected || m_rxRetryTimer.isActive()) {
            return;
        }
        if (m_rxRetryMs == 0) {
            m_rxRetryMs = 5000;
            qCWarning(lcMobile) << "receive could not be opened: tried again in 5 s, then less often (up to a minute apart), and when the app comes to the front";
        } else {
            m_rxRetryMs = qMin(m_rxRetryMs * 2, 60000);
        }
        m_rxRetryTimer.start(m_rxRetryMs);
    });
    connect(m_audio, &AudioEngine::rxStarted, this, [this] {
        if (m_rxRetryMs != 0) {
            m_rxRetryTimer.stop();
            m_rxRetryMs = 0;
            qCInfo(lcMobile) << "receive opened again";
        }
    });
    // The meter choices offer SNR while RADE runs: a choice of it comes
    // back with RADE (only the start and end, not every SNR report).
    connect(this, &MobileEngine::radeChanged, this, [this] {
        if (radeActive() != m_radeMetersShown) {
            m_radeMetersShown = radeActive();
            emit meterSelectionChanged();
        }
    });
    m_repeatTimer.setSingleShot(true);
    connect(&m_repeatTimer, &QTimer::timeout, this, &MobileEngine::fireMacroRepeat);
    m_repeatUnkeyFallback.setSingleShot(true);
    m_repeatUnkeyFallback.setInterval(5000);
    connect(&m_repeatUnkeyFallback, &QTimer::timeout, this, [this] {
        if (m_repeatAwaitUnkey) {
            m_repeatAwaitUnkey = false;
            qCInfo(lcMobile) << "macro repeat: no unkey reported 5 s after the CW text left the queue; the gap starts now";
            scheduleMacroRepeat();
        }
    });
    setupDxCluster();
    setupFreeDv();
    setupAgcAuto();
    setupMidi();
    if (!m_first) {
        setupUlanzi();
        setupFlexControl();
        setupPttKey();
        setupPttButton();
        setupWatch();
        setupKeyMap();
        setupDocumentPicker();
        setupSpotAlerts();
    }
    setupSpotFeeds();
    // Roadmap 134: the spot rows left the View tab for a Spots tab; a pinned
    // View brings the Spots tab beside it once, so a tablet's pinned panel
    // keeps showing them.
    if (AppSettings::instance().value(QStringLiteral("MobileSpotsTabMigrated")).toString() != QLatin1String("True")) {
        QStringList pinned = pinnedSections();
        if (pinned.contains(QStringLiteral("View")) && !pinned.contains(QStringLiteral("Spots"))) {
            pinned.insert(pinned.indexOf(QStringLiteral("View")) + 1, QStringLiteral("Spots"));
            AppSettings::instance().setValue(QStringLiteral("MobilePinnedSections"), pinned.join(QLatin1Char(',')));
            qCInfo(lcMobile).noquote() << "pinned sections: Spots beside View (the spots moved to a tab of their own)";
        }
        AppSettings::instance().setValue(QStringLiteral("MobileSpotsTabMigrated"), QStringLiteral("True"));
        AppSettings::instance().save();
    }
    applyColorScheme();
    // Auto follows the device switching its appearance (125).
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme scheme) {
        if (theme() == QLatin1String("auto")) {
            qCInfo(lcMobile).noquote() << "theme auto: the device is" << (scheme == Qt::ColorScheme::Light ? "light" : "dark");
            emit themeChanged();
        }
    });
    // Android: keys and push-to-talk broadcasts the app does not use, in the
    // log (roadmap 119); nothing elsewhere.
    if (!m_first) {
        startKeyLog();
    }
    // Network changes in the log (Wi-Fi <-> mobile data, offline): a remote
    // session that drops can then be told apart from the network switching
    // under it.
    if (QNetworkInformation::loadDefaultBackend()) {
        QNetworkInformation* net = QNetworkInformation::instance();
        auto describe = [net] {
            return QStringLiteral("%1, %2%3")
                .arg(QString::fromLatin1(QMetaEnum::fromType<QNetworkInformation::TransportMedium>()
                                             .valueToKey(int(net->transportMedium()))),
                     QString::fromLatin1(QMetaEnum::fromType<QNetworkInformation::Reachability>()
                                             .valueToKey(int(net->reachability()))),
                     net->isMetered() ? QStringLiteral(", metered") : QString());
        };
        qCInfo(lcMobile).noquote() << "network:" << describe() << "(" << net->backendName() << ")";
        // Roadmap 307: waiting logbook QSOs tried again a moment after the
        // network changes (a VPN or Wi-Fi coming up reaches the logbook).
        connect(net, &QNetworkInformation::transportMediumChanged, this, [this, describe] {
            qCInfo(lcMobile).noquote() << "network changed:" << describe();
            QTimer::singleShot(5000, this, [this] { retryWaitingQsos("the network changed"); });
        });
        connect(net, &QNetworkInformation::reachabilityChanged, this, [this, describe] {
            qCInfo(lcMobile).noquote() << "network changed:" << describe();
            QTimer::singleShot(5000, this, [this] { retryWaitingQsos("the network changed"); });
        });
    } else {
        qCInfo(lcMobile) << "network: no information backend on this platform";
    }
    // The final limiter (-1 dBFS) on unless chosen otherwise: the device
    // microphone's gain can boost up to +30 dB.
    if (!AppSettings::instance().contains(QStringLiteral("ClientFinalLimiterTxEnabled"))) {
        if (ClientFinalLimiter* limiter = m_audio->clientFinalLimiterTx()) {
            limiter->setEnabled(true);
            m_audio->saveClientFinalLimiterSettings();
            AppSettings::instance().save();
        }
    }
    // Roadmap 368: the usage summary counts a minute at a time while On.
    m_usageTimer.setInterval(60000);
    connect(&m_usageTimer, &QTimer::timeout, this, [this] { noteUsageMinute(); });
    if (usageOn() && !m_first) {
        addUsage(QStringLiteral("starts"));
        AppSettings::instance().save();
        m_usageTimer.start();
    }
    m_txChainSaveTimer.setSingleShot(true);
    m_txChainSaveTimer.setInterval(1000);
    connect(&m_txChainSaveTimer, &QTimer::timeout, this, [this] {
        m_audio->saveClientGateSettings();
        m_audio->saveClientCompSettings();
        m_audio->saveClientEqSettings();
        m_audio->saveClientDeEssSettings();
        m_audio->saveClientTubeSettings();
        m_audio->saveClientPuduSettings();
        m_audio->saveClientReverbSettings();
        m_audio->saveClientDelaySettings();
        AppSettings::instance().save();
    });
    // This device's microphone: the radio's MIC meter only sees its own
    // jacks, so the level is measured from what is sent (as AetherSDR's
    // P/CW applet), with VU ballistics: fast attack, ~20 dB/s decay.
    connect(m_audio, &AudioEngine::pcMicLevelChanged, this, [this](float peakDb, float avgDb) {
        if (!m_connected || m_session.radioModel().transmitModel().micSelection() != kDeviceMicSelection) {
            return;
        }
        constexpr double kDecayPerUpdate = 1.0;
        m_micLevelDbfs = avgDb > m_micLevelDbfs ? avgDb : std::max<double>(avgDb, m_micLevelDbfs - kDecayPerUpdate);
        m_micPeakDbfs = peakDb > m_micPeakDbfs ? peakDb
                                               : std::max(m_micLevelDbfs, m_micPeakDbfs - kDecayPerUpdate / 2);
        noteTxMeters();
    });
    // Receive audio: the chosen buffer, and a line in the log whenever the
    // playback buffer ran dry in the last 10 s (with what the link did), so
    // stutter can be told apart: late packets or too short a buffer.
    QTimer::singleShot(0, this, [this] { applyAudioBuffer(); });
    setAudioOutputMode(audioOutput());
    applyAudioOutputDevice();
#ifdef Q_OS_ANDROID
    m_headsetLinkTimer.setInterval(250);
    connect(&m_headsetLinkTimer, &QTimer::timeout, this, [this] {
        if (!m_connected || !m_audio || audioOutput() != QLatin1String("Auto")) {
            m_headsetLinkTimer.stop();
            return;
        }
        const qint64 linkUpMs = QJniObject::callStaticMethod<jlong>("fi/oh6oksa/oksasdr/Platform", "scoUpAt");
        const qint64 rxOpenedMs = m_audio->rxStartedAtMs();
        const bool timedOut = ++m_headsetLinkTicks >= 16;
        if (linkUpMs == 0 && !timedOut) {
            return;
        }
        m_headsetLinkTimer.stop();
        if (linkUpMs > 1 && rxOpenedMs > linkUpMs) {
            return;  // receive opened on the link
        }
        if (linkUpMs == 0 && !headsetIsAndroidsRoute()) {
            return;  // no headset (or Android's audio service does not answer now)
        }
        if (linkUpMs == 1) {
            return;  // the link was up before
        }
        qCInfo(lcMobile).noquote() << (linkUpMs > 0
            ? QStringLiteral("headset hands-free link up %1 ms after receive opened: receive opened again on it")
                  .arg(linkUpMs - rxOpenedMs)
            : QStringLiteral("no hands-free link state from Android in 4 s with the headset as the route: receive opened again"));
        reopenRxOnHeadsetLink(linkUpMs);
    });
    m_headsetKeeper.setInterval(500);
    connect(&m_headsetKeeper, &QTimer::timeout, this, &MobileEngine::headsetKeeperTick);
    if (!m_first) {
        m_headsetKeeper.start();
    }
    // A USB-C or wired headset plugged in or out: receive opens again on
    // Qt's new default output (Auto, Bluetooth media; Speaker stays on the
    // speaker). The microphone opens on the default input at each PTT.
    // Bluetooth comings and goings are the hands-free watch's, above.
    const auto wired = [](const QAudioDevice& device) {
        const QString d = device.description();
        return d == QLatin1String("USB headset") || d == QLatin1String("USB device")
            || d == QLatin1String("Wired headset") || d == QLatin1String("Wired headphones");
    };
    {
        const QAudioDevice atStart = androidAudioDevices().defaultOutput;
        m_defaultOutputId = atStart.id();
        m_defaultOutputWired = wired(atStart);
    }
    connect(new QMediaDevices(this), &QMediaDevices::audioOutputsChanged, this, [this, wired] {
        if (androidAudioBusy()) {
            return;   // Android's audio service does not answer now: nothing is known
        }
        // Bluetooth media follows the headset's music device as it comes and
        // goes (roadmap 219): the speaker while it is away, the headset again
        // when it is back. Nothing happens while the device stays the same.
        if (m_connected && audioOutput() == QLatin1String("Bluetooth")) {
            applyAudioOutputDevice();
        }
        const QAudioDevice now = androidAudioDevices().defaultOutput;
        const bool wasWired = std::exchange(m_defaultOutputWired, wired(now));
        if (std::exchange(m_defaultOutputId, now.id()) == now.id() || !(wasWired || m_defaultOutputWired)) {
            return;
        }
        qCInfo(lcMobile).noquote() << "default audio output now" << now.description();
        if (m_connected && m_audio && audioOutput() != QLatin1String("Speaker")) {
            QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
        }
    });
    // The microphone, the same (roadmap 216). It stays open the whole time
    // now and a stream stays on the device it opened on, so with a USB-C or
    // wired headset plugged in or out the open microphone is moved to Qt's
    // new default input (Auto; the other choices name the device's own).
    // Until then it opened afresh at each PTT. Receive opens again if the
    // move left it stopped. A Bluetooth headset's microphone comes and goes
    // with its route (headsetKeeperTick).
    {
        const QAudioDevice atStart = androidAudioDevices().defaultInput;
        m_defaultInputId = atStart.id();
        m_defaultInputWired = wired(atStart);
    }
    connect(new QMediaDevices(this), &QMediaDevices::audioInputsChanged, this, [this, wired] {
        if (androidAudioBusy()) {
            return;   // Android's audio service does not answer now: nothing is known
        }
        const QAudioDevice now = androidAudioDevices().defaultInput;
        const bool wasWired = std::exchange(m_defaultInputWired, wired(now));
        if (std::exchange(m_defaultInputId, now.id()) == now.id() || !(wasWired || m_defaultInputWired)) {
            return;
        }
        qCInfo(lcMobile).noquote() << "default microphone now" << now.description();
        if (m_connected && m_audio) {
            QMetaObject::invokeMethod(m_audio, [audio = m_audio] {
                if (audio->reseatTxOnDefaultInput()) {
                    audio->restartRxSoon();
                }
            }, Qt::QueuedConnection);
        }
    });
#endif
    // The speaker and microphone lists in Radio Setup › Audio (roadmap 91 e).
    {
        auto* devices = new QMediaDevices(this);
        connect(devices, &QMediaDevices::audioInputsChanged, this, &MobileEngine::audioDevicesChanged);
        connect(devices, &QMediaDevices::audioOutputsChanged, this, &MobileEngine::audioDevicesChanged);
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
        // Roadmap 339: Linux opens a stream on a named device, and PipeWire
        // keeps it there (target.object, node.dont-reconnect), so a speaker
        // made the default after the start stayed silent. With no device
        // chosen in Setup › Audio (System default) the sound and the
        // microphone move to the new default; a chosen device stays.
        auto lastOut = std::make_shared<QByteArray>(QMediaDevices::defaultAudioOutput().id());
        auto lastIn = std::make_shared<QByteArray>(QMediaDevices::defaultAudioInput().id());
        const auto follow = [this, lastOut, lastIn] {
            const QAudioDevice out = QMediaDevices::defaultAudioOutput();
            if (std::exchange(*lastOut, out.id()) != out.id()
                && AppSettings::instance().value(QStringLiteral("AudioOutputDeviceId")).toString().isEmpty()) {
                qCInfo(lcMobile).noquote() << "default audio output now" << out.description() << "(System default: the sound follows)";
                if (m_audio) {
                    QMetaObject::invokeMethod(m_audio, [audio = m_audio, out] {
                        audio->setOutputDevice(out, AudioDeviceSelection::Fallback);
                    }, Qt::QueuedConnection);
                }
            }
            const QAudioDevice in = QMediaDevices::defaultAudioInput();
            if (std::exchange(*lastIn, in.id()) != in.id()
                && AppSettings::instance().value(QStringLiteral("AudioInputDeviceId")).toString().isEmpty()) {
                qCInfo(lcMobile).noquote() << "default microphone now" << in.description() << "(System default: the microphone follows)";
                if (m_audio) {
                    QMetaObject::invokeMethod(m_audio, [audio = m_audio, in] {
                        audio->setInputDevice(in, AudioDeviceSelection::Fallback);
                    }, Qt::QueuedConnection);
                }
            }
        };
        // Either list's change looks at both defaults, at once and again a
        // moment later: the sound server's default sink and source changed
        // together reached Qt as one change, with the new output not yet
        // its default (seen: the microphone followed, the sound stayed).
        const auto followSoon = [this, follow] {
            follow();
            QTimer::singleShot(700, this, follow);
        };
        connect(devices, &QMediaDevices::audioOutputsChanged, this, followSoon);
        connect(devices, &QMediaDevices::audioInputsChanged, this, followSoon);
#endif
    }
    // Roadmap 313: the device bools, from the maps' own change signals.
    for (auto sig : {&MobileEngine::ampChanged, &MobileEngine::kpaChanged, &MobileEngine::kpa500Changed,
                     &MobileEngine::kat500Changed, &MobileEngine::pgxlChanged, &MobileEngine::tgxlChanged,
                     &MobileEngine::agChanged}) {
        connect(this, sig, this, &MobileEngine::updateDeviceFlags);
    }
    m_audioDiagTimer.setInterval(10000);
    connect(&m_audioDiagTimer, &QTimer::timeout, this, [this] {
        if (!m_connected || !m_audio) {
            return;
        }
        const quint64 underruns = m_audio->rxBufferUnderrunCount();
        RadioModel& model = m_session.radioModel();
        const int gapWindowMaxMs = model.takeAudioPacketGapWindowMaxMs();
        if (underruns > m_lastUnderruns && m_lastUnderruns > 0) {
            qCInfo(lcMobile).noquote()
                << QStringLiteral("audio underrun: %1 in 10 s, buffer %2 ms, queued %3 ms, "
                                  "packet gap max %4 ms (session %10 ms), jitter %5 ms, buffer mode %6, "
                                  "CPU %7 % (%8 % of one core), %9 frames/s")
                       .arg(underruns - m_lastUnderruns)
                       .arg(m_audio->rxBufferMs(), 0, 'f', 0)
                       .arg(m_audio->rxPlaybackQueuedMs())
                       .arg(gapWindowMaxMs)
                       .arg(model.audioPacketJitterMs())
                       .arg(audioBuffer())
                       .arg(qRound(m_cpuPercent))
                       .arg(qRound(m_cpuPercentOfCore))
                       .arg(m_uiFps)
                       .arg(model.audioPacketGapMaxMs());
        }
        m_lastUnderruns = underruns;
    });
    m_audioDiagTimer.start();
    // CPU (as the desktop's status bar) and frames drawn, every 2 s.
    m_perfClock.start();
    if (const auto cpu = SystemInfo::processCpuUsecs()) {
        m_lastCpuUsecs = *cpu;
    }
    m_perfTimer.setInterval(2000);
    connect(&m_perfTimer, &QTimer::timeout, this, [this] {
        const quint64 elapsedUs = static_cast<quint64>(m_perfClock.nsecsElapsed() / 1000);
        m_perfClock.restart();
        if (const auto cpu = SystemInfo::processCpuUsecs()) {
            m_cpuPercent = SystemInfo::processPercentOfCapacity(m_lastCpuUsecs, *cpu, elapsedUs, cpuCores());
            m_cpuPercentOfCore = elapsedUs > 0 && *cpu >= m_lastCpuUsecs
                ? 100.0 * double(*cpu - m_lastCpuUsecs) / double(elapsedUs) : 0.0;
            m_lastCpuUsecs = *cpu;
        }
        m_uiFps = elapsedUs > 0 ? qRound(m_framesThisPeriod.exchange(0) * 1e6 / double(elapsedUs)) : 0;
        m_memoryMB = processMemoryMB();
        sampleThreads(elapsedUs);
        emit performanceChanged();
        // Once a minute in the log while connected (30 samples of 2 s).
        static int samples = 0;
        if (m_connected && ++samples >= 30) {
            samples = 0;
            // Linux: what the memory is (roadmap 91 g, the ThinkPad's 0.4 to
            // 1.3 GB in 7 minutes): the app's own heap (anonymous), mapped
            // files and shared memory (a GPU driver's buffers among them).
            QString memoryParts;
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
            {
                QFile rollup(QStringLiteral("/proc/self/smaps_rollup"));
                if (rollup.open(QIODevice::ReadOnly)) {
                    qint64 anonKb = 0, fileKb = 0, shmemKb = 0;
                    for (const QByteArray& line : rollup.readAll().split('\n')) {
                        const QList<QByteArray> f = line.simplified().split(' ');
                        if (f.size() >= 2) {
                            if (f[0] == "Pss_Anon:") anonKb = f[1].toLongLong();
                            else if (f[0] == "Pss_File:") fileKb = f[1].toLongLong();
                            else if (f[0] == "Pss_Shmem:") shmemKb = f[1].toLongLong();
                        }
                    }
                    memoryParts = QStringLiteral(" (heap %1, files %2, shared %3 MB)")
                                      .arg(anonKb / 1024).arg(fileKb / 1024).arg(shmemKb / 1024);
                }
            }
#endif
            qCInfo(lcMobile).noquote()
                << QStringLiteral("performance: CPU %1 % of %2 cores (%3 % of one core), %4 frames/s, memory %5 MB%6%7")
                       .arg(qRound(m_cpuPercent)).arg(cpuCores())
                       .arg(qRound(m_cpuPercentOfCore)).arg(m_uiFps)
                       .arg(qRound(m_memoryMB))
                       .arg(memoryParts)
                       .arg(m_busyThreads.isEmpty() ? QString()
                                                    : QStringLiteral("; busiest threads: ") + m_busyThreads.join(QStringLiteral(", ")));
        }
    });
    m_perfTimer.start();
    // QSO log and callsign lookup: the log file, cty.dat for the country of
    // any call, and QRZ.com with the account the Log tab stores (password in
    // the platform's secure store; the engine keeps it for the session).
    // The file is read in a worker: a logbook of tens of thousands of
    // contacts no longer holds the start (worked-before marks follow when
    // it is in).
    if (m_first) {
        shareLogOf(m_first);
    } else {
        m_qsoLog = std::make_shared<QsoLog>(QsoLog::defaultPath(), false);
        readQsoLog();
        readPastLogs();  // roadmap 244
        m_qsoLog->setMirrorPath(QsoLog::defaultMirrorPath());
    }
#ifdef Q_OS_ANDROID
    // Android 9 and 10 write the shared Documents copy only with storage
    // permission; asked once, the copy is written when it is granted.
    if (!m_qsoLog->mirrorPath().isEmpty() && !m_qsoLog->mirrorOk() && QNativeInterface::QAndroidApplication::sdkVersion() < 30) {
        QtAndroidPrivate::requestPermission(QStringLiteral("android.permission.WRITE_EXTERNAL_STORAGE"))
            .then(this, [this](QtAndroidPrivate::PermissionResult result) {
                if (result == QtAndroidPrivate::Authorized) {
                    m_qsoLog->setMirrorPath(m_qsoLog->mirrorPath());
                    emit qsoLogChanged();
                }
            });
    }
#endif
    setupDigi();
    // Roadmap 274: the read-back logbooks keep each contact's parks from
    // now on; their files from before have none, so Wavelog and QRZ.com
    // are read whole once more (the shared ADIF file is read whole anyway).
    if (AppSettings::instance().value(QStringLiteral("MobileKnownParks")).toString() != QLatin1String("1")) {
        AppSettings::instance().setValue(QStringLiteral("MobileOnlineLogReadFrom"), QString());
        AppSettings::instance().setValue(QStringLiteral("MobileQrzLogReadId"), QString());
        AppSettings::instance().setValue(QStringLiteral("MobileKnownParks"), QStringLiteral("1"));
        AppSettings::instance().save();
        qCInfo(lcMobile) << "parks: the logbooks are read whole once, for their parks";
    }
    if (!m_first) {
        setupOnlineLog();
    }
    loadLastSlice();  // roadmap 242
    setupParkSpots();
    setupPreTune();
    setupRxRec();
#ifdef OKSASDR_LIVE_TRANSLATION
    setupTranslation();
#endif
    if (!m_first) {
        setupUpdateCheck();
    }
    // The own layouts (roadmap 113), written now when the app leaves the front.
    m_workspace = new MobileWorkspace(this);
    connect(qApp, &QGuiApplication::applicationStateChanged, m_workspace, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            m_workspace->flush();
        }
    });
    // Roadmap 423: a layout with its own meter style changes the meters as it
    // comes or goes (only when the style a meter shows really changes).
    connect(m_workspace, &MobileWorkspace::changed, this, [this] {
        const QString styles = meterStyleLeft() + QLatin1Char('|') + meterStyleRight();
        if (styles != m_shownMeterStyles) {
            m_shownMeterStyles = styles;
            emit displayLevelsChanged();
        }
    });
    if (!m_first) {
        setupQrzLog();
        setupLotw();
        setupLotwUsers();
        setupSharedAdif();
        setupLogger32();
    }
    setupAmp();
    setupKpa();
    setupElecraft();
    setupRotator();
    setup4o3a();
    m_cty = std::make_unique<CtyDatParser>();
    m_cty->loadFromResource(QStringLiteral(":/cty.dat"));
    {
        CallsignLookupService& lookup = CallsignLookupService::instance();
        lookup.setCtyParser(m_cty.get());
        if (!m_first && !QrzLookupSettings::username().isEmpty()) {
            lookup.savePassword(loadSecret(QStringLiteral("qrz_password")));
        }
        connect(&lookup, &CallsignLookupService::infoReady, this,
                [this](const CallsignInfo& info, bool) { applyCallInfo(info); });
        // A QSO still waiting for its lookup when the app closes is written
        // as it is, not lost.
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
            for (const QString& call : m_pendingQsos.keys()) {
                completePendingQso(call, {});
            }
        });
        connect(&lookup, &CallsignLookupService::lookupFailed, this, [this](const QString& call, const QString& message) {
            completePendingQso(call, {});
            if (call.compare(m_lookupCall, Qt::CaseInsensitive) == 0) {
                m_callLookup = {{QStringLiteral("call"), call}, {QStringLiteral("error"), message}};
                emit callLookupChanged();
            }
            if (call.compare(m_stationCall, Qt::CaseInsensitive) == 0) {
                m_stationInfo = {{QStringLiteral("call"), call}, {QStringLiteral("error"), message}};
                emit stationInfoChanged();
            }
        });
        // The sign-in check after Save: shown under the account fields.
        connect(&lookup, &CallsignLookupService::loginTestFinished, this, [this](bool ok, const QString& message) {
            // QRZ.com not answering is not a wrong password: the account is
            // saved either way, and lookups sign in again. "QRZ.com sign-in
            // failed: Socket operation timed out" read as the account not
            // saving (a tester, build 140, while QRZ.com timed out for the
            // user's phone too).
            static const QRegularExpression kNetwork(
                QStringLiteral("timed out|timeout|host|network|connection|ssl|unreachable|refused"),
                QRegularExpression::CaseInsensitiveOption);
            const bool unreachable = !ok && kNetwork.match(message).hasMatch();
            m_qrzStatusKind = ok ? QStringLiteral("ok") : unreachable ? QStringLiteral("unreachable") : QStringLiteral("failed");
            m_qrzStatus = ok ? (message.isEmpty() ? tr("Signed in to QRZ.com.")
                                                  : tr("Signed in to QRZ.com: %1").arg(message))
                          : unreachable
                              ? tr("Your QRZ.com account is saved, but QRZ.com did not answer (%1), so it could not be "
                                   "checked. Lookups will try again; press Save to check now.")
                                    .arg(message)
                              : tr("QRZ.com did not accept the sign-in: %1. Check the user name and password.").arg(message);
            qCInfo(lcMobile) << "QRZ.com sign-in" << (ok ? "ok" : "failed:") << (ok ? QString() : message);
            emit qrzChanged();
        });
        // A saved account is checked at start too, so the Log tab says
        // whether it still signs in (it said nothing after a restart).
        const QString user = QrzLookupSettings::username();
        const QString pass = user.isEmpty() ? QString() : loadSecret(QStringLiteral("qrz_password"));
        if (!pass.isEmpty() && !m_first) {
            m_qrzStatusKind = QStringLiteral("checking");
            m_qrzStatus = tr("Signing in to QRZ.com…");
            QTimer::singleShot(3000, this, [user, pass] { CallsignLookupService::instance().testLogin(user, pass); });
        }
    }

    // After a call, alarm or Siri: receive audio (and a microphone that was
    // open) could not reopen while iOS held the session (the RX sink's restart
    // failed), so start them again once the session is back.
    // Roadmap 290: while iOS has given the audio to another app, receive is
    // not reopened by the audio engine's stalled-output watchdog.
    // One handler each for the app: the first radio's engine passes it on (413 a).
    if (!m_first) {
        setAudioSessionReactivatedHandler([this] {
            audioSessionBack();
            if (m_peer) {
                m_peer->audioSessionBack();
            }
        });
        setAudioSessionHeldHandler([this](bool held) {
            audioSessionHeld(held);
            if (m_peer) {
                m_peer->audioSessionHeld(held);
            }
        });
    }
    startStreamThread(m_audioThread);
    if (audioPriority()) {
        applyAudioPriority();  // 384: the saved choice, on the audio thread
    }

    connect(&rm, &RadioModel::connectionStateChanged, this, &MobileEngine::onConnectionStateChanged);
    // Roadmap 496: the tuner's SWR as it is read in transmit, kept for
    // receive; a band change clears it.
    connect(this, &MobileEngine::tgxlChanged, this, &MobileEngine::sampleTunerSwr);
    connect(this, &MobileEngine::kat500Changed, this, &MobileEngine::sampleTunerSwr);
    connect(this, &MobileEngine::ampChanged, this, &MobileEngine::sampleTunerSwr);
    connect(this, &MobileEngine::kpaChanged, this, &MobileEngine::sampleTunerSwr);
    connect(this, &MobileEngine::frequencyChanged, this, &MobileEngine::sampleTunerSwr);
    connect(&rm, &RadioModel::profileLoadStarted, this, [this] { emit radioReshaping(); });
    connect(&rm, &RadioModel::profileLoadCompleted, this, [this] {
        emit radioReshaping();
        // 457: the core drops slice commands for kProfileLoadStateWriteHoldMs
        // after the radio accepts a load; the mend waits for its end.
        m_repeaterHoldUntilMs = QDateTime::currentMSecsSinceEpoch() + kProfileLoadStateWriteHoldMs + 300;
        scheduleRepeaterFix(int(kProfileLoadStateWriteHoldMs) + 300);
    });
    // Roadmap 462: the radio's microphone as the recordings' source follows
    // the microphone choice, the TX slice and the mode.
    connect(this, &MobileEngine::transmitStateChanged, this, &MobileEngine::essbRadioSourceChanged);
    connect(this, &MobileEngine::modeChanged, this, &MobileEngine::essbRadioSourceChanged);
    connect(this, &MobileEngine::slicesChanged, this, &MobileEngine::essbRadioSourceChanged);
    m_repeaterFixTimer.setSingleShot(true);
    connect(&m_repeaterFixTimer, &QTimer::timeout, this, &MobileEngine::fixRepeaterTxOffsets);
    // Roadmap 380: the radio's profile auto-save as it reports it.
    connect(&rm, &RadioModel::autoSaveChanged, this, [this](bool on) {
        qCInfo(lcMobile) << "profiles: the radio's auto-save" << (on ? "on" : "off");
        emit profilesChanged();
    });
    // The radio refused this app as a station (multiFLEX off with another on
    // it, or no station slot left): no retry, which only met the same refusal
    // again, and an answer saying what to do.
    // Roadmap 502 (Ian VK1HF, Ed's Aurora AU-510): the radio's own warnings
    // and errors on the screen, not only in the log. Ed's power slider kept
    // snapping back to 48 %: the radio had said "Untuned SWR above 3:1. ATU
    // power limited to 250W." on every band whose antenna was not matched.
    connect(&rm, &RadioModel::radioMessageReceived, this, [this](const QString& text, MessageSeverity severity) {
        if (severity == MessageSeverity::Info || text.trimmed().isEmpty()) {
            return;
        }
        setLastError(tr("The radio: %1").arg(text.trimmed()));
    });
    connect(&rm, &RadioModel::guiClientRegistrationFailed, this, [this](const QString& detail) {
        m_wanUserDisconnect = true;
        m_wanReconnectTimer.stop();
        m_registrationRefused = true;
        // Every station slot taken (multiFLEX on, the user's two phones on a
        // two-station radio): the iPad said multiFLEX was off and asked
        // nothing. The stations on the radio, from its client status, to
        // pick one to disconnect, then connect again.
        m_registrationFull = detail.contains(QLatin1String("maximum number"), Qt::CaseInsensitive);
        if (!m_wanActive && m_registrationFull) {
            RadioModel& r = m_session.radioModel();
            QVariantList clients;
            const quint32 ours = r.ourClientHandle();
            for (auto it = r.clientInfoMap().cbegin(); it != r.clientInfoMap().cend(); ++it) {
                if (it.key() != ours) {
                    // Its TX frequency too: two phones both named OksaSDR
                    // looked the same in the question.
                    clients << QVariantMap{{QStringLiteral("handle"), double(it.key())},
                                           {QStringLiteral("program"), it->program},
                                           {QStringLiteral("station"), it->station},
                                           {QStringLiteral("txMhz"), it->txFreqMhz}};
                }
            }
            qCInfo(lcMobile) << "station slots full:" << clients.size() << "station(s) on the radio: asking";
            // Asked once the refused connection has closed (connectionError).
            m_fullConflict = clients.isEmpty()
                                 ? QVariantMap{}
                                 : QVariantMap{{QStringLiteral("radio"), r.nickname().isEmpty() ? r.model() : r.nickname()},
                                               {QStringLiteral("clients"), clients},
                                               {QStringLiteral("target"), m_lastTarget}};
            return;
        }
        // Over SmartLink the radio's licence can allow two stations while
        // multiFLEX is off, so the question before connecting is not asked;
        // with SmartLink's list of the stations on the radio it is asked
        // once the refused connection is closed, when the app is idle again
        // (asked at once, the connection was still closing and nothing was
        // asked: the developer's phone, beta 77).
        if (m_wanActive) {
            m_pendingWanConflict = m_pendingWan.serial;
            if (m_connectionState == QLatin1String("idle")) {
                askWanStationConflict();
            }
        }
    });
    // On the radio's network, multiFLEX off with another station on the
    // radio: the engine waits before registering (the desktop asks with its
    // Connected stations dialog); left unanswered, the app sat connected with
    // nothing.
    connect(&rm, &RadioModel::multiFlexConflictDetected, this, [this] {
        RadioModel& r = m_session.radioModel();
        QVariantList clients;
        const quint32 ours = r.ourClientHandle();
        for (auto it = r.clientInfoMap().cbegin(); it != r.clientInfoMap().cend(); ++it) {
            if (it.key() != ours) {
                clients << QVariantMap{{QStringLiteral("handle"), double(it.key())},
                                       {QStringLiteral("program"), it->program},
                                       {QStringLiteral("station"), it->station}};
            }
        }
        qCInfo(lcMobile) << "multiFLEX off and" << clients.size() << "other station(s) on the radio: asking";
        openStationConflict(false, r.nickname().isEmpty() ? r.model() : r.nickname(), clients);
    });
    // A drop no one asked for: the last thing the link said, for the
    // session's end (roadmap 138).
    connect(&rm, &RadioModel::linkLost, this, [this](const QString& why) {
        qCWarning(lcMobile).noquote() << "link lost:" << why;
        m_lastLinkError = why;
        m_lastLinkErrorAge.start();
#ifdef Q_OS_ANDROID
        callLinkLossCheck();
        batteryLinkLost();
#endif
    });
    connect(&rm, &RadioModel::connectionError, this, [this](const QString& msg) {
        m_lastLinkError = msg;
        m_lastLinkErrorAge.start();
        // iOS refuses connections into the home network while the app has no
        // Local Network permission, and the socket only says the host is
        // unreachable (Larry Maleszewski, build 84: "Host unreachable" to
        // 192.168.1.125, no radio found either). Where the radio's address is
        // a home-network one, the error says where the permission is.
        // Compiled everywhere (so a Linux build checks it), shown on iOS only:
        // Android has no such permission.
#if defined(Q_OS_IOS)
        constexpr bool kLocalNetworkPermission = true;
#else
        constexpr bool kLocalNetworkPermission = false;
#endif
        QString text = msg;
        const QHostAddress radio(m_session.radioModel().targetRadioIp());
        const bool homeNetwork = radio.isPrivateUse() || radio.isLinkLocal();
        if (kLocalNetworkPermission && !m_wanActive && homeNetwork
            && (msg.contains(QLatin1String("unreachable"), Qt::CaseInsensitive)
                || msg.contains(QLatin1String("timed out"), Qt::CaseInsensitive)
                || msg.contains(QLatin1String("no route"), Qt::CaseInsensitive))) {
            text += QLatin1Char(' ')
                    + tr("If the radio is on this network, check that OksaSDR may use it: Settings › Privacy & "
                         "Security › Local Network › OksaSDR.");
        }
        if (m_registrationRefused) {
            m_registrationRefused = false;
            text = m_registrationFull
                       ? tr("All the radio's station slots are in use. Disconnect one of its stations, then "
                            "Connect again.")
                       : tr("The radio refused this app: it takes one station at a time (multiFLEX off) and "
                            "another is on it. Disconnect the other station, or turn multiFLEX on in SmartSDR's "
                            "Radio Setup, then Connect again.");
        }
        setLastError(text);
        m_linkNotice = text;
        if (m_connectionState == QLatin1String("connecting")) {
            setConnectionState(QStringLiteral("idle"));
        }
        if (!m_fullConflict.isEmpty()) {
            const QVariantMap c = m_fullConflict;
            m_fullConflict.clear();
            m_conflictLanTarget = c.value(QStringLiteral("target")).toString();
            openStationConflict(false, c.value(QStringLiteral("radio")).toString(),
                                c.value(QStringLiteral("clients")).toList(), true);
        }
    });
    connect(&rm, &RadioModel::backendRebuilt, this, [this] {
        stopTransmit(QStringLiteral("backend rebuilt"));
        wireRxAudio();
        wireTxPacketSink();
    });
    wireTransmit();
    // Losing the foreground (call, app switch, lock) must never leave the
    // transmitter keyed.
    // The 3D view on a weak GPU can hang the app (Android "isn't responding",
    // seen on a Unisoc T606 tablet) before the slow-frame check can act. A
    // mark is kept while the 3D view runs in front and cleared whenever the
    // app leaves it or quits; found at start, the app was killed with 3D on,
    // so it starts in 2D.
    if (spectrum3D() && AppSettings::instance().value(QStringLiteral("Mobile3DRunning"), 0).toInt() != 0) {
        qCWarning(lcMobile) << "3D view: the app stopped while it ran; starting with the 2D waterfall";
        setSpectrum3D(false);
        QTimer::singleShot(3000, this, [this] {
            setLastError(tr("The app stopped while the 3D view was on, so it starts with the 2D waterfall. "
                            "The 3D view can be turned on again in View."));
        });
    }
    update3DGuard();
    connect(this, &MobileEngine::displayLevelsChanged, this, &MobileEngine::update3DGuard);
    // Roadmap 522: the app closed during an SWR sweep puts the tune power
    // and the ATU memories back, as a Disconnect does.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_swpIndex >= 0) {
            swrSweepStop();
        }
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [] {
        AppSettings::instance().setValue(QStringLiteral("Mobile3DRunning"), 0);
        AppSettings::instance().save();
    });
    // The system's text size, at start and each time the app comes back (it
    // may have been changed in Settings meanwhile).
    m_systemTextScale = systemTextScale();
    qCInfo(lcMobile) << "system text size" << m_systemTextScale << "app text scale" << textScale();
    readBatteryUnrestricted();
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) return;
        readBatteryUnrestricted();
        if (!m_displayActive) {  // from the background: that comes next
            m_frontSince.start();
        }
        batteryNoticeInFront();
        const double v = systemTextScale();
        if (std::abs(v - m_systemTextScale) > 0.001) {
            m_systemTextScale = v;
            qCInfo(lcMobile) << "system text size now" << v << "app text scale" << textScale();
            emit textScaleChanged();
        }
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        // Nothing transmits while the app is away, but the amplifier's tune
        // carrier (ampTune): asked for that, bounded to 20 s, so the
        // amplifier's own screen can be opened to press its Tune.
        if (state != Qt::ApplicationActive) {
            // Roadmap 317: FT8 / FT4 by what the state means (ftxPresence);
            // what a hand holds (PTT, the key, tune) stops as before.
            const FtxPresence ftx = ftxPresence(state);
            if (ftx == FtxPresence::Moment) {
                digiPauseTx(QStringLiteral("the app is not in front"));
                if (!m_ftxMomentTimer.isActive()) {
                    m_ftxMomentTimer.start();
                }
            } else if (ftx == FtxPresence::Away) {
                m_ftxMomentTimer.stop();
                digiHalt();
            }
            if (!watchTalksWithoutMe()) {
                stopTransmit(QStringLiteral("application inactive"), true, true);
            }
            // Roadmap 242: the system may end the app in the background
            // without a disconnect (Ranjith's iPhone): the slice as it is
            // now is kept for the next start.
            if (m_connected && m_sliceNow.mhz > 0.0 && state != Qt::ApplicationInactive) {
                saveLastSlice(m_sliceNow);
            }
        }
        if (state == Qt::ApplicationActive) {
            m_ftxMomentTimer.stop();
        }
        update3DGuard();
        qCInfo(lcMobile) << "app state:" << state;
        // Roadmap 292 (Peter W2JV, build 233): back from the background the
        // discovery socket iOS took away heard nothing more; the radio left
        // On this network for good and the app went over SmartLink, which
        // from the same home network brought no spectrum. Listen anew.
        if (state == Qt::ApplicationSuspended || state == Qt::ApplicationHidden) {
            m_discoveryAway = true;
        } else if (state == Qt::ApplicationActive && m_discoveryAway) {
            m_discoveryAway = false;
            if (m_discovery) {
                qCInfo(lcMobile) << "discovery: listening again (back from the background)";
                m_discovery->refresh();
            }
        }
        if (state == Qt::ApplicationActive && m_rxRetryMs != 0) {
            retryReceiveOpen("the app came to the front");
        }
        // Nobody sees the display once the app is in the background: stop
        // feeding the spectrum, waterfall and 3D view (audio keeps playing).
        // iOS kills an app whose main thread is busy when it moves to the
        // background (scene-update watchdog, seen on testers' iPads), and it
        // saves power. Inactive is still on screen (a system prompt or Control
        // Center over it, an unfocused split-screen window): the display keeps
        // going there. A tester's iPhone Duo stayed inactive for minutes while
        // in use, and its display froze.
        const bool active = state == Qt::ApplicationActive;
        const bool onScreen = active || state == Qt::ApplicationInactive;
        // Back in front signed in but without the SmartLink server (it
        // drops in the background): reconnect, so the radio list is live.
        if (active && m_smartLink.isAuthenticated() && !m_smartLink.isConnected()) {
            qCInfo(lcMobile) << "SmartLink: reconnecting to the server (app in front)";
            m_smartLink.reconnect();
        }
        if (!active) {
            // stopTransmit released the paddles and PTT; GameController's
            // keys start from up when the app is back.
            m_sideDit = false;
            m_sideDah = false;
            m_spacePtt = false;
        }
#ifdef Q_OS_ANDROID
        // Android may report Inactive a moment after Suspended (the two came
        // in the wrong order, 1.1 (271) on a OnePlus Open): the app was away
        // and the display ran on. Only a window that shows resumes it.
        if (state == Qt::ApplicationInactive && !m_displayActive) {
            QTimer::singleShot(700, this, [this] {
                if (QGuiApplication::applicationState() == Qt::ApplicationInactive
                    && QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/Platform", "windowShown",
                           "(Landroid/content/Context;)Z", QNativeInterface::QAndroidApplication::context().object())) {
                    setDisplayActive(true);
                }
            });
            return;
        }
#endif
        setDisplayActive(onScreen);
    });
    connect(&rm, &RadioModel::sliceAdded, this, &MobileEngine::onSliceAdded);
    connect(&rm, &RadioModel::otherClientsChanged, this, [this](int, const QStringList&) { emit stationsChanged(); });
    // Calibration's end, as the desktop reads it: pll_done 0 while the radio
    // calibrates, then 1 with the new freq_error_ppb.
    connect(&rm, &RadioModel::statusReceived, this, [this](const QString& object, const QMap<QString, QString>& kvs) {
        if (object != QLatin1String("radio") || !kvs.contains(QStringLiteral("pll_done"))
            || (m_calState != QLatin1String("starting") && m_calState != QLatin1String("running"))) {
            return;
        }
        const QString done = kvs.value(QStringLiteral("pll_done"));
        if (done == QLatin1String("0")) {
            m_calRunningSeen = true;
            m_calState = QStringLiteral("running");
        } else if (done == QLatin1String("1") && m_calRunningSeen) {
            m_calState = QStringLiteral("done");
            m_calResult = kvs.value(QStringLiteral("freq_error_ppb"));
            qCInfo(lcMobile).noquote() << "calibration: done, freq_error_ppb" << m_calResult;
        }
    });
    // Transverter bands follow the radio's xvtr status (infoChanged) and the
    // connection.
    const auto refreshBands = [this] {
        const QStringList now = bands();
        if (now != m_lastBands) {
            m_lastBands = now;
            emit bandsChanged();
        }
    };
    connect(&rm, &RadioModel::infoChanged, this, refreshBands);
    // Roadmap 564: the names are kept by the radio's serial number, known a
    // moment after the connection.
    connect(&rm, &RadioModel::infoChanged, this, &MobileEngine::antennaNamesChanged);
    connect(&rm, &RadioModel::antennaAliasesChanged, this, &MobileEngine::antennaNamesChanged);
    connect(&rm, &RadioModel::antListChanged, this, &MobileEngine::antennaPortsChanged);
    connect(this, &MobileEngine::antennaChanged, this, &MobileEngine::antennaPortsChanged);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::antennaNamesChanged);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::antennaPortsChanged);
    // The Power meter's scale follows the radio's model and power limit.
    connect(&rm, &RadioModel::infoChanged, this, &MobileEngine::ratedPowerChanged);
    // The RF power's unit (W, or % on an Aurora) follows the model name, which
    // the info reply brings after the connect; the previous radio's stayed in
    // view until something else refreshed it (roadmap 406, Ian Gilchrist
    // VK1HF: "91 W" on his Aurora 510 after a FLEX, then "92 %").
    connect(&rm, &RadioModel::infoChanged, this, &MobileEngine::rfPowerUnitChanged);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::rfPowerUnitChanged);
    connect(&rm.transmitModel(), &TransmitModel::maxPowerLevelChanged, this, &MobileEngine::ratedPowerChanged);
    // The radio's name and model for its saved entry, as they arrive.
    connect(&rm, &RadioModel::infoChanged, this, &MobileEngine::noteSavedRadioName);
    connect(&rm, &RadioModel::infoChanged, this, &MobileEngine::noteHomeAddress);
    connect(this, &MobileEngine::connectionStateChanged, this, refreshBands);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::radioTitleChanged);  // 383
    connect(&rm, &RadioModel::sliceRemoved, this, [this](int id) {
        applyBeatCancel();
        m_sliceFt4.remove(id);  // a slice made later with this id starts afresh
    });
    connect(&rm, &RadioModel::sliceRemoved, this, [this](int id) {
        // The split's TX slice closed (here, another client or the radio):
        // transmit goes back to the RX slice; either side gone ends split.
        if (id == m_splitTxId || id == m_splitRxId) {
            if (id == m_splitTxId) {
                if (SliceModel* rx = m_session.radioModel().slice(m_splitRxId)) {
                    rx->setTxSlice(true);
                }
            }
            qCInfo(lcMobile) << "split off: slice" << id << "closed";
            m_splitRxId = m_splitTxId = -1;
            m_splitPending = false;
        }
        selectActiveSlice();
        closeEmptiedPanadapter(id);
        emit slicesChanged();
    });
    // A reconnect reuses the previous session's slice and pan objects
    // without sliceAdded/panadapterAdded; these are the signals it does send.
    connect(&rm, &RadioModel::slotOccupancyChanged, this, [this](int) {
        selectActiveSlice();
        emit slicesChanged();
    });
    connect(&rm, &RadioModel::panadapterReclaimed, this, [this](PanadapterModel*) { selectActiveSlice(); });
    // The radio's reason when its interlock refuses transmit (no TX slice,
    // TX antenna, band inhibit...), not just "did not accept".
    connect(&rm, &RadioModel::interlockNotificationRequested, this,
            [this](const QString& message, const QString& key, const QString&) {
        qCWarning(lcMobile).noquote() << "transmit refused:" << message << "(" + key + ")";
        m_lastInterlockMs = QDateTime::currentMSecsSinceEpoch();
        setLastError(message);
        haltAutoTransmit(message);
    });
    // Which slice transmits changes what PTT/TUNE can do.
    connect(this, &MobileEngine::slicesChanged, this, &MobileEngine::transmitStateChanged);
    connect(&rm, &RadioModel::callsignChanged, this, &MobileEngine::callsignChanged);
    connect(&rm, &RadioModel::networkQualityChanged, this, &MobileEngine::networkChanged);
    connect(&rm, &RadioModel::sliceCreateFailed, this, [this](int limit, const QString&) {
        RadioModel& model = m_session.radioModel();
        // The first slice refused on a pan the radio restored from an earlier
        // session (seen with free slices, and another client working at once):
        // close that pan and start on a fresh one, once per connection.
        if (model.slices().isEmpty() && !m_sliceRecoveryTried && !model.panadapters().isEmpty()) {
            m_sliceRecoveryTried = true;
            m_sliceRecoveryPending = true;
            const QList<PanadapterModel*> pans = model.panadapters();
            qCWarning(lcMobile) << "slice refused on the restored pan"
                                << (pans.isEmpty() ? QString() : pans.first()->panId())
                                << ": recreating the panadapter";
            for (PanadapterModel* pan : pans) {
                model.removePanadapter(pan->panId());
            }
            QTimer::singleShot(500, this, [this] { m_session.radioModel().createPanadapter(); });
            return;
        }
        // With no slice at all the app cannot tune: say why and what helps.
        if (model.slices().isEmpty()) {
            setLastError(tr("The radio did not give this app a slice. Its %1 slices may all be "
                            "in use by other programs (SmartSDR, another station): close one "
                            "there, then try again.").arg(limit));
        } else {
            setLastError(tr("The radio allows %1 slices.").arg(limit));
        }
    });
    // A panadapter refused (roadmap 127 b): at the start the app then has
    // nothing to show, so say why and what helps, as for a slice. The
    // user's Android phone showed only "allows 4" while his iPad held all
    // four (three empty ones left by closed slices).
    connect(&rm, &RadioModel::panadapterLimitReached, this, [this](int limit, const QString&) {
        if (m_session.radioModel().panadapters().isEmpty()) {
            setLastError(tr("The radio did not give this app a panadapter. Its %1 panadapters may all be "
                            "in use by other programs or your other devices (SmartSDR, another OksaSDR): "
                            "close one there, then connect again.").arg(limit));
        } else {
            setLastError(tr("The radio allows %1 panadapters, and all are in use (here or by other programs).").arg(limit));
        }
    });
    connect(&rm, &RadioModel::panadapterAdded, this, [this](PanadapterModel* pan) {
        sendPanDimensions(pan->panId());
        // RadioModel gives a new pan its defaults 200 ms after it is made
        // (1024 px, -130..-40 dBm), over what was sent here: sent again, so
        // every new pan streams at its view's width (roadmap 269 for several
        // views; roadmap 435: a phone's new pan streamed 1024 bins, not its
        // screen's 393, until something sent the width again).
        QTimer::singleShot(1200, this, [this, id = pan->panId()] {
            if (m_session.radioModel().panadapter(id)) {
                sendPanDimensions(id, true);
            }
        });
        // Not the one shown once the new slice has settled: narrow (92).
        QTimer::singleShot(2500, this, [this] {
            if (m_pan) {
                narrowHiddenPans(m_pan->panId());
            }
        });
        // A slice's "on another band than its panadapter" (roadmap 92) is
        // judged by the panadapter's middle too: the slice moves first and
        // the panadapter after it, so its band changing is news for the
        // slice chips and the FTx tab (the ThinkPad's L4: one slice tuned to
        // 80 m kept the warning once the panadapter had followed).
        connect(pan, &PanadapterModel::infoChanged, this,
                [this, pan, band = std::make_shared<QString>()](double centerMhz, double) {
                    const QString now = BandSettings::bandForFrequency(centerMhz);
                    if (now != *band) {
                        *band = now;
                        emit slicesChanged();
                    }
                });
        // Roadmap 269: a view of this pan not in focus follows its geometry
        // and RF gain (nothing listens while one view shows).
        const auto viewChanged = [this, id = pan->panId()] {
            emit panViewChanged(id);
            emit panViewsChanged();
        };
        connect(pan, &PanadapterModel::infoChanged, this, viewChanged);
        connect(pan, &PanadapterModel::rfGainChanged, this, viewChanged);
        connect(pan, &PanadapterModel::rfGainInfoChanged, this, viewChanged);
        // The panadapter asked for a slice going to another band (roadmap
        // 92): its slice, the radio's own or one made here.
        if (m_ownPanMove && m_ownPanMove->newPanId.isEmpty()) {
            m_ownPanMove->newPanId = pan->panId();
            QTimer::singleShot(1500, this, [this, gen = m_ownPanGeneration, panId = pan->panId()] {
                if (!m_ownPanMove || gen != m_ownPanGeneration || m_ownPanMove->arrived) {
                    return;
                }
                RadioModel& r = m_session.radioModel();
                for (SliceModel* s : r.slices()) {
                    if (s->panId() == panId) {
                        ownPanSliceArrived(s);
                        return;
                    }
                }
                qCInfo(lcMobile) << "own panadapter: the radio put no slice on" << panId << "- making one";
                r.addSliceOnPan(panId, m_ownPanMove->oldMhz);
            });
        }
        // The fresh pan of a slice recovery: put the slice on it.
        if (m_sliceRecoveryPending && m_session.radioModel().slices().isEmpty()) {
            m_sliceRecoveryPending = false;
            qCInfo(lcMobile) << "slice recovery: creating the slice on the new pan" << pan->panId();
            const QString panId = pan->panId();
            // Where the slice was when the session ended (on this radio, not
            // long ago): there again, its mode and filter after it.
            const bool back = lostSliceWanted();
            m_restoreLostSlice = back;
            m_restoreMadeSlice = back;
            const double mhz = m_lostSlice.mhz;
            // A FLEX may put a slice on the new pan itself (the FLEX-6500
            // and 6600M both did): then that one is put back where the slice
            // was, and no second one is made (Rich's radio had two).
            QTimer::singleShot(1200, this, [this, panId, back, mhz] {
                if (!m_session.radioModel().slices().isEmpty()) {
                    qCInfo(lcMobile) << "slice recovery: the radio put a slice on the new pan itself";
                    return;
                }
                if (back) {
                    m_session.radioModel().addSliceOnPan(panId, mhz);
                } else {
                    m_session.radioModel().addSliceOnPan(panId);
                }
            });
        }
        selectActiveSlice();
        emit slicesChanged();
    });
    connect(&rm, &RadioModel::panadapterRemoved, this, [this](const QString& panId) {
        // Roadmap 269: a pan id the radio may give again starts afresh.
        m_sentWidthByPan.remove(panId);
        m_narrowPans.remove(panId);
        m_lastSliceOnPan.remove(panId);
        selectActiveSlice();
        emit slicesChanged();
    });
    connect(&rm, &RadioModel::panDimensionsNeeded, this, [this](const QString& panId) { sendPanDimensions(panId, true); });
    m_panPreviewEndTimer.setSingleShot(true);
    m_panPreviewEndTimer.setInterval(kPanPreviewHoldMs + 20);
    // Back to the radio's centre (normally the same by now).
    connect(&m_panPreviewEndTimer, &QTimer::timeout, this, &MobileEngine::panGeometryChanged);
    m_centreSettleTimer.setSingleShot(true);
    m_centreSettleTimer.setInterval(kCentreSettleMs);
    connect(&m_centreSettleTimer, &QTimer::timeout, this, &MobileEngine::centreOnPassband);
    m_panMoveTimer.setSingleShot(true);
    m_panMoveTimer.setInterval(kPanMoveMs);
    connect(&m_panMoveTimer, &QTimer::timeout, this, [this] {
        if (m_pan && m_pendingPanCenterMhz > 0.0) {
            m_session.radioModel().requestPanCenter(m_pan->panId(), m_pendingPanCenterMhz);
        }
    });
    m_panPixelsTimer.setSingleShot(true);
    m_panPixelsTimer.setInterval(kPanPixelsSettleMs);
    connect(&m_panPixelsTimer, &QTimer::timeout, this, [this] {
        if (m_pan) {
            sendPanDimensions(m_pan->panId());
        }
    });
    // Roadmap 269: the widths of the views not in focus, settled as the
    // shown pan's (a layout settling passes through several sizes).
    m_panViewTimer.setSingleShot(true);
    m_panViewTimer.setInterval(kPanPixelsSettleMs);
    connect(&m_panViewTimer, &QTimer::timeout, this, &MobileEngine::sendPanViewWidths);

    connect(&rm, &RadioModel::panFeedSpectrumReady, this,
            [this](quint32 streamId, const QVector<float>& bins, qint64 emittedNs, const SpectrumDecodeScale&) {
        if (m_pan && m_pan->panStreamId() == streamId) {
            ++m_fftFramesSeen;
            feedAdaptiveFilter(bins, emittedNs);  // roadmap 382; nothing while Auto is off
            // Auto AGC-T's clear-spot check reads an average of the frames
            // (a single frame's noise peaks stand 15-20 dB over its median),
            // restarted when the pan moves or changes width.
            const double centre = m_pan->centerMhz();
            const double width = m_pan->bandwidthMhz();
            if (m_lastFftBins.size() != bins.size() || centre != m_lastFftCentre || width != m_lastFftWidth) {
                m_lastFftBins = bins;
                m_lastFftCentre = centre;
                m_lastFftWidth = width;
            } else {
                for (qsizetype i = 0; i < bins.size(); ++i) {
                    if (std::isfinite(bins.at(i))) {
                        m_lastFftBins[i] = 0.85f * m_lastFftBins.at(i) + 0.15f * bins.at(i);
                    }
                }
            }
            m_lastFftMs = QDateTime::currentMSecsSinceEpoch();
            updateFloorEstimate();
            const bool otherRadio = m_kiwiFftMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_kiwiFftMs < 3000;
            if (m_displayActive && !otherRadio) {
                emit spectrumFrame(bins);
                // Roadmap 319 a: the frame's clock. What waited for it (the
                // waterfall's rows, the 3D view's glide, the meters) is
                // drawn with this trace.
                FramePacer::instance()->flush();
            }
        } else if (!m_panViewWidths.isEmpty() && m_displayActive) {
            // Roadmap 269: a pan not in focus that a view of its own shows
            // (drawn with the focused pan's next frame, FramePacer).
            const QString panId = viewedPanForStream(streamId, false);
            if (!panId.isEmpty()) {
                emit panSpectrumFrame(panId, bins);
            }
        }
    });
    connect(&rm, &RadioModel::panFeedWaterfallRowReady, this,
            [this](quint32 streamId, const QVector<float>& bins, double lowMhz, double highMhz,
                   quint32, qint64, bool) {
        if (m_pan && m_pan->wfStreamId() == streamId) {
            ++m_wfRowsSeen;
            const bool kiwiRows = m_kiwiWfMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_kiwiWfMs < 3000;
            if (m_displayActive && !kiwiRows) {
                emit waterfallRow(bins, lowMhz, highMhz);
            }
        } else {
            m_otherWfStreamSeen = streamId;
            if (!m_panViewWidths.isEmpty() && m_displayActive) {
                const QString panId = viewedPanForStream(streamId, true);
                if (!panId.isEmpty()) {
                    emit panWaterfallRow(panId, bins, lowMhz, highMhz);
                }
            }
        }
    });
    connect(&rm.meterModel(), &MeterModel::sLevelChanged, this, [this](int sliceIndex, float dbm) {
        if (m_slice && m_slice->sliceId() == sliceIndex && sliceIndex != m_kiwiSliceId) {
            m_sMeterDbm = dbm;
            m_sMeterPending = true;
            FramePacer::instance()->requestTick();
        }
    });

    // Opus for remote audio: "Auto" compresses only over WAN (SmartLink),
    // where uncompressed PCM would not fit a mobile link. An explicit choice
    // is kept.
    if (AppSettings::instance().value(QStringLiteral("AudioCompression")).toString().isEmpty()) {
        AppSettings::instance().setValue(QStringLiteral("AudioCompression"), QStringLiteral("Auto"));
        AppSettings::instance().save();
    }
    connect(&m_radios, &RadioListModel::countChanged, this, &MobileEngine::lanRadiosChanged);
    wireSmartLink();
    wireCw();
    if (!m_first && paddleSideKeysAvailable()) {
        const QPointer<MobileEngine> self = this;
        startSideKeys([self](SideKey key, bool pressed) {
            if (self) {
                self->onSideKey(static_cast<int>(key), pressed);
            }
        });
    }
    // A text field with focus gets the keyboard to itself (GameController's
    // keyboard handler off), with a short record of what reached it. Once for
    // the window, by the first radio's engine (413 a).
    if (!m_first) {
        auto* diag = new KeyboardDiag(this);
        qApp->installEventFilter(diag);
        qApp->installEventFilter(new TextFocusRelease(this));
        qApp->installEventFilter(new PressMarks(this));
        qApp->installEventFilter(new OperatorPresence(this));
        // Qt's hide-the-keyboard gesture (iOS) gets no press that keeps the
        // text field: it is on the window only once Qt has put it there, so
        // it is looked for again each time the keyboard comes up.
#ifdef Q_OS_IOS
        // Roadmap 260: Qt's text tap recognizer let go after its pending
        // block (KeyboardGuard.h).
        qCInfo(lcMobile) << "keyboard: Qt's text tap recognizer disabled after its pending tap:"
                         << (deferTapRecognizerDisable() ? "yes" : "no (Qt's class or method not found, unchanged)");
        connect(QGuiApplication::inputMethod(), &QInputMethod::visibleChanged, this, [this] {
            if (QGuiApplication::inputMethod()->isVisible()) {
                guardKeyboard();
            }
        });
        // The window is there once the app is in front.
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) {
                watchRightClicks();
            }
        });
#endif
        qApp->installEventFilter(new AppleControlKeys(this));
        qCInfo(lcMobile) << "keyboard: iPad app on a Mac:" << (runningAsIosAppOnMac() ? "yes" : "no");
        if (runningAsIosAppOnMac()) {
            qApp->installEventFilter(new MacTextKeys(this));
            if (macTextEntryAvailable()) {
                qApp->installEventFilter(new MacTextHold(this));
            }
            startMacKeyDiagnostics();
            qCInfo(lcMobile) << "keyboard: text fields take the key presses directly (no input method); "
                                "a field pressed and held opens a text box";
        }
        // The repair on activation and presses (122); on a desktop with
        // AETHER_MAC_ROUTING_TEST set too, its routing then reported lost,
        // to test the path.
        if (runningAsIosAppOnMac() || qEnvironmentVariableIsSet("AETHER_MAC_ROUTING_TEST")) {
            qApp->installEventFilter(new MacRoutingOnPress(this));
            connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [](Qt::ApplicationState state) {
                if (state == Qt::ApplicationActive) {
                    repairMacKeyRouting("the app came to the front");
                }
            });
        }
        auto textItem = std::make_shared<QPointer<QObject>>();
        auto seenAtFocus = std::make_shared<int>(0);
        connect(qGuiApp, &QGuiApplication::focusObjectChanged, this, [diag, textItem, seenAtFocus](QObject* obj) {
            if (*textItem && *textItem != obj) {
                qCInfo(lcMobile).noquote() << QStringLiteral("keyboard: %1 \"%2\" let go: %3 key and %4 input-method events reached it; GCKeyboard saw %5 keys")
                                                  .arg(QString::fromLatin1((*textItem)->metaObject()->className()), (*textItem)->objectName())
                                                  .arg(diag->keys)
                                                  .arg(diag->inputMethod)
                                                  .arg(sideKeysSeen() - *seenAtFocus);
                *textItem = nullptr;
            }
            const bool text = obj && (obj->inherits("QQuickTextInput") || obj->inherits("QQuickTextEdit"));
            setSideKeysSuspended(text);
            if (text && *textItem != obj) {
                *textItem = obj;
                diag->keys = 0;
                diag->inputMethod = 0;
                *seenAtFocus = sideKeysSeen();
                // Named by its placeholder (or screen-reader name), so a log
                // says which field holds the keyboard.
                QString name = obj->property("placeholderText").toString();
                if (name.isEmpty()) {
                    if (const auto* item = qobject_cast<QQuickItem*>(obj); item && item->parentItem()) {
                        name = item->parentItem()->property("placeholderText").toString();
                    }
                }
                qCInfo(lcMobile).noquote() << "keyboard: text field focused:" << obj->metaObject()->className() << obj->objectName()
                                           << (name.isEmpty() ? QString() : QStringLiteral("\"%1\"").arg(name));
                // A Mac with no first responder hands the keys to no one and
                // beeps (Pentti Pärnänen OH6PP, build 146: typing worked only
                // after a text box had opened and closed). The window
                // activated, as Qt does it (the key window, its view the
                // first responder), the keys reach the field.
                if (macKeyRoutingLost()) {
                    qCInfo(lcMobile).noquote() << "keyboard: no key routing on the Mac:" << macKeyRouting() << "- activating the window";
                    if (const auto* item = qobject_cast<QQuickItem*>(obj); item && item->window()) {
                        item->window()->requestActivate();
                    }
                    QTimer::singleShot(0, qApp, [] { qCInfo(lcMobile).noquote() << "keyboard: key routing now:" << macKeyRouting(); });
                }
            }
        });
    }

    // A second radio (413 a) was chosen from the first one's lists and is
    // connected as chosen: no search, and nothing at start.
    if (m_first) {
        return;
    }

    // FlexRadios only: the shared source otherwise also sweeps for HL2 and
    // ANAN radios, a broadcast to UDP 1024 every five seconds for as long as
    // the app runs, which this client has no use for (roadmap 167).
    // 60 s on the list after a radio's last announcement (roadmap 609, Geoff
    // Newstead's tablet): it heard them 12 to 32 s apart, and the radio came
    // and went on the start page.
    m_discovery = makeLocalRadioDiscoverySource(
        {.local = true, .simulator = true, .families = {QStringLiteral("flex")}, .flexStaleMs = 60000});
    // A radio's coming to the list and its going are logged (roadmap 166):
    // "it does not find my radio" and a check at the radio's own network
    // were both read from a log that said nothing of it. The model, the
    // version and the address; no serial number, no nickname.
    connect(m_discovery.get(), &RadioDiscoverySource::radioChanged, this, [this](const DiscoveredRadio& radio) {
        if (radio.transport != QLatin1String("sim") && m_radios.indexOf(radio.family, radio.serial) < 0) {
            qCInfo(lcMobile).noquote() << "discovery: a radio on this network:" << radio.model
                                       << QStringLiteral("v%1 at %2").arg(radio.version, radio.address)
                                       << (radio.inUse ? "(in use)" : "");
        }
        m_radios.upsert(radio);
    });
    connect(m_discovery.get(), &RadioDiscoverySource::radioLost, this, [this](const QString& family, const QString& serial) {
        if (const DiscoveredRadio* gone = m_radios.radioAt(m_radios.indexOf(family, serial));
            gone && gone->transport != QLatin1String("sim")) {
            qCInfo(lcMobile).noquote() << "discovery: the radio at" << gone->address << "is no longer on this network";
        }
        m_radios.remove(family, serial);
    });
    m_discovery->start();

    // Connect at start to the radio used last (roadmap 189): once the
    // event loop runs, so a connect asked on the command line goes first.
    m_startConnectTimer.setSingleShot(true);
    connect(&m_startConnectTimer, &QTimer::timeout, this,
            [this] { endStartConnect(QStringLiteral("the radio did not show up in time")); });
    connect(&m_radios, &RadioListModel::countChanged, this, &MobileEngine::tryStartConnect);
    connect(this, &MobileEngine::smartLinkRadiosChanged, this, &MobileEngine::tryStartConnect);
    QTimer::singleShot(0, this, &MobileEngine::beginStartConnect);
}

void MobileEngine::audioSessionBack()
{
    if (!m_connected || !m_audio) {
        return;
    }
    AudioEngine* audio = m_audio;
    if (!audioOnRadio()) {   // with the audio on the radio nothing plays here
        qCInfo(lcMobile) << "audio session back: restarting receive audio";
        QMetaObject::invokeMethod(audio, [audio] { audio->reopenRx(); }, Qt::QueuedConnection);
    }
    // Not on a playing-only session (iOS in the background after an
    // interruption, roadmap 215): the microphone opens again when the
    // play-and-record session is back, with the app in front.
    if ((m_micCheckOpen || m_pttHeld) && !audioSessionPlaybackOnly()) {
        stopDeviceMicrophoneCapture(true);
        startDeviceMicrophoneCapture();
    }
}

void MobileEngine::audioSessionHeld(bool held)
{
    if (m_audio) {
        m_audio->setRxOutputHeld(held);
        qCInfo(lcMobile) << (held ? "receive held: another app has the audio"
                                  : "receive released: the audio session is ours again");
    }
}

MobileEngine::~MobileEngine()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    setPeer(nullptr);
    // Roadmap 367: the session is declared before most members, so it is
    // destroyed after them; a SmartLink session sent its "WAN disconnected"
    // during its own destruction and ran onConnectionStateChanged on members
    // already gone (saveLastSlice read freed strings: AddressSanitizer's
    // heap-use-after-free, glibc's "corrupted double-linked list" at every
    // close after a SmartLink session). Nothing of the radio reaches this
    // object from here on.
    m_session.radioModel().disconnect(this);
    m_session.disconnect(this);
    // The MIDI controller first: closing its port ends what it keyed, which
    // must not reach members already gone.
    if (m_midi) {
        m_midi->disconnect(this);
        delete m_midi;
        m_midi = nullptr;
    }
    // Their workers call into the audio engine, which goes below.
    m_cwxLocalKeyer.reset();
    m_iambicKeyer.reset();
    stopTransmit(QStringLiteral("shutdown"));
    if (radeActive()) {
        deactivateRade();
    }
    // The FT8 slice's handlers call back into the engine; the slices go
    // after the engine's own members.
    for (const QMetaObject::Connection& c : std::as_const(m_digiSliceConnections)) {
        disconnect(c);
    }
    m_digiSliceConnections.clear();
    m_serviceHoldTimer.stop();
    if (!m_first || !m_first->m_connected) {   // the first radio still plays (413 a)
        setKeepScreenAwake(false);
    }
    if (m_discovery) {
        m_discovery->stop();
    }
    // Roadmap 242: the slice for the next start.
    if (m_connected && m_sliceNow.mhz > 0.0) {
        saveLastSlice(m_sliceNow);
    }
    m_disconnectWhy = QStringLiteral("the app closing");
    restoreRadioMicOnLeave(QStringLiteral("the app closing"));
    // Roadmap 197: the closing disconnect is the operator's, so a SmartLink
    // session's drop handler starts no reconnect in the app's last moment
    // (the log said "connection state connecting" after it), and no retry
    // or network-change timer fires while everything is taken down.
    m_wanUserDisconnect = true;
    m_wanReconnectTimer.stop();
    m_connectReadyTimer.stop();
    m_networkChangeTimer.stop();
    m_session.radioModel().disconnectFromRadio();
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio] {
        audio->stopRxStream();
        delete audio;
    }, Qt::BlockingQueuedConnection);
    m_audio = nullptr;
    m_audioThread->quit();
    m_audioThread->wait();
}

MobileEngine* MobileEngine::instance()
{
    return s_instance;
}

MobileEngine* MobileEngineForeign::create(QQmlEngine* qml, QJSEngine*)
{
    // Roadmap 413 (a): the second radio's page has a QML engine of its own,
    // which names its radio's engine.
    auto* engine = qobject_cast<MobileEngine*>(qml->property("oksaEngine").value<QObject*>());
    if (!engine) {
        engine = MobileEngine::instance();
    }
    Q_ASSERT(engine);
    QJSEngine::setObjectOwnership(engine, QJSEngine::CppOwnership);
    return engine;
}

void MobileEngine::connectToRadio(int row)
{
    const DiscoveredRadio* radio = m_radios.radioAt(row);
    if (!radio || m_connectionState != QLatin1String("idle")) {
        return;
    }
    m_savedRadioAddress.clear();
    m_lastTarget = radio->address;
    // The way in, in the log (roadmap 166): a radio found on this network.
    qCInfo(lcMobile).noquote() << "connect:" << (radio->transport == QLatin1String("sim")
        ? QStringLiteral("the demo radio")
        : QStringLiteral("a radio found on this network, %1 v%2 at %3").arg(radio->model, radio->version, radio->address));
    RadioInfo info;
    info.family = radio->family;
    info.serial = radio->serial;
    info.name = radio->name;
    info.model = radio->model;
    info.nickname = radio->nickname;
    info.version = radio->version;
    info.address = radio->address.isEmpty() ? QHostAddress(QHostAddress::LocalHost)
                                            : QHostAddress(radio->address);
    if (radio->port != 0) {
        info.port = radio->port;
    }
    if (radio->transport == QLatin1String("sim")) {
        noteConnectWay({}, {}, {}, {});
    } else {
        noteConnectWay(QStringLiteral("found"), radio->serial, {}, radio->nickname.isEmpty() ? radio->model : radio->nickname);
    }
    const QString alias = smartLinkAlias(radio->serial);  // 385 / 383: one own name per radio
    connectWithInfo(info, !alias.isEmpty() ? alias : radio->nickname.isEmpty() ? radio->model : radio->nickname);
}

void MobileEngine::connectToAddress(const QString& host)
{
    const QString entered = host.trimmed();
    if (m_connectionState != QLatin1String("idle")) {
        return;
    }
    m_lastTarget = entered;
    const QHostAddress address(entered);
    if (!address.isNull()) {
        connectToHostAddress(address.toString(), address);
        return;
    }
    // A host name (Sebastian Schu DG5CST: a dynamic DNS name; or a name the
    // VPN's or home network's DNS knows, Tailscale's MagicDNS too): looked
    // up, then connected to as its address. The first IPv4 address, which
    // the radio listens on.
    if (!isAddressOrHostName(entered)) {
        setLastError(tr("“%1” is not an IP address or a host name.").arg(entered));
        return;
    }
    setLastError({});
    m_radioName = entered;
    m_radioAddress = entered;
    setConnectionState(QStringLiteral("connecting"));
    m_hostLookupId = QHostInfo::lookupHost(entered, this, [this, entered](const QHostInfo& info) {
        if (info.lookupId() != m_hostLookupId) {
            return;  // given up (disconnectRadio)
        }
        m_hostLookupId = -1;
        QHostAddress found;
        for (const QHostAddress& a : info.addresses()) {
            if (a.protocol() == QAbstractSocket::IPv4Protocol) {
                found = a;
                break;
            }
            if (found.isNull()) {
                found = a;
            }
        }
        if (found.isNull()) {
            qCWarning(lcMobile).noquote() << "host name" << entered << "not found:" << info.errorString();
            setConnectionState(QStringLiteral("idle"));
            setLastError(tr("“%1” was not found (%2).").arg(entered, info.errorString()));
            return;
        }
        qCInfo(lcMobile).noquote() << "host name" << entered << "->" << found.toString();
        connectToHostAddress(entered, found);
    });
}

// The address or name as entered is remembered (a dynamic DNS name keeps
// following the radio's address).
void MobileEngine::connectToHostAddress(const QString& entered, const QHostAddress& address)
{
    RadioInfo info;
    info.family = QStringLiteral("flex");
    info.address = address;
    if (!m_first) {   // the app starts with the first radio (413 a)
        AppSettings::instance().setValue(kLastAddressKey, entered);
        AppSettings::instance().save();
        emit lastAddressChanged();
        rememberSavedRadio(entered);
    }
    m_savedRadioAddress = entered;
    qCInfo(lcMobile).noquote() << "connect: by address," << entered;
    noteConnectWay(QStringLiteral("address"), entered, {}, entered);
    connectWithInfo(info, entered, entered);
}

void MobileEngine::connectWithInfo(const RadioInfo& info, const QString& displayName, const QString& address)
{
    endStartConnect({});  // a card tapped while the start waited for another radio
    applyAudioCompression(info.address, false);
    m_wanActive = false;
    m_wanReconnectTimer.stop();
    m_radioName = displayName;
    m_radioAddress = address.isEmpty() ? info.address.toString() : address;
    setLastError({});
    setConnectionState(QStringLiteral("connecting"));
    m_session.radioModel().connectToRadio(info);
}

void MobileEngine::connectToDemoWhenListed()
{
    auto tryConnect = [this] {
        for (int row = 0; row < m_radios.rowCount(); ++row) {
            if (m_radios.radioAt(row)->transport == QLatin1String("sim")) {
                connectToRadio(row);
                return true;
            }
        }
        return false;
    };
    if (tryConnect()) {
        return;
    }
    auto pending = std::make_shared<QMetaObject::Connection>();
    *pending = connect(&m_radios, &RadioListModel::countChanged, this, [pending, tryConnect] {
        if (tryConnect()) {
            disconnect(*pending);
        }
    });
}

void MobileEngine::disconnectRadio(const QString& why)
{
    // Who asked, logged as the session's end (roadmap 138: Rob VA3MET's
    // "crashes" were orderly disconnects with nothing in the log saying who).
    m_disconnectWhy = why.isEmpty() ? QStringLiteral("the operator's Disconnect") : why;
    qCInfo(lcMobile).noquote() << "disconnect asked:" << m_disconnectWhy;
    m_disconnectAsked = true;
    // Roadmap 556: a notice from earlier in the session would stand on the
    // Connect page as the reason of this Disconnect.
    if (!m_lastError.isEmpty()) {
        setLastError({});
    }
    endServiceHold("disconnect asked");  // asked while the app was trying again
    stopKiwi();
    m_rxAgain.clear();
    // Roadmap 522: a sweep still running puts the tune power and the ATU
    // memories back first; its commands go out before the connection closes
    // (the disconnect flushes the socket).
    if (m_swpIndex >= 0) {
        swrSweepStop();
    }
    // Roadmap 431 (Ranjith Unnikrishnan VU2OY, build 255: "I had disconnected
    // the 6400 and reconnected, the prior decodes still stayed and did not
    // clear"): a Disconnect asked for starts the next session with an empty
    // FTx list; a reconnect after a drop (no Disconnect) still keeps the same
    // radio's decodes (roadmap 374).
    if (!m_digiDecodes.isEmpty()) {
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 decodes cleared at the Disconnect").arg(m_digiDecodes.size());
        m_digiDecodes.clear();
        emit digiDecodesChanged();
    }
    // Still looking up a host name: nothing is connected yet.
    if (m_hostLookupId >= 0) {
        QHostInfo::abortHostLookup(m_hostLookupId);
        m_hostLookupId = -1;
        setConnectionState(QStringLiteral("idle"));
        return;
    }
    m_wanUserDisconnect = true;
    m_wanReconnectTimer.stop();
    m_connectReadyTimer.stop();
    // A remote connect still under way, or retrying after a drop (Cancel):
    // nothing on the radio to close yet.
    if (m_wanActive && !m_connected) {
        m_wanActive = false;
        if (m_wan.isConnected()) {
            m_session.radioModel().disconnectFromRadio();   // registering with the radio
        } else {
            m_wan.disconnectFromRadio();
        }
        setConnectionState(QStringLiteral("idle"));
        return;
    }
    stopTransmit(QStringLiteral("operator disconnect"));
    // Roadmap 397 (Larry Averbeck W9FLA): the amplifier and the tuner to
    // Standby before the link goes (the 4O3A devices' commands go through
    // the radio, ahead of the client's disconnect), with Control on (each
    // command checks it, as its button does).
    if (m_connected && standbyOnDisconnect()) {
        QStringList sent;
        if (hasPgxl()) { pgxlSetOperate(false); sent << QStringLiteral("Power Genius XL"); }
        if (hasTgxl()) { tgxlSetOperate(false); sent << QStringLiteral("Tuner Genius XL"); }
        if (hasKpa()) { kpaSetOperate(false); sent << QStringLiteral("KPA1500"); }
        if (hasKpa500()) { kpa500SetOperate(false); sent << QStringLiteral("KPA500"); }
        if (hasAmp()) { ampSetOperate(false); sent << QStringLiteral("RF2K-S"); }
        qCInfo(lcMobile).noquote() << "Standby at Disconnect:" << (sent.isEmpty() ? QStringLiteral("no amplifier or tuner") : sent.join(QStringLiteral(", ")));
    }
    restoreDvkMic(QStringLiteral("disconnect"));
    restoreRadioMicOnLeave(QStringLiteral("disconnect"));
    // RADE's unmute must reach the radio before the link goes, or the radio
    // keeps the slice muted for this app.
    stopRadeBeforeLeaving("disconnect");
    m_radeResume = false;  // roadmap 366: the operator's Disconnect ends it for good
    if (m_digiProcRestore) {  // FT8 had switched it off
        m_digiProcRestore = false;
        setProcEnabled(true);
    }
    m_session.radioModel().disconnectFromRadio();
}

// ---- SmartLink ---------------------------------------------------------------

void MobileEngine::wireSmartLink()
{
    connect(&m_smartLink, &SmartLinkClient::passwordResetAnswered, this, [this](bool sent, const QString& message) {
        qCInfo(lcMobile) << "SmartLink: password reset request" << (sent ? "taken by the service" : "failed");
        m_smartLinkReset = {{QStringLiteral("state"), sent ? QStringLiteral("sent") : QStringLiteral("failed")},
                            {QStringLiteral("text"),
                             sent ? tr("Sent. If %1 has a SmartLink account, a reset link is on its way: set the new password on the page it opens, then sign in here.")
                                        .arg(m_smartLinkResetEmail)
                                  : message}};
        emit smartLinkResetChanged();
    });
    connect(&m_smartLink, &SmartLinkClient::authenticated, this, [this] {
        // A password sign-in: its e-mail's account (new or known) active.
        adoptSmartLinkSignIn();
        // Auth0 may rotate the refresh token on every refresh; keep the
        // latest. Never an empty one over the kept token: that lost the
        // sign-in after every start (a refresh without rotation had none).
        if (!m_smartLink.refreshToken().isEmpty()) {
            saveSecret(activeSmartLinkTokenKey(), m_smartLink.refreshToken());
        }
        noteSmartLinkAccountLabel();
        m_smartLinkRetryTimer.stop();
        m_smartLinkRetryMs = 0;
        setSmartLinkState(QStringLiteral("signedIn"));
    });
    connect(&m_smartLink, &SmartLinkClient::authFailed, this, [this](const QString& error) {
        // A password sign-in that failed (another account's, or the first):
        // the account active before it back, its sign-in untouched.
        if (!m_smartLinkPendingEmail.isEmpty()) {
            const bool back = m_smartLinkHasFallback;
            const QString fallback = m_smartLinkFallbackId;
            m_smartLinkPendingEmail.clear();
            m_smartLinkHasFallback = false;
            qCInfo(lcMobile).noquote() << "SmartLink sign-in failed:" << error;
            setLastError(tr("SmartLink: %1").arg(error));
            if (back && !loadSecret(smartLinkTokenKey(fallback)).isEmpty()) {
                useSmartLinkAccount(fallback);
            } else {
                setSmartLinkState(QStringLiteral("signedOut"));
            }
            return;
        }
        // The server refusing an expired id token is not a wrong password:
        // sign in again once from the kept token before giving it up.
        const QString kept = !m_smartLink.refreshToken().isEmpty() ? m_smartLink.refreshToken()
                                                                   : loadSecret(activeSmartLinkTokenKey());
        if (error.contains(QLatin1String("registration invalid")) && !m_smartLinkRetried && !kept.isEmpty()) {
            m_smartLinkRetried = true;
            qCInfo(lcMobile) << "SmartLink refused the session: signing in again from the kept sign-in";
            setSmartLinkState(QStringLiteral("signingIn"));
            m_smartLink.loginWithRefreshToken(kept);
            return;
        }
        m_smartLinkRetried = false;
        // No network, a timeout, rate limiting or the server's own trouble is
        // not a refusal: the kept sign-in stays and is tried again (a phone
        // losing the network lost its SmartLink sign-in: Ian Gilchrist
        // VK1HF). Only a refusal forgets it.
        if (m_smartLink.lastAuthFailureTransient() && !kept.isEmpty()) {
            // A dropped remote session already retries every few seconds.
            const bool sessionRetries = m_wanActive && m_wanReconnectTimer.isActive();
            if (!sessionRetries) {
                startSmartLinkRetry();
            }
            qCInfo(lcMobile).noquote() << "SmartLink not reachable, sign-in kept:" << error
                                       << (sessionRetries          ? QStringLiteral("(the remote session retries)")
                                           : m_smartLinkRetryWaits ? QStringLiteral("(again when the app is back)")
                                                                   : QStringLiteral("(again in %1 s)").arg(m_smartLinkRetryMs / 1000));
            if (m_connectionState == QLatin1String("connecting") && m_wanActive && !sessionRetries) {
                m_wanActive = false;
                setConnectionState(QStringLiteral("idle"));
                setLastError(tr("SmartLink not reachable: %1. Your sign-in is kept; try again when the network is back.").arg(error));
            }
            setSmartLinkState(QStringLiteral("offline"));
            return;
        }
        qCInfo(lcMobile).noquote() << "SmartLink sign-in failed:" << error;
        m_smartLinkRetryTimer.stop();
        m_smartLinkRetryMs = 0;
        // The account stays on the list, its sign-in gone: the form comes
        // with its e-mail.
        removeSecret(activeSmartLinkTokenKey());
        emit smartLinkChanged();
        m_wanReconnectTimer.stop();
        if (m_connectionState == QLatin1String("connecting") && m_wanActive) {
            m_wanActive = false;
            setConnectionState(QStringLiteral("idle"));
        }
        setLastError(tr("SmartLink: %1").arg(error));
        setSmartLinkState(QStringLiteral("signedOut"));
    });
    connect(&m_smartLink, &SmartLinkClient::serverConnected, this, [this] {
        // Which way the server connection went (no address): set beside the
        // radio connection's (WanConnection's TLS line) for Mohammed A71AT's
        // radio closing every iPad connection on 5G.
        qCInfo(lcMobile).noquote() << "SmartLink: the server connection over" << m_smartLink.serverPath();
        setSmartLinkState(QStringLiteral("signedIn"));
    });
    connect(&m_smartLink, &SmartLinkClient::serverDisconnected, this, [this] {
        if (m_smartLink.isAuthenticated()) {
            setSmartLinkState(QStringLiteral("offline"));
            // The server gone under a kept sign-in: back by itself, unless a
            // dropped remote session already retries.
            if (!(m_wanActive && m_wanReconnectTimer.isActive()) && !m_smartLinkRetryTimer.isActive()) {
                startSmartLinkRetry();
            }
        }
    });
    m_smartLinkRetryTimer.setSingleShot(true);
    connect(&m_smartLinkRetryTimer, &QTimer::timeout, this, [this] {
        if (smartLinkUnusedInBackground()) {
            startSmartLinkRetry();   // the app went away during the wait
        } else {
            retrySmartLinkSignIn(QStringLiteral("timer"));
        }
    });
    // The network or the app back: the kept sign-in at once, not after the
    // rest of the wait.
    if (QNetworkInformation* net = QNetworkInformation::instance()) {
        connect(net, &QNetworkInformation::reachabilityChanged, this, [this](QNetworkInformation::Reachability r) {
            if (r == QNetworkInformation::Reachability::Online && m_smartLinkRetryTimer.isActive()) {
                retrySmartLinkSignIn(QStringLiteral("the network is back"));
            }
        });
        m_netMedium = int(net->transportMedium());
        m_netReach = int(net->reachability());
        connect(net, &QNetworkInformation::transportMediumChanged, this, [this] { noteNetworkChange(); });
        connect(net, &QNetworkInformation::reachabilityChanged, this, [this] { noteNetworkChange(); });
    }
#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    // Development tests: the SmartLink server through a local relay that can
    // leave its connection dead (OKSASDR_SMARTLINK_RELAY=127.0.0.1:PORT).
    if (const QString relay = qEnvironmentVariable("OKSASDR_SMARTLINK_RELAY"); relay.contains(QLatin1Char(':'))) {
        m_smartLink.setServerRelay(relay.section(QLatin1Char(':'), 0, 0),
                                   quint16(relay.section(QLatin1Char(':'), 1).toUInt()));
        qCInfo(lcMobile).noquote() << "SmartLink server through the test relay at" << relay;
    }
    // Development tests: the first server connection to an address that never
    // answers (OKSASDR_SMARTLINK_FIRST=10.255.255.1:443), as one made while
    // the network was still coming up.
    if (const QString first = qEnvironmentVariable("OKSASDR_SMARTLINK_FIRST"); first.contains(QLatin1Char(':'))) {
        m_smartLink.setServerFirstAddress(first.section(QLatin1Char(':'), 0, 0),
                                          quint16(first.section(QLatin1Char(':'), 1).toUInt()));
    }
    // Development tests: the first remote connection refused before the
    // radio answers (to a closed local port), so the retry runs.
    m_testRefuseFirst = qEnvironmentVariableIsSet("OKSASDR_WAN_REFUSE_FIRST");
    // Development tests: an IPv6-only network (roadmap 106), as iOS meets it:
    // the radio's TLS session to its IPv4 address through this NAT64 prefix
    // (OKSASDR_TEST_NAT64=64:ff9b::), as AppleTlsSocket does from getaddrinfo.
    m_testNat64Prefix = QHostAddress(qEnvironmentVariable("OKSASDR_TEST_NAT64"));
    if (m_testNat64Prefix.protocol() != QAbstractSocket::IPv6Protocol) {
        m_testNat64Prefix.clear();
    }
    // Development tests: Auth0's HTTPS through a local CONNECT proxy that can
    // leave its kept-alive connections dead (OKSASDR_AUTH_PROXY=HOST:PORT).
    if (const QString proxy = qEnvironmentVariable("OKSASDR_AUTH_PROXY"); proxy.contains(QLatin1Char(':'))) {
        struct AuthProxyFactory : QNetworkProxyFactory {
            QNetworkProxy proxy;
            QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery& query) override
            {
                return {query.peerHostName().endsWith(QLatin1String("auth0.com")) ? proxy
                                                                                  : QNetworkProxy(QNetworkProxy::NoProxy)};
            }
        };
        auto* factory = new AuthProxyFactory;
        factory->proxy = QNetworkProxy(QNetworkProxy::HttpProxy, proxy.section(QLatin1Char(':'), 0, 0),
                                       quint16(proxy.section(QLatin1Char(':'), 1).toUInt()));
        QNetworkProxyFactory::setApplicationProxyFactory(factory);
        qCInfo(lcMobile).noquote() << "Auth0 through the test proxy at" << proxy;
    }
#endif
    m_backgroundHoldTimer.setSingleShot(true);
    connect(&m_backgroundHoldTimer, &QTimer::timeout, this, [this] { releaseBackgroundTime(); });
    m_networkChangeTimer.setSingleShot(true);
    m_networkChangeTimer.setInterval(kNetworkSettleMs);
    connect(&m_networkChangeTimer, &QTimer::timeout, this, [this] {
        const QNetworkInformation* net = QNetworkInformation::instance();
        if (!net || net->reachability() != QNetworkInformation::Reachability::Online
            || m_smartLinkState == QLatin1String("signedOut") || smartLink().refreshToken().isEmpty()) {
            return;
        }
        if (!m_first) {   // the first radio's engine makes the server connection again
            qCInfo(lcMobile) << "SmartLink: the network changed; a new server connection";
            m_smartLink.restart();
        }
        if (m_wanActive && !m_wanUserDisconnect && !m_connected) {
            m_connectReadyTimer.stop();
            m_wanReconnectTimer.start();
            m_wanResumeOnList = true;
        } else if (m_wanActive && !m_wanUserDisconnect && m_connected) {
            // Roadmap 366 (Jim Popelarski W5WN, Galaxy S26 Ultra, Android
            // 17): his phone reports the network gone and back every 10-15
            // minutes while its Wi-Fi works (the session ran on for six
            // minutes after one "Disconnected"), and each return took a
            // working session down, RADE with it. Packets still arriving
            // since the report: the session is fine where it is.
            const int now = m_session.radioModel().packetTotalCount();
            const int got = m_netChangePackets >= 0 ? now - m_netChangePackets : 0;
            const bool counted = m_netChangePackets >= 0;
            m_netChangePackets = -1;
            if (counted && got >= kNetworkAlivePackets) {
                qCInfo(lcMobile).noquote()
                    << QStringLiteral("SmartLink: the session still receives (%1 packets since the network report); kept")
                           .arg(got);
                return;
            }
            // The session still up over the network the device has left
            // (iOS keeps a cellular TCP connection when Wi-Fi comes), but the
            // radio's spectrum and audio go to the old address: the display
            // froze (Rich Yost N2RY, build 180, 5G to Wi-Fi). Made again over
            // the new network, as a dropped session is.
            qCInfo(lcMobile).noquote()
                << QStringLiteral("SmartLink: the session is on the network that went (%1); connecting again")
                       .arg(counted ? QStringLiteral("%1 packets since the network report").arg(got)
                                    : QStringLiteral("no packet count"));
            m_disconnectWhy = QStringLiteral("the app: the device's network changed, connecting again over the new one");
            m_session.radioModel().disconnectFromRadio();
        }
    });
    m_connectReadyTimer.setSingleShot(true);
    m_connectReadyTimer.setInterval(kConnectReadyMs);
    connect(&m_connectReadyTimer, &QTimer::timeout, this, [this] {
        if (!m_wanActive || m_wanUserDisconnect || m_connected) {
            return;
        }
        qCInfo(lcMobile) << "SmartLink: no answer to the connect request; a new server connection";
        smartLink().restart();
        m_wanReconnectTimer.start();
        m_wanResumeOnList = true;
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive && (m_smartLinkRetryTimer.isActive() || m_smartLinkRetryWaits)) {
            retrySmartLinkSignIn(QStringLiteral("the app is back"));
        }
    });
    connect(&smartLink(), &SmartLinkClient::radioListReceived, this,
            [this](const QList<WanRadioInfo>& radios) {
        m_smartLinkRetried = false;   // the server took the session
        // What decides the one-station question, logged when it changes.
        for (const WanRadioInfo& radio : radios) {
            const auto old = std::find_if(m_wanRadios.cbegin(), m_wanRadios.cend(),
                                          [&radio](const WanRadioInfo& r) { return r.serial == radio.serial; });
            if (old == m_wanRadios.cend() || old->licensedClients != radio.licensedClients
                || old->guiClientPrograms != radio.guiClientPrograms
                || old->guiClientStations != radio.guiClientStations) {
                // The stations by their names, as the line says (it listed
                // the programs: this app's own name for each of its
                // sessions, which told nothing); another program on the
                // radio (SmartSDR, a Maestro) is named after them.
                QStringList others;
                const QString programs = QString(radio.guiClientPrograms).replace(QChar(0x7f), QLatin1Char(' '));
                for (const QString& program : programs.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                    // AetherSDR: this app's own name until build 276.
                    if (program.trimmed() != QLatin1String("OksaSDR") && program.trimmed() != QLatin1String("AetherSDR")
                        && !others.contains(program.trimmed())) {
                        others << program.trimmed();
                    }
                }
                qCInfo(lcMobile).noquote() << "SmartLink radio" << radio.model << "licensed clients"
                                           << radio.licensedClients << "stations on it:"
                                           << QString(radio.guiClientStations).replace(QChar(0x7f), QLatin1Char(' '))
                                           << (others.isEmpty() ? QString()
                                                                : QStringLiteral("(other programs: %1)").arg(others.join(QStringLiteral(", "))));
            }
        }
        m_wanRadios = radios;
        emit smartLinkRadiosChanged();
        noteSmartLinkAccountLabel();
        emit smartLinkFavouritesChanged();
        // A favourite tapped before the list came connects now.
        QTimer::singleShot(0, this, [this] { favouriteRadioListed(); });
        // A connect that waited for a new server connection goes on as soon
        // as the server is back, not at the retry's next tick.
        if (std::exchange(m_wanResumeOnList, false) && m_wanActive && !m_wanUserDisconnect && !m_connected
            && m_wanReconnectTimer.isActive()) {
            m_wanReconnectTimer.stop();
            startWanConnect();
        }
    });
    connect(&smartLink(), &SmartLinkClient::connectReady, this,
            [this](const QString& handle, const QString& serial) {
        if (!m_wanActive || serial != m_pendingWan.serial) {
            return;
        }
        m_connectReadyTimer.stop();
        qCInfo(lcMobile) << "SmartLink connect_ready for" << serial;
        applyAudioCompression(QHostAddress(), true);
        m_wanAnswered = false;
        if (std::exchange(m_testRefuseFirst, false)) {
            m_wan.connectToRadio(QStringLiteral("127.0.0.1"), 1, handle);
            return;
        }
        QString tlsHost = m_pendingWan.publicIp;
        const QHostAddress v4(m_pendingWan.publicIp);
        if (!m_testNat64Prefix.isNull() && v4.protocol() == QAbstractSocket::IPv4Protocol) {
            Q_IPV6ADDR a = m_testNat64Prefix.toIPv6Address();
            qToBigEndian<quint32>(v4.toIPv4Address(), &a[12]);
            tlsHost = QHostAddress(a).toString();
            qCInfo(lcMobile) << "SmartLink: the radio's TLS through the test NAT64 prefix";
        }
        m_wan.connectToRadio(tlsHost, static_cast<quint16>(m_pendingWan.publicTlsPort), handle);
    });
    // The mismatch fires before WanConnection::connected, so it is taken from
    // the connection itself; the connect stays paused until answered.
    connect(&m_wan, &WanConnection::certFingerprintMismatch, this, &MobileEngine::certificateChanged);
    connect(&m_wan, &WanConnection::tlsReady, this, [](const QString& session) {
        qCInfo(lcMobile).noquote() << "SmartLink: the radio's TLS session up," << session;
    });
    connect(&m_wan, &WanConnection::versionReceived, this, [this](const QString& version) {
        m_wanAnswered = true;
        qCInfo(lcMobile).noquote() << "SmartLink: the radio took the connection (version" << version + ")"
                                   << (m_wanValidateRetried ? "on the second try" : "");
        m_wanValidateRetried = false;
    });
    connect(&m_wan, &WanConnection::errorOccurred, this, [this](const QString& message) {
        m_lastLinkError = QStringLiteral("SmartLink: ") + message;
        m_lastLinkErrorAge.start();
        // Closed before the radio's version: the radio (or something on the
        // way) refused the session itself (Mohammed A71AT, 2026-11-16, his
        // iPad on 5G only).
        qCInfo(lcMobile).noquote() << "SmartLink: the remote connection ended"
                                   << (m_wanAnswered ? "after the radio answered" : "before the radio answered");
        // Refused at once, perhaps before SmartLink told the radio this app
        // was coming: once more, with a pause before "wan validate".
        if (!m_wanAnswered && m_wanActive && !m_wanUserDisconnect && !m_connected && !m_wanValidateRetried
            && m_connectionState == QLatin1String("connecting")) {
            m_wanValidateRetried = true;
            qCInfo(lcMobile) << "SmartLink: once more, wan validate 1 s after the TLS handshake";
            m_wan.setValidateDelay(1000);
            QTimer::singleShot(1000, this, [this] {
                if (m_wanActive && !m_wanUserDisconnect && !m_connected) {
                    startWanConnect();
                }
            });
            return;
        }
        m_wan.setValidateDelay(0);
        setLastError(tr("Remote connection: %1").arg(message));
        if (m_connectionState == QLatin1String("connecting")) {
            setConnectionState(QStringLiteral("idle"));
        }
    });
    connect(&m_wan, &WanConnection::connected, this, [this] {
        if (!m_wanActive) {
            return;
        }
        const quint16 udpPort = m_pendingWan.publicUdpPort > 0
            ? static_cast<quint16>(m_pendingWan.publicUdpPort) : kDefaultWanUdpPort;
        m_session.radioModel().connectViaWan(&m_wan, m_pendingWan.publicIp, udpPort);
    });

    // An unexpected drop of a remote session retries every few seconds until
    // it is back, the user disconnects, or sign-in is needed again.
    m_dxLoginWait.setSingleShot(true);
    connect(&m_dxLoginWait, &QTimer::timeout, this, [this] {
        // The address of the last login, which a test may have given.
        if (m_dxState != QLatin1String("off")) {
            m_dxError.clear();
            m_dx->connectToCluster(m_dx->host(), m_dx->port(), dxCallsign());
            emit dxClusterChanged();
        }
    });
    m_serviceHoldTimer.setSingleShot(true);
    connect(&m_serviceHoldTimer, &QTimer::timeout, this, [this] { releaseHeldService("no connection in 10 minutes"); });
    m_wanReconnectTimer.setSingleShot(true);
    m_wanReconnectTimer.setInterval(kWanReconnectMs);
    connect(&m_wanReconnectTimer, &QTimer::timeout, this, [this] {
        if (!m_wanActive || m_connected) {
            return;
        }
        if (!smartLink().isConnected()) {
            smartLink().reconnect();
            m_wanReconnectTimer.start();
            return;
        }
        startWanConnect();
    });

    m_favouriteTimer.setSingleShot(true);
    connect(&m_favouriteTimer, &QTimer::timeout, this, [this] {
        if (!m_favouriteSerial.isEmpty()) {
            m_favouriteSerial.clear();
            setLastError(tr("That favourite radio is not online on SmartLink now."));
        }
    });
    if (m_first) {
        // Signed in once, by the first radio's engine (413 a).
        m_wanRadios = m_first->m_wanRadios;
        m_smartLinkState = m_first->m_smartLinkState;
        m_smartLinkActiveId = m_first->m_smartLinkActiveId;
        return;
    }
    migrateSmartLinkAccounts();
    const QString token = loadSecret(activeSmartLinkTokenKey());
    // SmartLinkClient's own QtKeychain store is not built in here (it logs
    // "persistence: disabled"); the app keeps the sign-in itself.
    qCInfo(lcMobile).noquote() << QStringLiteral("SmartLink sign-in kept by the app in the %1: %2")
        .arg(secureStoreAvailable() ? QStringLiteral("platform secure store") : QStringLiteral("(no secure store)"),
             token.isEmpty() ? QStringLiteral("none saved") : QStringLiteral("saved"));
    if (!token.isEmpty()) {
        setSmartLinkState(QStringLiteral("signingIn"));
        m_smartLink.loginWithRefreshToken(token);
    }
}

void MobileEngine::noteNetworkChange()
{
    const QNetworkInformation* net = QNetworkInformation::instance();
    if (!net) {
        return;
    }
    const int medium = int(net->transportMedium());
    const int reach = int(net->reachability());
    const int online = int(QNetworkInformation::Reachability::Online);
    const int unknownMedium = int(QNetworkInformation::TransportMedium::Unknown);
    const int unknownReach = int(QNetworkInformation::Reachability::Unknown);
    // Online again after the network went, or online on another medium
    // (Wi-Fi to cellular). Not the first report at start (from Unknown).
    const bool back = reach == online && m_netReach != online && m_netReach != unknownReach;
    const bool moved = reach == online && m_netReach == online && medium != m_netMedium && m_netMedium != unknownMedium;
    // Any change under a session (the network gone too: the next one can
    // take seconds to come): time to get through it in the background.
    if ((reach != m_netReach || medium != m_netMedium) && m_connectionState != QLatin1String("idle")) {
        holdBackgroundTime();
    }
    m_netMedium = medium;
    m_netReach = reach;
    if (back || moved) {
        m_dxNetworkMoved.start();
        // Roadmap 366: what the session receives from here on tells a false
        // report from a real move (the settling wait's check).
        m_netChangePackets = m_connected ? m_session.radioModel().packetTotalCount() : -1;
        m_networkChangeTimer.start();
    }
}

bool MobileEngine::smartLinkUnusedInBackground() const
{
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    if (state != Qt::ApplicationSuspended && state != Qt::ApplicationHidden) {
        return false;   // a desktop window without the focus is only Inactive
    }
    const QLatin1String idle("idle");
    return m_connectionState == idle && !m_wanReconnectTimer.isActive() && (!m_peer || m_peer->m_connectionState == idle);
}

// The next try of the kept sign-in. Away from the front with no radio the
// list serves nobody, and SmartLink's server ends such a connection in some
// 45 s: 84 sign-ins in a night (roadmap 590). The try then waits for the app
// to come back.
void MobileEngine::startSmartLinkRetry()
{
    if (smartLinkUnusedInBackground()) {
        if (!m_smartLinkRetryWaits) {
            qCInfo(lcMobile) << "SmartLink: the sign-in waits until the app is back in front";
        }
        m_smartLinkRetryWaits = true;
        return;
    }
    m_smartLinkRetryMs = m_smartLinkRetryMs <= 0 ? 5000 : std::min(2 * m_smartLinkRetryMs, 60000);
    m_smartLinkRetryTimer.start(m_smartLinkRetryMs);
}

QString MobileEngine::testSmartLinkGone(bool onlyAsk)
{
    if (!onlyAsk) {
        startSmartLinkRetry();
    }
    return m_smartLinkRetryWaits              ? QStringLiteral("waits for the app")
         : m_smartLinkRetryTimer.isActive()   ? QStringLiteral("again in %1 s").arg(m_smartLinkRetryMs / 1000)
                                              : QStringLiteral("nothing planned");
}

void MobileEngine::retrySmartLinkSignIn(const QString& why)
{
    m_smartLinkRetryTimer.stop();
    m_smartLinkRetryWaits = false;
    if (m_smartLinkState == QLatin1String("signedOut") || m_smartLink.isConnected()) {
        return;
    }
    const QString kept = !m_smartLink.refreshToken().isEmpty() ? m_smartLink.refreshToken() : loadSecret(activeSmartLinkTokenKey());
    if (kept.isEmpty()) {
        return;
    }
    qCInfo(lcMobile).noquote() << "SmartLink: trying the kept sign-in again (" + why + ")";
    m_smartLink.loginWithRefreshToken(kept);
}

void MobileEngine::setSmartLinkState(const QString& state)
{
    if (state != m_smartLinkState) {
        m_smartLinkState = state;
        qCInfo(lcMobile) << "SmartLink state" << state;
    }
    emit smartLinkChanged();
}

QString MobileEngine::smartLinkAccount() const
{
    const QString name = (m_smartLink.firstName() + QLatin1Char(' ') + m_smartLink.lastName()).trimmed();
    if (!m_smartLink.callsign().isEmpty()) {
        return name.isEmpty() ? m_smartLink.callsign()
                              : QStringLiteral("%1 (%2)").arg(m_smartLink.callsign(), name);
    }
    return name;
}

QString MobileEngine::smartLinkEmail() const
{
    // The active account's, for the form when its sign-in is gone.
    if (const int i = smartLinkAccountIndex(m_smartLinkActiveId); i >= 0) {
        const QString email = loadSmartLinkAccounts().at(i).toObject().value(QStringLiteral("email")).toString();
        if (!email.isEmpty()) {
            return email;
        }
    }
    // SmartLinkClient keeps the last e-mail Base64-encoded for pre-filling.
    const QByteArray stored = AppSettings::instance().value(QStringLiteral("SmartLinkEmail")).toByteArray();
    return QString::fromUtf8(QByteArray::fromBase64(stored));
}

namespace {

// A SmartLink radio's state for its card: "In use by" and the stations on it
// (the server's gui_client_stations, comma-separated, 0x7f for a space),
// not the raw "In_Use"; "Available" when free.
QString smartLinkStatusText(const WanRadioInfo& radio)
{
    QStringList stations;
    QString raw = radio.guiClientStations;
    raw.replace(QChar(0x7f), QLatin1Char(' '));
    for (const QString& station : raw.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        if (!station.trimmed().isEmpty()) {
            stations << station.trimmed();
        }
    }
    if (!stations.isEmpty()) {
        return MobileEngine::tr("In use by %1").arg(stations.join(QStringLiteral(", ")));
    }
    QString status = radio.status;
    status.replace(QLatin1Char('_'), QLatin1Char(' '));
    status = status.trimmed();
    if (status.isEmpty() || status.compare(QLatin1String("Unknown"), Qt::CaseInsensitive) == 0) {
        return {};
    }
    return status.compare(QLatin1String("In Use"), Qt::CaseInsensitive) == 0 ? MobileEngine::tr("In use") : status;
}

}  // namespace

QVariantList MobileEngine::smartLinkRadios() const
{
    QVariantList list;
    const QStringList favourites = smartLinkFavouriteSerials();
    for (const WanRadioInfo& radio : m_wanRadios) {
        QVariantMap row = ownNetworkState(radio);
        row.insert(QVariantMap{
            {QStringLiteral("nickname"), radio.nickname},
            {QStringLiteral("model"), radio.model},
            {QStringLiteral("serial"), radio.serial},
            {QStringLiteral("status"), smartLinkStatusText(radio)},
            {QStringLiteral("callsign"), radio.callsign},
            {QStringLiteral("reachable"), radio.publicTlsPort > 0 && !radio.publicIp.isEmpty()},
            {QStringLiteral("favourite"), favourites.contains(radio.serial)},
        });
        list.append(row);
    }
    return list;
}

bool MobileEngine::remoteSession() const
{
    return m_connected && m_session.radioModel().isWan();
}

// Forgot password? (roadmap 157): the sign-in service is asked to mail its
// reset link; what it answered is the line under the button.
void MobileEngine::requestSmartLinkPasswordReset(const QString& email)
{
    const QString address = email.trimmed();
    if (!address.contains(QLatin1Char('@'))
        || m_smartLinkReset.value(QStringLiteral("state")).toString() == QLatin1String("sending")) {
        return;
    }
    m_smartLinkResetEmail = address;
    m_smartLinkReset = {{QStringLiteral("state"), QStringLiteral("sending")},
                        {QStringLiteral("text"), tr("Asking the sign-in service…")}};
    emit smartLinkResetChanged();
    m_smartLink.requestPasswordReset(address);
}

void MobileEngine::signInSmartLink(const QString& email, const QString& password)
{
    if (email.trimmed().isEmpty() || password.isEmpty()) {
        setLastError(tr("Enter your SmartLink e-mail and password."));
        return;
    }
    setLastError({});
    // Another account while one is signed in (+ Account): that one's session
    // closed, its sign-in kept, and back to it if this one fails.
    const QString activeEmail = smartLinkAccountIndex(m_smartLinkActiveId) >= 0 ? smartLinkEmail() : QString();
    m_smartLinkHasFallback = m_smartLinkState != QLatin1String("signedOut")
        && activeEmail.compare(email.trimmed(), Qt::CaseInsensitive) != 0;
    m_smartLinkFallbackId = m_smartLinkActiveId;
    if (m_smartLinkHasFallback) {
        m_wanReconnectTimer.stop();
        m_smartLinkRetryTimer.stop();
        m_smartLink.logout();
        m_wanRadios.clear();
        emit smartLinkRadiosChanged();
    }
    m_smartLinkPendingEmail = email.trimmed();
    setSmartLinkState(QStringLiteral("signingIn"));
    m_smartLink.login(email.trimmed(), password);
}

// The service kept through the app's own retries goes (roadmap 537): the
// operator ended them, the app gave up, or the time is out.
void MobileEngine::endServiceHold(const char* why)
{
    if (m_serviceHoldTimer.isActive()) {
        m_serviceHoldTimer.stop();
        releaseHeldService(why);
    }
}

void MobileEngine::releaseHeldService(const char* why)
{
    if (!m_connected) {
        qCInfo(lcMobile) << "background service released:" << why;
        setKeepScreenAwake(false);
        parkDxCluster();
    }
}

void MobileEngine::signOutSmartLink()
{
    m_wanReconnectTimer.stop();
    if (m_wanActive) {
        endServiceHold("signed out of SmartLink");
    }
    m_smartLinkRetryTimer.stop();
    m_smartLinkRetryMs = 0;
    m_favouriteSerial.clear();
    m_favouriteTimer.stop();
    m_smartLink.logout();
    // This account only: another one kept on the device takes over.
    forgetSmartLinkAccount(m_smartLinkActiveId);
    m_wanRadios.clear();
    emit smartLinkRadiosChanged();
    for (const QJsonValue& v : loadSmartLinkAccounts()) {
        const QString id = v.toObject().value(QStringLiteral("id")).toString();
        if (!loadSecret(smartLinkTokenKey(id)).isEmpty()) {
            useSmartLinkAccount(id);
            return;
        }
    }
    const QJsonArray left = loadSmartLinkAccounts();
    m_smartLinkActiveId = left.isEmpty() ? QString() : left.first().toObject().value(QStringLiteral("id")).toString();
    AppSettings::instance().setValue(QStringLiteral("MobileSmartLinkActive"), m_smartLinkActiveId);
    setSmartLinkState(QStringLiteral("signedOut"));
}

namespace {
// SmartLink's comma lists of the radio's GUI clients (DEL for spaces), as
// the desktop's splitClientField / buildDisconnectClients read them.
QStringList wanClientField(QString raw)
{
    raw.replace(QChar(0x7f), QLatin1Char(' '));
    QStringList values;
    for (const QString& value : raw.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        values << value.trimmed();
    }
    return values;
}

QVariantList wanClients(const WanRadioInfo& radio)
{
    const QStringList handles = wanClientField(radio.guiClientHandles);
    const QStringList programs = wanClientField(radio.guiClientPrograms);
    const QStringList stations = wanClientField(radio.guiClientStations);
    QVariantList clients;
    QList<quint32> seen;
    for (int i = 0; i < handles.size(); ++i) {
        QString text = handles.at(i);
        if (text.startsWith(QLatin1String("0x"), Qt::CaseInsensitive)) {
            text = text.mid(2);
        }
        bool ok = false;
        const quint32 handle = text.toUInt(&ok, 16);
        if (!ok || handle == 0 || seen.contains(handle)) {
            continue;
        }
        seen << handle;
        clients << QVariantMap{{QStringLiteral("handle"), double(handle)},
                               {QStringLiteral("program"), programs.value(i)},
                               {QStringLiteral("station"), stations.value(i)}};
    }
    return clients;
}
} // namespace

void MobileEngine::connectSmartLinkRadio(int index)
{
    if (index < 0 || index >= m_wanRadios.size() || m_connectionState != QLatin1String("idle")) {
        return;
    }
    const WanRadioInfo& radio = m_wanRadios.at(index);
    m_lastTarget = QStringLiteral("smartlink:") + radio.serial;
    // Roadmap 596 (b): at home by the radio's own address; if that did not
    // answer, the next tap goes through SmartLink.
    if (const QString home = homeAddressOf(radio.serial);
        !home.isEmpty() && onOwnNetwork(radio) && m_homeTriedSerial != radio.serial) {
        m_homeTriedSerial = radio.serial;
        m_savedRadioAddress.clear();
        qCInfo(lcMobile) << "SmartLink radio is on this device's own network: connecting by its address";
        RadioInfo info;
        info.family = QStringLiteral("flex");
        info.serial = radio.serial;
        info.model = radio.model;
        info.nickname = radio.nickname;
        info.address = QHostAddress(home);
        const QString alias = smartLinkAlias(radio.serial);
        // Kept as this SmartLink radio: away from home the next start goes
        // through SmartLink again.
        noteConnectWay(QStringLiteral("smartlink"), radio.serial, m_smartLinkActiveId,
                       radio.nickname.isEmpty() ? radio.model : radio.nickname);
        connectWithInfo(info, !alias.isEmpty() ? alias : radio.nickname.isEmpty() ? radio.model : radio.nickname);
        return;
    }
    // A radio that takes one station at a time, with another on it: ask
    // first, as the desktop does before a SmartLink connect (its
    // confirmClientSlotAvailability). Connecting anyway, the radio refused
    // this app's registration (Juho Kontio: multiFLEX off, AetherSDR at his
    // remote station).
    const QVariantList clients = wanClients(radio);
    if (radio.licensedClients <= 1 && !clients.isEmpty()) {
        qCInfo(lcMobile) << "SmartLink radio takes one station (licensed clients" << radio.licensedClients
                         << ") and" << clients.size() << "is on it: asking";
        m_conflictWanIndex = index;
        openStationConflict(true, radio.nickname.isEmpty() ? radio.model : radio.nickname, clients);
        return;
    }
    connectSmartLinkRadioNow(index, {});
}

void MobileEngine::openStationConflict(bool wan, const QString& radio, const QVariantList& clients, bool full)
{
    qCInfo(lcMobile).noquote() << "station conflict: asking which of" << clients.size() << "station(s) to disconnect"
                               << (wan ? "(SmartLink)" : "(this network)") << (full ? "slots full" : "multiFLEX off");
    m_stationConflict = {{QStringLiteral("open"), true},
                         {QStringLiteral("wan"), wan},
                         {QStringLiteral("full"), full},
                         {QStringLiteral("radio"), radio},
                         {QStringLiteral("clients"), clients}};
    emit stationConflictChanged();
}

void MobileEngine::resolveStationConflict(int handle)
{
    if (!m_stationConflict.value(QStringLiteral("open")).toBool()) {
        return;
    }
    const bool wan = m_stationConflict.value(QStringLiteral("wan")).toBool();
    const bool full = m_stationConflict.value(QStringLiteral("full")).toBool();
    const quint32 h = quint32(handle);
    m_stationConflict.clear();
    emit stationConflictChanged();
    qCInfo(lcMobile) << "station conflict:" << (h ? QStringLiteral("disconnect 0x%1").arg(h, 8, 16, QLatin1Char('0'))
                                                  : QStringLiteral("cancel"));
    RadioModel& rm = m_session.radioModel();
    if (wan) {
        const int index = m_conflictWanIndex;
        m_conflictWanIndex = -1;
        if (h && index >= 0 && index < m_wanRadios.size() && m_connectionState == QLatin1String("idle")) {
            connectSmartLinkRadioNow(index, {h});
        }
        return;
    }
    // Slots full on the radio's own network: the refused connection is
    // closed; the chosen station goes before this app registers again.
    if (full) {
        const QString target = m_conflictLanTarget;
        m_conflictLanTarget.clear();
        if (h && !target.isEmpty() && m_connectionState == QLatin1String("idle")) {
            rm.setPendingClientDisconnects({h});
            connectToAddress(target);
        }
        return;
    }
    // On the radio's own network the connect is paused inside the engine.
    if (h) {
        rm.resolveMultiFlexConflict(h);
    } else {
        rm.cancelMultiFlexConflict();
    }
}

void MobileEngine::connectSmartLinkRadioNow(int index, const QList<quint32>& disconnectHandles)
{
    m_savedRadioAddress.clear();
    const WanRadioInfo& radio = m_wanRadios.at(index);
    // The chosen station goes before this app registers (disconnectPendingClientsThen).
    m_session.radioModel().setPendingClientDisconnects(disconnectHandles);
    if (radio.publicTlsPort <= 0 || radio.publicIp.isEmpty()) {
        setLastError(tr("%1 is not reachable through SmartLink right now.").arg(radio.nickname));
        return;
    }
    m_pendingWan = radio;
    endStartConnect({});
    noteConnectWay(QStringLiteral("smartlink"), radio.serial, m_smartLinkActiveId,
                   radio.nickname.isEmpty() ? radio.model : radio.nickname);
    m_wanActive = true;
    m_wanUserDisconnect = false;
    m_wanValidateRetried = false;
    m_wan.setValidateDelay(0);
    m_radioName = radio.nickname.isEmpty() ? radio.model : radio.nickname;
    if (const QString alias = smartLinkAlias(radio.serial); !alias.isEmpty()) {
        m_radioName = alias;  // 385 / 383: the name given in Edit my radios
    }
    m_radioAddress = radio.publicIp;
    setLastError({});
    qCInfo(lcMobile).noquote() << "connect: over SmartLink," << radio.model;
    setConnectionState(QStringLiteral("connecting"));
    // The SmartLink server connection may have dropped (after a disconnect,
    // in the background, on a network change): sign in again from the kept
    // sign-in first; the retry timer asks for the radio once it is back.
    if (!smartLink().isConnected()) {
        qCInfo(lcMobile) << "SmartLink server not connected: reconnecting before the radio";
        smartLink().reconnect();
        m_wanReconnectTimer.start();
        return;
    }
    startWanConnect();
}

void MobileEngine::startWanConnect()
{
    // One request at a time: a tap while the retry after a drop was due sent
    // two (the developer's iPad, 2026-11-16).
    if (m_connectReadyTimer.isActive()) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    rm.ensureBackendFamily(QStringLiteral("flex"));
    PanadapterStream* ps = rm.panStream();
    if (!ps) {
        setLastError(tr("Remote connection: no radio stream available."));
        setConnectionState(QStringLiteral("idle"));
        return;
    }
    const QHostAddress address(m_pendingWan.publicIp);
    const quint16 udpPort = m_pendingWan.publicUdpPort > 0
        ? static_cast<quint16>(m_pendingWan.publicUdpPort) : kDefaultWanUdpPort;
    // Bind the stream's UDP socket first: its port is the hole-punch port
    // SmartLink hands the radio.
    if (ps->localPort() == 0) {
        QMetaObject::invokeMethod(ps, [ps, address, udpPort] { ps->startWan(address, udpPort); },
                                  Qt::BlockingQueuedConnection);
    }
    // The ports, never the address: which way in the radio offers.
    qCInfo(lcMobile).noquote() << "SmartLink connect request for" << m_pendingWan.serial
                               << QStringLiteral("(TLS port %1, UDP port %2, UPnP %3, hole punch port %4)")
                                      .arg(m_pendingWan.publicTlsPort)
                                      .arg(m_pendingWan.publicUdpPort)
                                      .arg(m_pendingWan.upnpSupported ? QStringLiteral("on") : QStringLiteral("off"))
                                      .arg(ps->localPort());
    smartLink().requestConnect(m_pendingWan.serial, ps->localPort());
    m_connectReadyTimer.start();
}

void MobileEngine::answerCertificate(bool accept)
{
    if (accept) {
        m_wan.acceptPresentedCert();
    } else {
        m_wan.rejectPresentedCert();
        m_wanActive = false;
        setConnectionState(QStringLiteral("idle"));
    }
}

QString MobileEngine::lastAddress() const
{
    return AppSettings::instance().value(kLastAddressKey).toString();
}

// The list as stored, or, before there was one, the one address the app
// remembered.
QJsonArray MobileEngine::loadSavedRadios() const
{
    const QString stored = AppSettings::instance().value(kSavedRadiosKey).toString();
    if (stored.isEmpty()) {
        QJsonArray radios;
        if (const QString last = lastAddress(); !last.isEmpty()) {
            radios.append(QJsonObject{{QStringLiteral("address"), last}});
        }
        return radios;
    }
    return QJsonDocument::fromJson(stored.toUtf8()).array();
}

void MobileEngine::storeSavedRadios(const QJsonArray& radios)
{
    AppSettings::instance().setValue(kSavedRadiosKey,
                                     QString::fromUtf8(QJsonDocument(radios).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit savedRadiosChanged();
}

int MobileEngine::ratedPowerW() const
{
    const RadioModel& rm = m_session.radioModel();
    const int maxW = rm.transmitModel().maxPowerLevel();
    return rm.model().startsWith(QLatin1String("AU-")) && maxW <= 100 ? 500 : maxW;
}

QVariantList MobileEngine::savedRadios() const
{
    const QString last = lastAddress();
    QVariantList out;
    for (const QJsonValue& v : loadSavedRadios()) {
        QVariantMap radio = v.toObject().toVariantMap();
        radio.insert(QStringLiteral("last"), radio.value(QStringLiteral("address")).toString() == last);
        out.append(radio);
    }
    return out;
}

// A new address joins the list as it is connected to (or tried: a remote
// radio may be off now); one already there keeps its place.
void MobileEngine::rememberSavedRadio(const QString& address)
{
    QJsonArray radios = loadSavedRadios();
    for (const QJsonValue& v : std::as_const(radios)) {
        if (v.toObject().value(QStringLiteral("address")).toString().compare(address, Qt::CaseInsensitive) == 0) {
            storeSavedRadios(radios);  // the last one's mark moves
            return;
        }
    }
    if (radios.size() >= kMaxSavedRadios) {
        radios.removeFirst();
    }
    radios.append(QJsonObject{{QStringLiteral("address"), address}});
    storeSavedRadios(radios);
}

// What the radio connected to by a saved address calls itself, shown under
// the user's name for it.
void MobileEngine::noteSavedRadioName()
{
    if (!m_connected || m_savedRadioAddress.isEmpty()) {
        return;
    }
    const RadioModel& rm = m_session.radioModel();
    const QString nickname = rm.nickname().trimmed();
    const QString model = rm.model().trimmed();
    const QString radio = nickname.isEmpty() ? model
                        : model.isEmpty()    ? nickname
                                             : nickname + QStringLiteral(" — ") + model;
    if (radio.isEmpty()) {
        return;
    }
    QJsonArray radios = loadSavedRadios();
    for (qsizetype i = 0; i < radios.size(); ++i) {
        QJsonObject o = radios.at(i).toObject();
        if (o.value(QStringLiteral("address")).toString().compare(m_savedRadioAddress, Qt::CaseInsensitive) == 0) {
            if (o.value(QStringLiteral("radio")).toString() != radio) {
                o.insert(QStringLiteral("radio"), radio);
                radios.replace(i, o);
                storeSavedRadios(radios);
            }
            // Roadmap 383 (the user, 2026-12-14: every radio has a name of
            // its own in its setup): the top row shows the name given here,
            // else the radio's own, no longer the address it was reached at.
            const QString given = o.value(QStringLiteral("name")).toString().trimmed();
            const QString title = !given.isEmpty() ? given : !nickname.isEmpty() ? nickname : model;
            if (title != m_radioName) {
                m_radioName = title;
                emit radioTitleChanged();
            }
            return;
        }
    }
}

QString MobileEngine::radioTitle() const
{
    // With two radios the name, which says whose page this is (413 a).
    return topRowAddress() && !m_radioAddress.isEmpty() && !m_peer ? m_radioAddress
        : !m_secondName.isEmpty() ? m_secondName : m_radioName;
}

bool MobileEngine::topRowAddress() const
{
    return AppSettings::instance().value(QStringLiteral("MobileTopRowAddress"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setTopRowAddress(bool on)
{
    if (on == topRowAddress()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileTopRowAddress"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit radioTitleChanged();
}

bool MobileEngine::editSavedRadio(int index, const QString& address, const QString& name)
{
    QJsonArray radios = loadSavedRadios();
    const QString entered = address.trimmed();
    if (index < 0 || index >= radios.size() || !isAddressOrHostName(entered)) {
        return false;
    }
    QJsonObject o = radios.at(index).toObject();
    if (const QString before = o.value(QStringLiteral("address")).toString(); before != entered) {
        o.remove(QStringLiteral("radio"));  // another radio, perhaps
        moveStationButtons(savedStationKey(before), savedStationKey(entered));
        if (o.value(QStringLiteral("address")).toString() == lastAddress()) {
            AppSettings::instance().setValue(kLastAddressKey, entered);
            emit lastAddressChanged();
        }
    }
    o.insert(QStringLiteral("address"), entered);
    if (name.trimmed().isEmpty()) {
        o.remove(QStringLiteral("name"));
    } else {
        o.insert(QStringLiteral("name"), name.trimmed().left(40));
    }
    radios.replace(index, o);
    storeSavedRadios(radios);
    return true;
}

void MobileEngine::removeSavedRadio(int index)
{
    QJsonArray radios = loadSavedRadios();
    if (index < 0 || index >= radios.size()) {
        return;
    }
    if (radios.at(index).toObject().value(QStringLiteral("address")).toString() == lastAddress()) {
        AppSettings::instance().setValue(kLastAddressKey, QString());
        emit lastAddressChanged();
    }
    moveStationButtons(savedStationKey(radios.at(index).toObject().value(QStringLiteral("address")).toString()), {});
    radios.removeAt(index);
    storeSavedRadios(radios);
}

bool MobileEngine::controlsVisible() const
{
    return AppSettings::instance().value(kControlsVisibleKey, QStringLiteral("True")).toString()
        == QLatin1String("True");
}

void MobileEngine::setControlsVisible(bool visible)
{
    if (visible == controlsVisible()) {
        return;
    }
    AppSettings::instance().setValue(kControlsVisibleKey, visible ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit controlsVisibleChanged();
}

bool MobileEngine::controlsDetached() const
{
    return AppSettings::instance().value(kControlsDetachedKey, QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setControlsDetached(bool detached)
{
    if (detached == controlsDetached()) {
        return;
    }
    AppSettings::instance().setValue(kControlsDetachedKey, detached ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit controlsDetachedChanged();
}

bool MobileEngine::controlsWindowOffered()
{
#if defined(Q_OS_WIN) || (defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID))
    return true;
#else
    return false;
#endif
}

bool MobileEngine::controlsOwnWindow() const
{
    return controlsWindowOffered()
        && AppSettings::instance().value(kControlsOwnWindowKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setControlsOwnWindow(bool own)
{
    if (own == controlsOwnWindow() || !controlsWindowOffered()) {
        return;
    }
    AppSettings::instance().setValue(kControlsOwnWindowKey, own ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit controlsDetachedChanged();
}

QVariantMap MobileEngine::controlsWindowRect() const
{
    QRect r(0, 0, 480, 680);
    bool placed = false;
    const QStringList parts = AppSettings::instance().value(kControlsWindowRectKey).toString().split(QLatin1Char(','));
    if (parts.size() == 4) {
        r = QRect(parts.at(0).toInt(), parts.at(1).toInt(), std::clamp(parts.at(2).toInt(), 200, 8000),
                  std::clamp(parts.at(3).toInt(), 200, 8000));
        // Its title bar must be on a screen that is there now: a second
        // monitor may be gone.
        const QRect bar(r.x() + 40, r.y(), std::max(1, r.width() - 80), 30);
        for (const QScreen* screen : QGuiApplication::screens()) {
            placed = placed || screen->availableGeometry().intersects(bar);
        }
    }
    return {{QStringLiteral("x"), r.x()}, {QStringLiteral("y"), r.y()}, {QStringLiteral("w"), r.width()},
            {QStringLiteral("h"), r.height()}, {QStringLiteral("placed"), placed}};
}

void MobileEngine::setControlsWindowRect(int x, int y, int w, int h)
{
    AppSettings::instance().setValue(kControlsWindowRectKey, QStringLiteral("%1,%2,%3,%4").arg(x).arg(y).arg(w).arg(h));
    AppSettings::instance().save();
}

bool MobileEngine::controlsFloatOpen() const
{
    return AppSettings::instance().value(kControlsFloatOpenKey, QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setControlsFloatOpen(bool open)
{
    if (open == controlsFloatOpen()) {
        return;
    }
    AppSettings::instance().setValue(kControlsFloatOpenKey, open ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit controlsFloatOpenChanged();
}

QVariantMap MobileEngine::controlsFloatRect(const QString& orientation) const
{
    // At first at the right edge under the meters and the RF GAIN button
    // (Larry's picture), upright in the lower half.
    double v[4] = {1.0, orientation == QLatin1String("port") ? 0.9 : 0.75, 440.0, 400.0};
    const QStringList parts = AppSettings::instance().value(kControlsFloatRectKey.arg(orientation)).toString()
                                  .split(QLatin1Char(','));
    if (parts.size() == 4) {
        double read[4];
        bool good = true;
        for (int i = 0; i < 4 && good; ++i) {
            read[i] = parts.at(i).toDouble(&good);
            good = good && std::isfinite(read[i]);
        }
        if (good) {
            std::copy(read, read + 4, v);
        }
    }
    return {{QStringLiteral("fx"), std::clamp(v[0], 0.0, 1.0)},
            {QStringLiteral("fy"), std::clamp(v[1], 0.0, 1.0)},
            {QStringLiteral("w"), std::clamp(v[2], 200.0, 8000.0)},
            {QStringLiteral("h"), std::clamp(v[3], 150.0, 8000.0)}};
}

void MobileEngine::setControlsFloatRect(const QString& orientation, double fx, double fy, double w, double h)
{
    AppSettings::instance().setValue(kControlsFloatRectKey.arg(orientation),
                                     QStringLiteral("%1,%2,%3,%4").arg(fx, 0, 'f', 4).arg(fy, 0, 'f', 4)
                                         .arg(w, 0, 'f', 0).arg(h, 0, 'f', 0));
    AppSettings::instance().save();
}

bool MobileEngine::tuneRowsShown() const
{
    return AppSettings::instance().value(kTuneRowsShownKey, QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setTuneRowsShown(bool shown)
{
    if (shown == tuneRowsShown()) {
        return;
    }
    AppSettings::instance().setValue(kTuneRowsShownKey, shown ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    // Roadmap 396 (Larry Averbeck W9FLA): the Steps hidden at a reconnect
    // with no press in his log; every change is logged, with where from
    // (the buttons log it, logUi).
    qCInfo(lcMobile) << "B/S: bands and steps" << (shown ? "shown" : "hidden");
    emit tuneRowsChanged();
}

bool MobileEngine::radioStepButtons() const
{
    return AppSettings::instance().value(kRadioStepButtonsKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setRadioStepButtons(bool radio)
{
    if (radio == radioStepButtons()) {
        return;
    }
    AppSettings::instance().setValue(kRadioStepButtonsKey, radio ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit tuneRowsChanged();
}

bool MobileEngine::stepMuteButton() const
{
    return AppSettings::instance().value(QStringLiteral("MobileStepMuteButton"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setStepMuteButton(bool on)
{
    if (on == stepMuteButton()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileStepMuteButton"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "step row: Mute in place of the smallest step" << (on ? "on" : "off");
    emit tuneRowsChanged();
}

// ---- transmit -------------------------------------------------------------

void MobileEngine::wireTransmit()
{
    RadioModel& rm = m_session.radioModel();
    // Host-routed PCM has no continuous contract: stamp it at PTT admission.
    const TxCoordinator::Producer hostProducer = rm.registerTxProducer(m_audio);
    connect(&rm, &RadioModel::localTransmitEngaged, this, [this, hostProducer] {
        const TxCoordinator::Context context = m_session.radioModel().captureTxMedia(hostProducer);
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, context] {
            audio->setHostMicrophoneContext(context);
        }, Qt::QueuedConnection);
    });

    // The radio always forces Opus on remote_audio_tx (SmartSDR v1.4.0.0).
    connect(&rm, &RadioModel::remoteTxStreamReady, this, [this](quint32 streamId) {
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, streamId] {
            audio->setRemoteTxStreamId(streamId);
            audio->setOpusTxEnabled(true);
        }, Qt::QueuedConnection);
        if (m_micCheckOpen) {
            startDeviceMicrophoneCapture();   // a TX tab shown before the stream came
        }
        emit transmitStateChanged();
    });
    connect(&rm, &RadioModel::txAudioStreamReady, this, [this](quint32 streamId) {
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, streamId] {
            audio->setTxStreamId(streamId);
            audio->setOpusTxEnabled(true);
        }, Qt::QueuedConnection);
    });
    connect(&rm.transmitModel(), &TransmitModel::micStateChanged, this, [this] {
        const QString mic = m_session.radioModel().transmitModel().micSelection();
        if (!mic.isEmpty() && mic != kDeviceMicSelection) {
            m_lastRadioMic = mic;
        }
        recheckConnectMic();
        defaultMicToDevice();
        // Keyed with one mic input and it changed (roadmap 246: PTT keys with
        // the radio's own microphone too): let go.
        if (m_pttHeld && m_session.radioModel().transmitModel().micSelection() != m_pttMicSelection) {
            releasePtt(QStringLiteral("mic input changed while keyed"));
        }
        emit transmitStateChanged();
    });
    // The station being worked in FT8 / FT4 is in the Log tab as soon as the
    // QSO starts (Sloan Davis), as the CW tab's pick is: lookup, worked
    // before, and the reports below.
    connect(this, &MobileEngine::digiChanged, this, [this] {
        if (!m_digiDx.isEmpty() && m_digiDx != m_digiDxLogged) {
            m_digiDxLogged = m_digiDx;
            qCInfo(lcMobile).noquote() << "log tab: the FTx QSO's call" << m_digiDx;
            setWorkedCall(m_digiDx);
        } else if (m_digiDx.isEmpty()) {
            m_digiDxLogged.clear();
        }
    });
    connect(&rm.transmitModel(), &TransmitModel::micInputListChanged, this, [this] {
        defaultMicToDevice();
        emit transmitStateChanged();
    });
    connect(&rm.transmitModel(), &TransmitModel::transmittingChanged, this, &MobileEngine::transmittingChanged);
    connect(&rm.transmitModel(), &TransmitModel::rfPowerChanged, this, &MobileEngine::rfPowerChanged);
    // Digital max (roadmap 37) also holds a power raised in a digital mode.
    connect(&rm.transmitModel(), &TransmitModel::rfPowerChanged, this, &MobileEngine::checkDigitalMax);
    // The radio's first report may be the value already held: no rfPowerChanged.
    connect(&rm.transmitModel(), &TransmitModel::powerProvenanceChanged, this, &MobileEngine::checkDigitalMax);
    // Roadmap 425: a club station's drive limit follows every change that can
    // move it (nothing runs while it is off).
    connect(&rm.transmitModel(), &TransmitModel::maxPowerLevelChanged, this, [this] { driveLimitCheck(QStringLiteral("max power")); });
    connect(&rm.transmitModel(), &TransmitModel::rfPowerChanged, this, [this] { driveLimitCheck(QStringLiteral("power")); });
    connect(&rm.transmitModel(), &TransmitModel::tunePowerChanged, this, [this] { driveLimitCheck(QStringLiteral("tune power")); });
    connect(this, &MobileEngine::deviceFlagsChanged, this, [this] { driveLimitCheck(QStringLiteral("amplifier")); });
    connect(this, &MobileEngine::slicesChanged, this, [this] { driveLimitCheck(QStringLiteral("TX slice")); });
    connect(this, &MobileEngine::connectionStateChanged, this, [this] { driveLimitCheck(QStringLiteral("connection")); });
    connect(&rm.transmitModel(), &TransmitModel::txFilterCutoffChanged, this, &MobileEngine::txFilterChanged);
    connect(&rm, &RadioModel::globalProfilesChanged, this, &MobileEngine::profilesChanged);
    connect(&rm, &RadioModel::memoryChanged, this, &MobileEngine::memoriesChanged);
    connect(&rm, &RadioModel::memoryRemoved, this, &MobileEngine::memoriesChanged);
    connect(&rm, &RadioModel::memoriesCleared, this, &MobileEngine::memoriesChanged);
    connect(&rm.tnfModel(), &TnfModel::tnfChanged, this, &MobileEngine::tnfsChanged);
    connect(&rm.tnfModel(), &TnfModel::tnfChanged, this, &MobileEngine::applyPendingTnf);
    connect(&rm.tnfModel(), &TnfModel::tnfRemoved, this, &MobileEngine::tnfsChanged);
    connect(&rm.tnfModel(), &TnfModel::globalEnabledChanged, this, &MobileEngine::tnfsChanged);
    connect(&rm.transmitModel(), &TransmitModel::profileListChanged, this, &MobileEngine::profilesChanged);
    connect(&rm.transmitModel(), &TransmitModel::micProfileListChanged, this, &MobileEngine::profilesChanged);
    connect(&rm.transmitModel(), &TransmitModel::stateChanged, this, &MobileEngine::profilesChanged);
    connect(&rm.transmitModel(), &TransmitModel::micStateChanged, this, &MobileEngine::profilesChanged);
    // Roadmap 143: a voice macro waiting for the radio's mic input to be
    // this device's goes once it is.
    connect(&rm.transmitModel(), &TransmitModel::micStateChanged, this, [this] {
        if (m_dvkMicPendingId > 0
            && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection) {
            const int id = m_dvkMicPendingId;
            m_dvkMicPendingId = 0;
            m_dvkMicTimer.stop();
            // The model takes the new input at once, before the command has
            // gone: keyed now, "xmit 1" reached the radio before "mic input
            // PC" (the test of 2026-11-22). A moment for the radio first,
            // also over SmartLink.
            QTimer::singleShot(400, this, [this, id] {
                if (m_connected && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection) {
                    dvkPlay(id);
                } else {
                    restoreDvkMic(QStringLiteral("the input changed meanwhile"));
                }
            });
        }
    });
    m_dvkMicTimer.setSingleShot(true);
    connect(&m_dvkMicTimer, &QTimer::timeout, this, [this] {
        if (m_dvkMicPendingId > 0) {
            qCInfo(lcMobile) << "voice macro: the radio did not switch its mic input in 3 s";
            setLastError(tr("The radio did not switch its microphone input for the voice macro."));
            restoreDvkMic(QStringLiteral("no answer"));
        }
    });
    connect(&rm.transmitModel(), &TransmitModel::micStateChanged, this, &MobileEngine::updateMicCheck);
    connect(&rm.transmitModel(), &TransmitModel::stateChanged, this, &MobileEngine::updateMicCheck);
    // VOX on or off, the transmit lock, CW: whether VOX holds the microphone.
    connect(&rm.transmitModel(), &TransmitModel::phoneStateChanged, this, &MobileEngine::updateMicCheck);
    connect(this, &MobileEngine::txLockChanged, this, &MobileEngine::updateMicCheck);
    connect(this, &MobileEngine::modeChanged, this, &MobileEngine::updateMicCheck);
    // The microphone kept open while the app is in front (roadmap 216) closes
    // in the background and opens again at the return.
    if (micAlwaysOpenHere()) {
        connect(qApp, &QGuiApplication::applicationStateChanged, this, &MobileEngine::updateMicCheck);
    }
    connect(&rm.equalizerModel(), &EqualizerModel::txStateChanged, this, &MobileEngine::eqChanged);
    connect(&rm.equalizerModel(), &EqualizerModel::rxStateChanged, this, &MobileEngine::eqChanged);
    connect(&rm.meterModel(), &MeterModel::micMetersChanged, this,
            [this](float micLevel, float, float micPeak, float compPeak) {
        // This device's microphone is metered from the sent audio instead.
        if (m_session.radioModel().transmitModel().micSelection() != kDeviceMicSelection) {
            m_micLevelDbfs = micLevel;
            m_micPeakDbfs = micPeak;
        }
        m_compressionDb = std::clamp(static_cast<double>(compPeak), 0.0, 25.0);
        noteTxMeters();
    });
    connect(&rm.meterModel(), &MeterModel::alcValueChanged, this,
            [this](float value, const QString& unit) {
        m_alcDbfs = value;
        m_alcAvailable = !unit.isEmpty();
        noteTxMeters();
    });
    connect(&rm.meterModel(), &MeterModel::hwTelemetryChanged, this,
            [this](float paTemp, float supplyVolts) {
        m_paTempC = paTemp;
        m_supplyVolts = supplyVolts;
        noteTxMeters();
    });
    // The radio's main fan (roadmap 213): looked at when the radio's list of
    // readings changes and once a second while connected.
    connect(&rm.meterModel(), &MeterModel::meterDefinitionChanged, this, [this](int) { refreshMainFan(); });
    connect(&rm.meterModel(), &MeterModel::meterRemoved, this, [this](int) { refreshMainFan(); });
    connect(&rm.meterModel(), &MeterModel::metersCleared, this, [this] { refreshMainFan(); });
    m_mainFanTimer.setInterval(1000);
    connect(&m_mainFanTimer, &QTimer::timeout, this, &MobileEngine::refreshMainFan);
    connect(&rm, &RadioModel::radioTransmittingChanged, this, [this] {
        checkTxFlags();
        emit txMetersChanged();
    });
    connect(&rm.transmitModel(), &TransmitModel::stateChanged, this, &MobileEngine::checkTxFlags);
    connect(&rm.transmitModel(), &TransmitModel::tuneChanged, this, &MobileEngine::checkTxFlags);
    connect(&rm.transmitModel(), &TransmitModel::moxChanged, this, &MobileEngine::checkTxFlags);
    connect(&rm.transmitModel(), &TransmitModel::interlockTimeoutChanged, this, &MobileEngine::pttLimitChanged);
    connect(&rm, &RadioModel::transmitTimedOut, this, &MobileEngine::radioTimedOut);
    connect(&rm.transmitModel(), &TransmitModel::transmittingChanged, this, &MobileEngine::checkTxFlags);
    connect(FramePacer::instance(), &FramePacer::tick, this, &MobileEngine::onFrameTick);
    // Tune, ATU and radio-side TX audio state.
    TransmitModel& tm = rm.transmitModel();
    connect(&tm, &TransmitModel::tuneChanged, this, &MobileEngine::tuneStateChanged);
    // A two-tone TUNE over: the radio's own tune mode back once the radio
    // has stopped transmitting it (its interlock). Not by the tune state:
    // the radio's answer to the mode change still says tune=0, and that
    // "off" put the mode back as the tune began (the first test), which a
    // FLEX ignores while it tunes.
    connect(&rm, &RadioModel::radioTransmittingChanged, this, [this, &tm](bool on) {
        if (m_twoToneRestoreMode.isEmpty()) {
            return;
        }
        if (on) {
            m_twoToneOn = true;
        } else if (m_twoToneOn) {
            m_twoToneOn = false;
            tm.setTuneMode(std::exchange(m_twoToneRestoreMode, QString()));
        }
    });
    connect(&tm, &TransmitModel::tuneAvailabilityChanged, this, &MobileEngine::tuneStateChanged);
    connect(&tm, &TransmitModel::tunePowerChanged, this, &MobileEngine::tuneStateChanged);
    connect(&tm, &TransmitModel::hasTunerChanged, this, &MobileEngine::atuChanged);
    connect(&tm, &TransmitModel::hasTunerMemoriesChanged, this, &MobileEngine::atuChanged);
    connect(&tm, &TransmitModel::atuStateChanged, this, [this] {
        const TransmitModel& t = m_session.radioModel().transmitModel();
        const auto status = t.atuStatus();
        // Roadmap 355 (Dean Landis II N7VBN): his logs had the ATU presses
        // but not one result, and a failed cycle showed only on the TX tab.
        // Every status change goes to the log with the frequency and the last
        // SWR, and a failure is said in the display's notice (as 349's).
        if (int(status) != m_atuLoggedStatus) {
            const int was = m_atuLoggedStatus;
            m_atuLoggedStatus = int(status);
            static const char* const names[] = {"none", "not started", "tuning", "bypass", "tuned", "OK",
                                                "failed, bypassed", "failed", "aborted", "bypassed by hand"};
            const int i = int(status);
            const QString swr = m_atuCycleSwr >= 1.0 ? QStringLiteral("SWR %1").arg(m_atuCycleSwr, 0, 'f', 2) : QString();
            qCInfo(lcMobile).noquote() << "ATU:" << (i >= 0 && i < 10 ? names[i] : "?") << "at"
                                       << QString::number(t.transmitFreq(), 'f', 6) << "MHz" << swr
                                       << (t.memoriesEnabled() ? "(memories on)" : "");
            if (status == ATUStatus::InProgress) {
                m_atuCycleSwr = 0.0;
                m_atuSamples.clear();
                m_atuCycleStartMs = QDateTime::currentMSecsSinceEpoch();
                m_tuneCarrierHadAtu = true;
            } else if (was == int(ATUStatus::InProgress)) {
                logAtuCycle(t, int(status));
            }
            // Roadmap 516: the SWR sweep and ATU pre-tune say each point's
            // result themselves; a failed point is not an error notice there.
            if ((status == ATUStatus::Fail || status == ATUStatus::FailBypass) && was >= 0
                && m_swpIndex < 0 && m_ptIndex < 0) {
                setLastError(swr.isEmpty()
                                 ? tr("ATU: the tune failed: no match on this frequency.")
                                 : tr("ATU: the tune failed (%1): no match on this frequency.").arg(swr));
            }
        }
        if (status == ATUStatus::Successful || status == ATUStatus::OK) {
            m_atuTunedFreqMhz = t.transmitFreq();
        } else if (status == ATUStatus::Bypass
                   || status == ATUStatus::ManualBypass) {
            m_atuTunedFreqMhz = -1.0;
        }
        emit atuChanged();
    });
    // Roadmap 491: a TUNE carrier's SWR and power, with the ATU as it stood
    // (bypassed: the antenna alone), unless an ATU cycle ran in it (that one
    // has its own line).
    connect(&tm, &TransmitModel::tuneChanged, this, [this](bool tuning) {
        const TransmitModel& t = m_session.radioModel().transmitModel();
        if (tuning) {
            m_tuneCarrierOn = true;
            m_tuneCarrierHadAtu = t.atuStatus() == ATUStatus::InProgress;
            m_tuneSamples.clear();
            return;
        }
        if (!m_tuneCarrierOn) {
            return;
        }
        m_tuneCarrierOn = false;
        double peakW = 0.0;
        for (const QPointF& p : std::as_const(m_tuneSamples)) {
            peakW = std::max(peakW, p.x());
        }
        // The carrier's SWR: the median of the readings near its full power.
        QList<double> near;
        for (const QPointF& p : std::as_const(m_tuneSamples)) {
            if (p.x() >= 0.8 * peakW) {
                near << p.y();
            }
        }
        if (m_tuneCarrierHadAtu || near.isEmpty()) {
            return;
        }
        std::sort(near.begin(), near.end());
        const double carrierSwr = near.at(near.size() / 2);
        const auto status = t.atuStatus();
        const QString atu = !t.hasTuner() ? QStringLiteral("no ATU")
            : (!t.atuEnabled() || status == ATUStatus::Bypass || status == ATUStatus::ManualBypass
               || status == ATUStatus::FailBypass) ? QStringLiteral("ATU bypassed: the antenna alone")
            : (status == ATUStatus::Successful || status == ATUStatus::OK) ? QStringLiteral("ATU in line, tuned")
            : QStringLiteral("ATU in line");
        qCInfo(lcMobile).noquote() << QStringLiteral("TUNE carrier: %1 MHz, SWR %2 at %3 W (%4)")
                                          .arg(QString::number(t.transmitFreq(), 'f', 6))
                                          .arg(carrierSwr, 0, 'f', 2)
                                          .arg(qRound(peakW))
                                          .arg(atu);
    });
    connect(&tm, &TransmitModel::micStateChanged, this, &MobileEngine::txAudioChanged);
    connect(&tm, &TransmitModel::phoneStateChanged, this, &MobileEngine::phoneChanged);
    DvkModel& dvk = rm.dvkModel();
    connect(&dvk, &DvkModel::recordingChanged, this, &MobileEngine::dvkChanged);
    connect(&dvk, &DvkModel::recordingsLoaded, this, &MobileEngine::dvkChanged);
    connect(&dvk, &DvkModel::licenseRefusedChanged, this, &MobileEngine::dvkChanged);
    connect(&rm, &RadioModel::licenseFeaturesChanged, this, &MobileEngine::dvkChanged);
    // Roadmap 416: the SmartSDR+ noise filters dim or wake with the licence.
    connect(&rm, &RadioModel::licenseFeaturesChanged, this, &MobileEngine::dspChanged);
    // Each license feature the radio reports goes to the log when it comes
    // and when it changes (on / off and why: built_in, license_file, plus,
    // ea), and the subscription, so a tester's log tells what the radio
    // allows (roadmap 53: the radio's DVK used without SmartSDR+). Not the
    // radio_id.
    connect(&rm, &RadioModel::licenseFeaturesChanged, this, [this] {
        const RadioModel& r = m_session.radioModel();
        QStringList names = r.licenseFeatureNames();
        if (names.isEmpty()) {
            m_loggedLicenseFeatures.clear();
            return;
        }
        names.sort();
        for (const QString& name : names) {
            const LicenseFeatureState f = r.licenseFeature(name);
            const QString state = QStringLiteral("%1 (%2)").arg(f.enabled ? QStringLiteral("on") : QStringLiteral("off"), f.reason);
            if (m_loggedLicenseFeatures.value(name) != state) {
                m_loggedLicenseFeatures.insert(name, state);
                qCInfo(lcMobile).noquote() << "radio license feature" << name << state;
            }
        }
    });
    connect(&rm, &RadioModel::infoChanged, this, [this] {
        const RadioModel& r = m_session.radioModel();
        if (r.licenseSubscription().isEmpty()) {
            return;
        }
        const QString sub = r.licenseExpirationDate().isEmpty()
                                ? r.licenseSubscription()
                                : QStringLiteral("%1 until %2").arg(r.licenseSubscription(), r.licenseExpirationDate());
        if (sub != m_loggedLicenseSubscription) {
            m_loggedLicenseSubscription = sub;
            qCInfo(lcMobile).noquote() << "radio license:" << sub;
        }
    });
    connect(&dvk, &DvkModel::commandFailed, this, [this](const QString& verb, int id, uint, const QString& message) {
        qCWarning(lcMobile).noquote() << QStringLiteral("DVK %1 slot %2 refused: %3").arg(verb).arg(id).arg(message);
        setLastError(tr("Voice keyer: %1").arg(message));
    });
    connect(&dvk, &DvkModel::statusChanged, this, [this](DvkModel::Status status, int id) {
        // The radio records the selected mic input, which is this device:
        // the microphone streams for as long as the radio records.
        if (status != DvkModel::Recording && m_dvkRecordingMic) {
            m_dvkRecordingMic = false;
            if (!m_pttHeld) {
                stopDeviceMicrophoneCapture();
                duckReceive(false, "voice keyer recorded");
            }
            const TxSendStats& st = *m_txSendStats;
            qCInfo(lcMobile).noquote() << QStringLiteral("DVK recorded slot %1: %2 mic packets sent, %3 stopped by the fence")
                                              .arg(m_dvkRecordSlot).arg(static_cast<int>(st.packets))
                                              .arg(static_cast<int>(st.fenced));
        }
        qCInfo(lcMobile) << "DVK" << dvkStateName(status) << "slot" << id;
        if (m_repeatSending && m_repeatKind == QLatin1String("voice") && status != DvkModel::Playback) {
            scheduleMacroRepeat();
        }
        emit dvkChanged();
    });
    connect(&rm.meterModel(), &MeterModel::txMetersChanged, this,
            [this](float fwdPower, float swr, bool swrValid) {
        m_forwardPowerW = fwdPower;
        m_pttPeakW = std::max(m_pttPeakW, double(fwdPower));
        static const bool edges = qEnvironmentVariableIsSet("OKSASDR_TEST_POWER_EDGES");
        static bool up = false;
        if (edges && up != (fwdPower > 0.5f)) {   // a test's: when the voice comes out and ends
            up = !up;
            qCInfo(lcMobile).noquote() << "test: power" << (up ? "up" : "down") << QString::number(fwdPower, 'f', 1);
        }
        driveLimitWatchPower(fwdPower);  // roadmap 425's guard
        // Roadmap 355: the SWR the ATU's cycle ended on, read while the
        // carrier is up (the meter falls to 1.0 once it stops).
        if (swrValid && fwdPower > 0.5f && radioTransmitting()
            && m_session.radioModel().transmitModel().atuStatus() == ATUStatus::InProgress) {
            m_atuCycleSwr = swr;
            if (m_atuSamples.size() < 2000) {
                m_atuSamples << QPointF(fwdPower, swr);  // roadmap 491
            }
        } else if (swrValid && fwdPower > 0.5f && radioTransmitting() && m_tuneCarrierOn
                   && m_tuneSamples.size() < 2000) {
            m_tuneSamples << QPointF(fwdPower, swr);
        }
        // The log's TX power: peaks over each transmission, kept at its end.
        if (radioTransmitting()) {
            m_txPeakOn = true;
            m_txPeakRadioW = std::max(m_txPeakRadioW, double(fwdPower));
            if (linkedAmpOperating()) {
                m_txPeakAmpW = std::max(m_txPeakAmpW, linkedAmpForwardW());
            }
        } else if (m_txPeakOn) {
            m_txPeakOn = false;
            if (m_txPeakRadioW > 0.5 || m_txPeakAmpW > 0.5) {
                m_lastTxRadioW = m_txPeakRadioW;
                m_lastTxAmpW = m_txPeakAmpW;
                m_lastTxEndMs = QDateTime::currentMSecsSinceEpoch();
            }
            m_txPeakRadioW = 0.0;
            m_txPeakAmpW = 0.0;
        }
        if (m_digiTransmitting) {
            m_digiTxPeakW = std::max(m_digiTxPeakW, double(fwdPower));
            if (swrValid) {
                m_digiTxPeakSwr = std::max(m_digiTxPeakSwr, double(swr));
            }
        }
        m_swr = swr;
        m_swrValid = swrValid;
        noteTxMeters();
    });
    connect(&rm, &RadioModel::capabilitiesChanged, this, &MobileEngine::applyTxAudioCapabilities);
    // Ask for microphone permission as soon as transmitting from this device
    // is possible, so the iOS prompt never interrupts a PTT press. Asking
    // does not open the microphone.
    connect(this, &MobileEngine::transmitStateChanged, this, [this] {
        if (transmitAvailable()) {
            ensureMicrophonePermission();
        }
    });
    wireTxPacketSink();
}

void MobileEngine::wireTxPacketSink()
{
    disconnect(m_txSinkConnection);
    PanadapterStream* ps = m_session.radioModel().panStream();
    if (!ps) {
        return;
    }
    // Every TX packet passes the coordinator's dispatch fence before it
    // reaches the radio; a stale or revoked context sends nothing.
    m_txSinkConnection = connect(m_audio, &AudioEngine::txPacketReady, ps,
        [ps, stats = m_txSendStats](const QByteArray& packet, const TxCoordinator::Context& context) {
            const qint64 now = TxCoordinator::monotonicMs();
            const TxCoordinator::Dispatch dispatch = context.beginDispatch(now);
            if (dispatch && !stats->shut) {
                ps->sendToRadio(packet);
                const qint64 last = stats->lastMs.exchange(now);
                if (last > 0) {
                    const qint64 gap = now - last;
                    if (gap > stats->maxGapMs) {
                        stats->maxGapMs = gap;
                    }
                } else {
                    stats->firstMs = now;
                }
                ++stats->packets;
                stats->bytes += packet.size();
            } else {
                ++stats->fenced;
            }
        });
}

void MobileEngine::applyTxAudioCapabilities(bool connected, const RadioCapabilities& caps)
{
    m_caps = caps;
    const bool pcAudioRequired = caps.takesTxAudioOverSeam && caps.canTransmit && caps.hostModulates;
    const bool pcAudioEnabled = pcAudioRequired
        || AppSettings::instance().value(QStringLiteral("PcAudioEnabled"), QStringLiteral("True")).toString()
               == QLatin1String("True");
    RadioModel& rm = m_session.radioModel();
    if (!m_microphoneProducer.valid()) {
        m_microphoneProducer = rm.registerTxProducer(m_audio, true);
    }
    const TxCoordinator::Context microphone = connected
        ? rm.captureTxMedia(m_microphoneProducer) : TxCoordinator::Context{};
    AudioEngine* audio = m_audio;
    const QHostAddress address = rm.radioAddress();
    QMetaObject::invokeMethod(audio, [audio, connected, caps, pcAudioEnabled, address, microphone] {
        audio->setMicrophoneContext(microphone);
        audio->applyBackendAudioCapabilities(connected, caps, pcAudioEnabled, address);
    });
    if (connected) {
        rm.notePcAudioEnabled(pcAudioEnabled);
    }
    emit transmitStateChanged();
}

bool MobileEngine::ensureMicrophonePermission()
{
    QMicrophonePermission permission;
    auto request = [this, &permission] {
        qCInfo(lcMobile) << "asking for the microphone";
        qApp->requestPermission(permission, this, [this](const QPermission& result) {
            qCInfo(lcMobile) << "microphone" << (result.status() == Qt::PermissionStatus::Granted ? "allowed" : "refused");
            if (result.status() != Qt::PermissionStatus::Granted) {
                setLastError(tr("Microphone access is off. Allow it in Settings to transmit."));
            } else if (micAlwaysOpenHere()) {
                // Allowed now: the microphone that stays open opens (roadmap 216).
                QMetaObject::invokeMethod(this, [this] { updateMicCheck(); }, Qt::QueuedConnection);
            }
        });
    };
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Granted:
        return true;
    case Qt::PermissionStatus::Denied:
#ifdef Q_OS_ANDROID
        // Android cannot tell "never asked" from "refused" (a fresh install
        // reads Denied): ask. The system shows its dialog again unless the
        // user chose "Don't ask again"; then the refusal comes straight back.
        request();
#else
        setLastError(tr("Microphone access is off. Allow it in Settings to transmit."));
#endif
        return false;
    case Qt::PermissionStatus::Undetermined:
        if (!m_micPermissionRequested) {
            m_micPermissionRequested = true;
            request();
        }
        return false;
    }
    return false;
}

void MobileEngine::startDeviceMicrophoneCapture()
{
    // The microphone is open only while PTT is held.
    if (!ensureMicrophonePermission()) {
        return;
    }
    // Make sure the play-and-record session is active before the input opens
    // (it can be lost to another app or an interruption).
    configureAudioSession();
    const float gainDb = float(micGainDb());
    const QHostAddress address = m_session.radioModel().radioAddress();
    AudioEngine* audio = m_audio;
    const std::shared_ptr<std::atomic<quint64>> stops = m_micStopSeq;
    const quint64 stopsAtStart = stops->load();
    QMetaObject::invokeMethod(audio, [audio, gainDb, address, stops, stopsAtStart] {
        // Stopped before this start came up (both run here in order): the
        // microphone stays closed rather than open and shut at once.
        if (stops->load() != stopsAtStart) {
            qCInfo(lcMobile) << "mic capture: not opened, stopped before it could open (a short press)";
            return;
        }
        audio->setPcMicGainDb(gainDb);
#ifdef Q_OS_ANDROID
        // Open already (it stays open the whole time, roadmap 216): moved to
        // the default input if that is another device by now, so that a PTT
        // press finds the microphone where one opened at the press would be
        // (a Bluetooth headset switched on after connecting is not the route
        // until the first transmission has been made through it).
        if (audio->isTxStreaming()) {
            audio->reseatTxOnDefaultInput();
        }
#endif
        // Roadmap 596 (Manoj VU2CPL, a Mac): open since the connect, the
        // microphone had no block to give at the press, the whole over went
        // out empty, and the next one had sound once it had been closed and
        // opened. An open microphone gives a block every few ms, in receive
        // too: one that has given none for a second is opened again here.
        const qint64 lastBlock = audio->txMicLastMs();
        const qint64 silentMs = lastBlock > 0 ? TxCoordinator::monotonicMs() - lastBlock : 0;
        if (audio->isTxStreaming() && silentMs > 1000) {
            qCWarning(lcMobile) << "mic capture: open, but no sound from it for" << silentMs
                                << "ms: opened again (roadmap 596)";
            audio->stopTxStream();
        }
        if (!audio->isTxStreaming() && audio->hasAnyTxStream()) {
            audio->startTxStream(address, kRadioTxAudioPort);
        }
        // For the Log page: why PTT might carry no audio.
        qCInfo(lcMobile).noquote()
            << QStringLiteral("mic capture: streaming=%1 remoteTx=0x%2 daxTx=0x%3 gain=%4")
                   .arg(audio->isTxStreaming() ? 1 : 0)
                   .arg(QString::number(audio->remoteTxStreamId(), 16))
                   .arg(QString::number(audio->txStreamId(), 16))
                   .arg(QStringLiteral("%1 dB").arg(gainDb, 0, 'f', 0));
    }, Qt::QueuedConnection);
}

void MobileEngine::stopDeviceMicrophoneCapture(bool force)
{
    if (m_micCheckOpen && !force) {
        return;   // a shown TX tab keeps metering it
    }
    m_micStopSeq->fetch_add(1);
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio] {
        if (audio->isTxStreaming()) {
            audio->stopTxStream();
        }
    }, Qt::QueuedConnection);
}

void MobileEngine::sampleThreads(quint64 elapsedUs)
{
#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID)
    // /proc/self/task/<tid>/stat: utime and stime (fields 14 and 15, clock
    // ticks) after the name in parentheses; the name also from "comm".
    static const long ticksPerSecond = sysconf(_SC_CLK_TCK);
    QHash<int, quint64> now;
    QList<QPair<double, QString>> busy;
    const QDir tasks(QStringLiteral("/proc/self/task"));
    for (const QString& entry : tasks.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile stat(tasks.filePath(entry + QStringLiteral("/stat")));
        if (!stat.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QByteArray line = stat.readAll();
        const int open = line.indexOf('(');
        const int close = line.lastIndexOf(')');
        if (open < 0 || close < open) {
            continue;
        }
        const QList<QByteArray> fields = line.mid(close + 2).split(' ');
        if (fields.size() < 13) {
            continue;
        }
        // After ")": state is field 3, so utime (14) and stime (15) sit at 11 and 12.
        const quint64 ticks = fields.at(11).toULongLong() + fields.at(12).toULongLong();
        const int tid = entry.toInt();
        now.insert(tid, ticks);
        const auto before = m_threadTicks.constFind(tid);
        if (before == m_threadTicks.constEnd() || ticks < *before || elapsedUs == 0 || ticksPerSecond <= 0) {
            continue;
        }
        const double percent = 100.0 * double(ticks - *before) / double(ticksPerSecond) * 1e6 / double(elapsedUs);
        if (percent >= 1.0) {
            // The main thread carries the process name: call it what it is.
            QString name = tid == int(getpid()) ? QStringLiteral("UI") : QString::fromUtf8(line.mid(open + 1, close - open - 1));
            if (name == QLatin1String("QSGRenderThread")) {
                name = QStringLiteral("render");
            }
            // Roadmap 384: where the audio thread last ran (field 39) and
            // that core's clock now and at most, to tell a small core at a
            // low clock from a big one.
            if (name == QLatin1String("AudioEngine") && fields.size() > 36) {
                const int cpu = fields.at(36).toInt();
                auto readKHz = [cpu](const char* file) {
                    QFile f(QStringLiteral("/sys/devices/system/cpu/cpu%1/cpufreq/%2").arg(cpu).arg(QLatin1String(file)));
                    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toLongLong() : 0LL;
                };
                const long long cur = readKHz("scaling_cur_freq");
                const long long max = readKHz("cpuinfo_max_freq");
                name += cur > 0 && max > 0
                    ? QStringLiteral(" (cpu %1, %2 of %3 GHz)").arg(cpu).arg(cur / 1e6, 0, 'f', 2).arg(max / 1e6, 0, 'f', 2)
                    : QStringLiteral(" (cpu %1)").arg(cpu);
            }
            busy.append({percent, name});
        }
    }
    m_threadTicks = now;
    std::sort(busy.begin(), busy.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    m_busyThreads.clear();
    for (int i = 0; i < busy.size() && i < 4; ++i) {
        m_busyThreads << QStringLiteral("%1 %2 %").arg(busy.at(i).second).arg(qRound(busy.at(i).first));
    }
#else
    Q_UNUSED(elapsedUs);
#endif
}

bool MobileEngine::windowUnderBars() const
{
#ifdef Q_OS_ANDROID
    return QNativeInterface::QAndroidApplication::sdkVersion() >= 35;
#else
    return false;
#endif
}

bool MobileEngine::micMeterLive() const
{
    if (!m_connected) {
        return false;
    }
    return m_session.radioModel().transmitModel().micSelection() != kDeviceMicSelection || radioTransmitting()
        || m_micCheckOpen;
}

void MobileEngine::noteTxMeters()
{
    checkTxFlags();
    m_txMetersPending = true;
    FramePacer::instance()->requestTick();
}

void MobileEngine::onFrameTick()
{
    if (m_sMeterPending) {
        m_sMeterPending = false;
        emit sMeterChanged();
    }
    if (m_txMetersPending) {
        m_txMetersPending = false;
        emit txMetersChanged();
    }
    if (m_pgxlReadingPending) {
        m_pgxlReadingPending = false;
        emit pgxlChanged();
    }
    if (m_tgxlReadingPending) {
        m_tgxlReadingPending = false;
        emit tgxlChanged();
    }
}

void MobileEngine::watchMicLevel(QObject* watcher, bool on)
{
    if (!watcher) {
        return;
    }
    if (on && !m_micLevelWatchers.contains(watcher)) {
        m_micLevelWatchers.append(watcher);
        connect(watcher, &QObject::destroyed, this, [this, watcher] {
            m_micLevelWatchers.removeAll(watcher);
            updateTxVoiceNeed();
        });
    } else if (!on && m_micLevelWatchers.removeAll(watcher) > 0) {
        disconnect(watcher, &QObject::destroyed, this, nullptr);
    }
    updateTxVoiceNeed();
}

void MobileEngine::updateTxVoiceNeed()
{
    if (!m_audio) {
        return;
    }
    // To the radio: from a press here on (before the radio is asked to key,
    // so the audio is on its way when it does) until the radio says it has
    // stopped; whenever the radio transmits (its own PTT input, another
    // program keying it with this microphone); and the whole time with VOX
    // on, whose keying listens to this audio.
    const bool send = !micIdleInReceiveHere() || m_pttHeld || m_voxMicOpen || radioTransmitting();
    const AudioEngine::TxVoiceNeed need = send ? AudioEngine::TxVoiceNeed::Send
        : m_micLevelWatchers.isEmpty() ? AudioEngine::TxVoiceNeed::None : AudioEngine::TxVoiceNeed::Meter;
    if (static_cast<int>(need) == m_txVoiceNeedSet) {
        return;
    }
    m_txVoiceNeedSet = static_cast<int>(need);
    m_audio->setTxVoiceNeed(need);
    // In the log: what holds in receive, once it has held a second (roadmap
    // 441): with CW break-in each return to receive took the Mic meter's
    // watcher away and back within 10 ms, two lines per element (the
    // Windows preview, 2026-12-18: 230 lines in 3 minutes of CWX).
    if (!m_txVoiceLogTimer) {
        m_txVoiceLogTimer = new QTimer(this);
        m_txVoiceLogTimer->setSingleShot(true);
        m_txVoiceLogTimer->setInterval(1000);
        connect(m_txVoiceLogTimer, &QTimer::timeout, this, &MobileEngine::logTxVoiceRest);
    }
    m_txVoiceLogTimer->start();
}

void MobileEngine::logTxVoiceRest()
{
    // An over has its own lines (PTT keyed / released).
    const bool send = !micIdleInReceiveHere() || m_pttHeld || m_voxMicOpen || radioTransmitting();
    const int rest = !micIdleInReceiveHere() ? 3 : m_voxMicOpen ? 2 : m_micLevelWatchers.isEmpty() ? 0 : 1;
    if (rest != m_txVoiceRestLogged && (!send || rest >= 2)) {
        m_txVoiceRestLogged = rest;
        qCInfo(lcMobile) << (rest == 3   ? "microphone audio: sent to the radio the whole time (OKSASDR_TEST_MIC_IDLE=0)"
                             : rest == 2 ? "microphone audio: sent to the radio the whole time (VOX is on and listens to it)"
                             : rest == 1 ? "microphone audio in receive: measured for the Mic meter, not sent"
                                         : "microphone audio in receive: not processed, not sent");
    }
}

void MobileEngine::checkTxFlags()
{
    updateTxVoiceNeed();
    const bool tx = radioTransmitting();
    const bool vox = voxHoldsMicrophone();
    const bool live = micMeterLive();
    if (tx != m_flagRadioTx || vox != m_flagVoxMic || live != m_flagMicLive) {
        m_flagRadioTx = tx;
        m_flagVoxMic = vox;
        m_flagMicLive = live;
        emit txFlagsChanged();
    }
}

void MobileEngine::holdMicCheck(QObject* holder, bool on)
{
    if (!holder) {
        return;
    }
    if (on && !m_micCheckHolders.contains(holder)) {
        m_micCheckHolders.append(holder);
        connect(holder, &QObject::destroyed, this, [this, holder] {
            m_micCheckHolders.removeAll(holder);
            updateMicCheck();
        });
    } else if (!on) {
        m_micCheckHolders.removeAll(holder);
        disconnect(holder, &QObject::destroyed, this, nullptr);
    }
    updateMicCheck();
}

void MobileEngine::updateMicCheck()
{
    const TransmitModel& tm = m_session.radioModel().transmitModel();
    // One microphone: with the radio that has TX (413 a).
    const bool deviceMic = m_connected && m_txHere && tm.micSelection() == kDeviceMicSelection;
    // VOX with this device's microphone (roadmap 19): the radio's VOX keys on
    // what the PC input brings, so the microphone streams while VOX is on;
    // not in CW (the radio's VOX is for voice), not in standby (the transmit
    // lock: nothing may key), not without transmit (an RX-only radio).
    const bool vox = deviceMic && m_caps.canTransmit && tm.voxEnable() && !cwMode() && !txLocked();
    // The Mic meter's check: never while VOX is on (speech would key it).
    const bool meter = deviceMic && !m_micCheckHolders.isEmpty() && !tm.voxEnable();
    // Held for a Bluetooth headset's call link (Android, the app in front;
    // headsetKeeperTick): the same open microphone as the meter's.
    const bool link = deviceMic && m_headsetMicHold && !tm.voxEnable();
    // Open the whole time the app is connected and in front (roadmap 216): as
    // the other Flex programs keep it, so that the level and the microphone's
    // audio chain can be set without transmitting; the radio transmits only at
    // PTT all the same. On every device (the user, 2026-11-26: with the
    // microphone always open, the TX and eSSB tabs' own opening of it is
    // needless and may even cause trouble as it is; now a tab changes
    // nothing, and no microphone opens or closes in the middle of listening).
    // Only once the microphone has been allowed: this reason alone never asks
    // for it, so a listener is not asked at the first connect. Not in the
    // background: nothing is keyed there, and iOS would show the app
    // recording all the time. On Android not while a Bluetooth headset is the
    // route (the headset's keeper holds its microphone for the link and lets
    // it go for a round of its own), and not during a phone call.
    bool always = deviceMic && micAlwaysOpenHere() && m_caps.canTransmit && !tm.voxEnable() && appInFrontForMic()
                  && qApp->checkPermission(QMicrophonePermission{}) == Qt::PermissionStatus::Granted;
#ifdef Q_OS_ANDROID
    always = always && !headsetInUse() && !m_phoneCall;
#endif
    const bool want = vox || meter || link || always;
    if (want == m_micCheckOpen && vox == m_voxMicOpen) {
        return;
    }
    if (want && !m_micCheckOpen) {
        if (!ensureMicrophonePermission()) {
            return;   // asked; the next time the tab shows or VOX goes on it opens
        }
        m_micLevelDbfs = -100.0;
        m_micPeakDbfs = -100.0;
        startDeviceMicrophoneCapture();
        m_micCheckOpen = true;
    } else if (!want && m_micCheckOpen) {
        m_micCheckOpen = false;
        if (!m_pttHeld && !m_dvkRecordingMic && m_voiceState == QLatin1String("idle")) {
            stopDeviceMicrophoneCapture();
        }
    }
    m_voxMicOpen = vox;
    qCInfo(lcMobile) << (vox      ? "mic check: microphone open for VOX (it streams to the radio, whose VOX keys on it)"
                         : meter  ? "mic check: microphone open for the Mic meter"
                         : link   ? "mic check: microphone held open for the Bluetooth headset's call link"
                         : always ? "mic check: microphone open while the app is connected and in front"
                                  : "mic check: microphone closed");
    checkTxFlags();
    emit txMetersChanged();
}

namespace {
// The app's EQ layout on the client TX EQ: a low cut, a bass shelf and a
// presence peak (the radio's own 8-band TX EQ is in the Audio tab).
constexpr float kBassHz = 250.0f;
constexpr float kPresenceHz = 2000.0f;
bool isAppEqLayout(const ClientEq& eq)
{
    return eq.activeBandCount() >= 3 && eq.band(0).type == ClientEq::FilterType::HighPass
        && eq.band(1).type == ClientEq::FilterType::LowShelf && eq.band(2).type == ClientEq::FilterType::Peak;
}
void ensureAppEqLayout(ClientEq& eq)
{
    if (isAppEqLayout(eq)) {
        return;
    }
    ClientEq::BandParams lowCut;
    lowCut.type = ClientEq::FilterType::HighPass;
    lowCut.freqHz = 100.0f;
    lowCut.enabled = false;
    lowCut.slopeDbPerOct = 12;
    ClientEq::BandParams bass;
    bass.type = ClientEq::FilterType::LowShelf;
    bass.freqHz = kBassHz;
    ClientEq::BandParams presence;
    presence.type = ClientEq::FilterType::Peak;
    presence.freqHz = kPresenceHz;
    presence.q = 1.0f;
    eq.setBand(0, lowCut);
    eq.setBand(1, bass);
    eq.setBand(2, presence);
    eq.setActiveBandCount(3);
}
} // namespace

namespace {
// The TX chain's stages as eSSB names them (the order list in txChain).
QString txStageKey(AudioEngine::TxChainStage stage)
{
    switch (stage) {
    case AudioEngine::TxChainStage::Gate: return QStringLiteral("gate");
    case AudioEngine::TxChainStage::Eq: return QStringLiteral("eq");
    case AudioEngine::TxChainStage::DeEss: return QStringLiteral("deess");
    case AudioEngine::TxChainStage::Comp: return QStringLiteral("comp");
    case AudioEngine::TxChainStage::Tube: return QStringLiteral("tube");
    case AudioEngine::TxChainStage::Enh: return QStringLiteral("exc");
    case AudioEngine::TxChainStage::Reverb: return QStringLiteral("reverb");
    case AudioEngine::TxChainStage::Delay: return QStringLiteral("delay");
    case AudioEngine::TxChainStage::None: break;
    }
    return {};
}

AudioEngine::TxChainStage txStageFromKey(const QString& key)
{
    for (AudioEngine::TxChainStage stage :
         {AudioEngine::TxChainStage::Gate, AudioEngine::TxChainStage::Eq, AudioEngine::TxChainStage::DeEss,
          AudioEngine::TxChainStage::Comp, AudioEngine::TxChainStage::Tube, AudioEngine::TxChainStage::Enh,
          AudioEngine::TxChainStage::Reverb, AudioEngine::TxChainStage::Delay}) {
        if (txStageKey(stage) == key) {
            return stage;
        }
    }
    return AudioEngine::TxChainStage::None;
}
} // namespace

QVariantMap MobileEngine::txChain() const
{
    ClientGate* gate = m_audio->clientGateTx();
    ClientComp* comp = m_audio->clientCompTx();
    ClientEq* eq = m_audio->clientEqTx();
    if (!gate || !comp || !eq) {
        return {};
    }
    const bool ours = isAppEqLayout(*eq);
    QVariantMap map{
        {QStringLiteral("gateOn"), gate->isEnabled()},
        {QStringLiteral("gateThreshold"), gate->thresholdDb()},
        {QStringLiteral("eqOn"), eq->isEnabled()},
        {QStringLiteral("lowCut"), ours && eq->band(0).enabled ? qRound(eq->band(0).freqHz) : 0},
        {QStringLiteral("bass"), ours ? eq->band(1).gainDb : 0.0f},
        {QStringLiteral("presence"), ours ? eq->band(2).gainDb : 0.0f},
        {QStringLiteral("compOn"), comp->isEnabled()},
        {QStringLiteral("compThreshold"), comp->thresholdDb()},
        {QStringLiteral("compRatio"), comp->ratio()},
        {QStringLiteral("compMakeup"), comp->makeupDb()},
    };
    // The desktop's other TX stages, and the chain's order.
    if (ClientDeEss* deess = m_audio->clientDeEssTx()) {
        map.insert(QStringLiteral("deessOn"), deess->isEnabled());
        map.insert(QStringLiteral("deessThreshold"), deess->thresholdDb());
        map.insert(QStringLiteral("deessFreq"), qRound(deess->frequencyHz()));
    }
    if (ClientTube* tube = m_audio->clientTubeTx()) {
        map.insert(QStringLiteral("tubeOn"), tube->isEnabled());
        map.insert(QStringLiteral("tubeModel"), static_cast<int>(tube->model()));
        map.insert(QStringLiteral("tubeDrive"), tube->driveDb());
        map.insert(QStringLiteral("tubeMix"), qRound(tube->dryWet() * 100.0f));
    }
    if (ClientPudu* exc = m_audio->clientPuduTx()) {
        map.insert(QStringLiteral("excOn"), exc->isEnabled());
        map.insert(QStringLiteral("excMode"), static_cast<int>(exc->mode()));
        map.insert(QStringLiteral("excAir"), exc->dooHarmonicsDb());
        map.insert(QStringLiteral("excBass"), exc->pooDriveDb());
    }
    if (ClientReverb* reverb = m_audio->clientReverbTx()) {
        map.insert(QStringLiteral("reverbOn"), reverb->isEnabled());
        map.insert(QStringLiteral("reverbMix"), qRound(reverb->mix() * 100.0f));
        map.insert(QStringLiteral("reverbDecay"), reverb->decayS());
    }
    // The short delay (595): delayMode 0 OFF, 1 a few copies, 2 one;
    // delayFilter the copies' low-pass in Hz.
    if (ClientDelay* delay = m_audio->clientDelayTx()) {
        map.insert(QStringLiteral("delayOn"), delay->isEnabled());
        map.insert(QStringLiteral("delayTime"), qRound(delay->timeMs()));
        map.insert(QStringLiteral("delayLevel"), qRound(delay->mix() * 100.0f));
        map.insert(QStringLiteral("delayMode"), static_cast<int>(delay->mode()));
        map.insert(QStringLiteral("delayFilter"), qRound(delay->filterHz()));
    }
    QStringList order;
    for (AudioEngine::TxChainStage stage : m_audio->txChainStages()) {
        order << txStageKey(stage);
    }
    order.removeAll(QString());
    map.insert(QStringLiteral("order"), order);
    return map;
}

void MobileEngine::setTxChain(const QString& key, const QVariant& value)
{
    ClientGate* gate = m_audio->clientGateTx();
    ClientComp* comp = m_audio->clientCompTx();
    ClientEq* eq = m_audio->clientEqTx();
    if (!gate || !comp || !eq) {
        return;
    }
    const float v = value.toFloat();
    if (key == QLatin1String("gateOn")) {
        gate->setEnabled(value.toBool());
    } else if (key == QLatin1String("gateThreshold")) {
        gate->setThresholdDb(std::clamp(v, -80.0f, 0.0f));
    } else if (key == QLatin1String("compOn")) {
        comp->setEnabled(value.toBool());
    } else if (key == QLatin1String("compThreshold")) {
        comp->setThresholdDb(std::clamp(v, -60.0f, 0.0f));
    } else if (key == QLatin1String("compRatio")) {
        comp->setRatio(std::clamp(v, 1.0f, 20.0f));
    } else if (key == QLatin1String("compMakeup")) {
        comp->setMakeupDb(std::clamp(v, -12.0f, 24.0f));
    } else if (key == QLatin1String("eqOn")) {
        ensureAppEqLayout(*eq);
        eq->setEnabled(value.toBool());
    } else if (key.startsWith(QLatin1String("deess")) && m_audio->clientDeEssTx()) {
        ClientDeEss* deess = m_audio->clientDeEssTx();
        if (key == QLatin1String("deessOn")) deess->setEnabled(value.toBool());
        else if (key == QLatin1String("deessThreshold")) deess->setThresholdDb(std::clamp(v, -60.0f, 0.0f));
        else if (key == QLatin1String("deessFreq")) deess->setFrequencyHz(std::clamp(v, 1000.0f, 12000.0f));
        else return;
    } else if (key.startsWith(QLatin1String("tube")) && m_audio->clientTubeTx()) {
        ClientTube* tube = m_audio->clientTubeTx();
        if (key == QLatin1String("tubeOn")) tube->setEnabled(value.toBool());
        else if (key == QLatin1String("tubeModel")) tube->setModel(static_cast<ClientTube::Model>(std::clamp(value.toInt(), 0, 2)));
        else if (key == QLatin1String("tubeDrive")) tube->setDriveDb(std::clamp(v, 0.0f, 24.0f));
        else if (key == QLatin1String("tubeMix")) tube->setDryWet(std::clamp(v, 0.0f, 100.0f) / 100.0f);
        else return;
    } else if (key.startsWith(QLatin1String("exc")) && m_audio->clientPuduTx()) {
        ClientPudu* exc = m_audio->clientPuduTx();
        if (key == QLatin1String("excOn")) exc->setEnabled(value.toBool());
        else if (key == QLatin1String("excMode")) exc->setMode(static_cast<ClientPudu::Mode>(std::clamp(value.toInt(), 0, 1)));
        else if (key == QLatin1String("excAir")) exc->setDooHarmonicsDb(std::clamp(v, 0.0f, 24.0f));
        else if (key == QLatin1String("excBass")) exc->setPooDriveDb(std::clamp(v, 0.0f, 24.0f));
        else return;
    } else if (key.startsWith(QLatin1String("reverb")) && m_audio->clientReverbTx()) {
        ClientReverb* reverb = m_audio->clientReverbTx();
        if (key == QLatin1String("reverbOn")) reverb->setEnabled(value.toBool());
        else if (key == QLatin1String("reverbMix")) reverb->setMix(std::clamp(v, 0.0f, 100.0f) / 100.0f);
        else if (key == QLatin1String("reverbDecay")) reverb->setDecayS(std::clamp(v, 0.3f, 5.0f));
        else return;
    } else if (key.startsWith(QLatin1String("delay")) && m_audio->clientDelayTx()) {
        ClientDelay* delay = m_audio->clientDelayTx();
        if (key == QLatin1String("delayOn")) delay->setEnabled(value.toBool());
        else if (key == QLatin1String("delayTime")) delay->setTimeMs(std::clamp(v, 0.0f, ClientDelay::kMaxTimeMs));
        else if (key == QLatin1String("delayLevel")) delay->setMix(std::clamp(v, 0.0f, 100.0f) / 100.0f);
        else if (key == QLatin1String("delayMode")) delay->setMode(static_cast<ClientDelay::Mode>(std::clamp(value.toInt(), 0, 2)));
        else if (key == QLatin1String("delayFilter")) delay->setFilterHz(std::clamp(v, ClientDelay::kMinFilterHz, ClientDelay::kMaxFilterHz));
        else return;
    } else if (key == QLatin1String("order")) {
        // The stages in the order given; any left out keep their place at
        // the end, so a stage is never dropped from the chain.
        QVector<AudioEngine::TxChainStage> stages;
        for (const QString& name : value.toStringList()) {
            const AudioEngine::TxChainStage stage = txStageFromKey(name);
            if (stage != AudioEngine::TxChainStage::None && !stages.contains(stage)) {
                stages << stage;
            }
        }
        for (AudioEngine::TxChainStage stage : m_audio->txChainStages()) {
            if (!stages.contains(stage)) {
                stages << stage;
            }
        }
        m_audio->setTxChainStages(stages);
        qCInfo(lcMobile) << "eSSB: chain order" << value.toStringList();
    } else if (key == QLatin1String("lowCut") || key == QLatin1String("bass") || key == QLatin1String("presence")) {
        ensureAppEqLayout(*eq);
        const int index = key == QLatin1String("lowCut") ? 0 : key == QLatin1String("bass") ? 1 : 2;
        ClientEq::BandParams band = eq->band(index);
        if (index == 0) {
            band.enabled = v > 0.0f;
            if (band.enabled) {
                band.freqHz = std::clamp(v, 50.0f, 400.0f);
            }
        } else {
            band.gainDb = std::clamp(v, -12.0f, 12.0f);
        }
        eq->setBand(index, band);
    } else {
        return;
    }
    m_txChainSaveTimer.start();
    // Roadmap 363 (Ian Gilchrist VK1HF: the Bass slider "just creeps back
    // up", not seen on the FLEX with the Linux build): each change in the
    // log with what the chain holds after it, so a tester's log shows
    // whether a value held and when something else moved it.
    qCInfo(lcMobile).noquote() << "eSSB:" << key << "set to" << value.toString() << "holds"
                               << txChain().value(key).toString();
    emit txChainChanged();
}

double MobileEngine::compReductionDb() const
{
    ClientComp* comp = m_audio->clientCompTx();
    return comp && comp->isEnabled() ? std::min(0.0f, comp->gainReductionDb()) : 0.0;
}

bool MobileEngine::transmitAvailable() const
{
    if (m_testTransmitAvailable && m_txBlocked) {
        return true;    // the render tool: PTT shown ready, every press refused (txblock)
    }
    return m_connected && m_caps.canTransmit
        && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection;
}

void MobileEngine::setPressMarks(bool on)
{
    if (on != m_pressMarks) {
        m_pressMarks = on;
        qCInfo(lcMobile) << "press marks" << (on ? "on: each press is logged and marked on the screen" : "off");
        emit pressMarksChanged();
    }
}

void MobileEngine::markPress(const QPointF& at, const QString& under)
{
    // A touch nothing takes comes again as the mouse press made of it: once.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_pressMarkMs < 250 && (at - m_pressMark).manhattanLength() < 2.0) {
        return;
    }
    m_pressMarkMs = now;
    m_pressMark = at;
    qCInfo(lcMobile).noquote() << QStringLiteral("press mark: %1,%2 on %3").arg(qRound(at.x())).arg(qRound(at.y())).arg(under);
    emit pressMarked();
}

void MobileEngine::notePttPress(double y, double height, double roomBelow)
{
    if (y > height) {
        qCInfo(lcMobile).noquote() << QStringLiteral("PTT pressed %1 pt under the button (its room above the keyboard, %2 pt)")
                                          .arg(qRound(y - height)).arg(qRound(roomBelow));
    } else {
        qCInfo(lcMobile).noquote() << QStringLiteral("PTT pressed %1 pt down its %2 pt%3")
                                          .arg(qRound(y)).arg(qRound(height))
                                          .arg(roomBelow > 0 ? QStringLiteral(" (above the keyboard)") : QString());
    }
}

void MobileEngine::guardKeyboard()
{
    const int asking = mobile::guardKeyboardFromPresses([](double x, double y) {
        for (QWindow* top : QGuiApplication::topLevelWindows()) {
            auto* window = qobject_cast<QQuickWindow*>(top);
            if (window && window->isVisible()) {
                return TextFocusRelease::keepsTextFocusAt(window->contentItem(), QPointF(x, y));
            }
        }
        return false;
    });
    if (asking != m_keyboardGuards) {
        m_keyboardGuards = asking;
        qCInfo(lcMobile) << "keyboard: Qt's hide-the-keyboard gesture is kept from presses on PTT:" << asking
                         << "gesture(s) found";
    }
}

void MobileEngine::watchRightClicks()
{
#ifdef Q_OS_IOS
    auto shown = []() -> QQuickWindow* {
        for (QWindow* top : QGuiApplication::topLevelWindows()) {
            auto* window = qobject_cast<QQuickWindow*>(top);
            if (window && window->isVisible()) {
                return window;
            }
        }
        return nullptr;
    };
    const int windows = mobile::watchRightClicks(
        [shown](double x, double y) {
            QQuickWindow* window = shown();
            return window && TextFocusRelease::takesRightClickAt(window->contentItem(), QPointF(x, y));
        },
        [shown](double x, double y) {
            if (QQuickWindow* window = shown()) {
                // Points, as Qt's own iOS plugin gives them.
                const QPointF at(x, y);
                const QPointF global = window->mapToGlobal(at);
                QWindowSystemInterface::handleMouseEvent(window, at, global, Qt::RightButton, Qt::RightButton,
                                                         QEvent::MouseButtonPress);
                QWindowSystemInterface::handleMouseEvent(window, at, global, Qt::NoButton, Qt::RightButton,
                                                         QEvent::MouseButtonRelease);
            }
        });
    if (windows != m_rightClickWindows) {
        m_rightClickWindows = windows;
        qCInfo(lcMobile) << "mouse: right clicks watched in" << windows << "window(s)";
    }
#endif
}

void MobileEngine::setTestTransmitAvailable(bool on)
{
    if (on != m_testTransmitAvailable) {
        m_testTransmitAvailable = on;
        emit transmitStateChanged();
    }
}

bool MobileEngine::canUseDeviceMicrophone() const
{
    const TransmitModel& tm = m_session.radioModel().transmitModel();
    return m_connected && m_caps.canTransmit && tm.micSelection() != kDeviceMicSelection
        && tm.micInputList().contains(kDeviceMicSelection);
}

bool MobileEngine::radioMicPttReady() const
{
    if (!m_connected || !m_caps.canTransmit) {
        return false;
    }
    // No slice transmits: the radio's interlock refuses the key, and the
    // reason line says so.
    const QList<SliceModel*> slices = m_session.radioModel().slices();
    if (!slices.isEmpty()
        && std::none_of(slices.cbegin(), slices.cend(), [](SliceModel* s) { return s->isTxSlice(); })) {
        return false;
    }
    const QString mic = m_session.radioModel().transmitModel().micSelection();
    return !mic.isEmpty() && mic != kDeviceMicSelection;
}

bool MobileEngine::pttAvailable() const
{
    return transmitAvailable() || radioMicPttReady();
}

QString MobileEngine::pttLine() const
{
    if (transmitAvailable()) {
        return {};
    }
    if (radioMicPttReady()) {
        return tr("PTT keys the radio with its %1 input; nothing is sent from this device.")
            .arg(m_session.radioModel().transmitModel().micSelection());
    }
    return transmitUnavailableReason();
}

QString MobileEngine::transmitUnavailableReason() const
{
    if (!m_connected) {
        return tr("Not connected.");
    }
    if (!m_caps.canTransmit) {
        return tr("This radio is receive-only.");
    }
    // No slice transmits (e.g. the TX slice was closed): the radio's
    // interlock refuses PTT and TUNE.
    const QList<SliceModel*> slices = m_session.radioModel().slices();
    if (!slices.isEmpty()
        && std::none_of(slices.cbegin(), slices.cend(), [](SliceModel* s) { return s->isTxSlice(); })) {
        return tr("No slice transmits: press and hold a slice and choose Make TX slice.");
    }
    const QString mic = m_session.radioModel().transmitModel().micSelection();
    if (mic != kDeviceMicSelection) {
        return tr("The radio takes transmit audio from its %1 input: Microphone › This device (Audio or TX tab) to send from here.")
            .arg(mic);
    }
    return {};
}

bool MobileEngine::transmitting() const
{
    return m_session.radioModel().transmitModel().isTransmitting();
}

int MobileEngine::rfPower() const
{
    return m_session.radioModel().transmitModel().rfPower();
}

void MobileEngine::setRfPower(int power)
{
    if (m_connected && m_caps.canTransmit) {
        m_session.radioModel().transmitModel().setRfPower(std::clamp(power, 0, 100));
    }
}

bool MobileEngine::rfPowerIsPercent() const
{
    // The desktop's power scale reads the same: max_power_level reports the
    // exciter's 100 on an Aurora, so the model name tells (#484).
    return m_connected && m_session.radioModel().model().startsWith(QLatin1String("AU-"));
}

bool MobileEngine::linkedAmpOperating() const
{
    if (pgxlOperating()) {
        return true;
    }
    if (m_kpaSet && !m_ampSet) {
        return kpaOperating();
    }
    if (m_kpa500Set && !m_ampSet) {
        return kpa500Operating();
    }
    return m_ampStatus.operate && *m_ampStatus.operate == Rfkit::OperateMode::Operate;
}

double MobileEngine::linkedAmpForwardW() const
{
    if (pgxlOperating()) {
        return pgxlForwardW();
    }
    if (m_kpaSet && !m_ampSet) {
        return kpaForwardW();
    }
    if (m_kpa500Set && !m_ampSet) {
        return kpa500ForwardW();
    }
    return m_ampStatus.power ? m_ampStatus.power->forward.value : 0.0;
}

int MobileEngine::loggedTxPowerW() const
{
    if (!m_connected) {
        return 0;
    }
    // A transmission in the last 15 minutes measured the power out.
    const bool recent = m_lastTxEndMs > 0
        && QDateTime::currentMSecsSinceEpoch() - m_lastTxEndMs < 15 * 60 * 1000;
    if (linkedAmpOperating()) {
        // The amplifier's output, or unknown: the radio's setting and meter
        // are only its drive.
        return recent && m_lastTxAmpW > 0.5 ? qRound(m_lastTxAmpW) : 0;
    }
    if (recent && m_lastTxRadioW > 0.5) {
        return qRound(m_lastTxRadioW);
    }
    // No measurement: the setting is watts on a 100 W radio, a percentage of
    // 500 W on an Aurora.
    return rfPowerIsPercent() ? qRound(rfPower() * 5.0) : rfPower();
}

bool MobileEngine::radioTransmitting() const
{
    const RadioModel& rm = m_session.radioModel();
    return rm.isRadioTransmitting() || rm.transmitModel().isTransmitting() || rm.transmitModel().isTuning();
}

bool MobileEngine::showTxInWaterfall() const
{
    return m_session.radioModel().transmitModel().showTxInWaterfall();
}

bool MobileEngine::hasPaTemp() const
{
    return m_session.radioModel().meterModel().hasPaTemp();
}

bool MobileEngine::hasSupplyVolts() const
{
    return m_session.radioModel().meterModel().hasSupplyVoltage();
}

// The radio's main fan speed (roadmap 213, John N1JM): the radio's own reading
// RAD / MAINFAN in RPM ("Main radio fan RPM"), which SmartSDR does not show.
// The core's meter model keeps every reading's value but announces only the
// ones it knows by name, so this one is read here: when the radio's list of
// readings changes, and once a second while connected. The radio's own scale
// for the reading goes to 8192 RPM on a FLEX-6600M, whose fan idles at some
// 800: a tenth of the bar. So the scale goes to 2000 RPM until the fan has
// been seen faster, then to 4000, then to the radio's own top; it never comes
// down while connected, and another model's fan finds its own scale the same
// way.
void MobileEngine::refreshMainFan()
{
    const MeterModel& meters = m_session.radioModel().meterModel();
    const int index = m_connected ? meters.findMeter(QStringLiteral("RAD"), QStringLiteral("MAINFAN")) : -1;
    const MeterDef* def = index >= 0 ? meters.meterDef(index) : nullptr;
    const bool has = def != nullptr;
    const bool live = has && meters.valueUpdatedAtMs(index) > 0;
    const double rpm = live ? double(meters.value(index)) : 0.0;
    m_mainFanSeenRpm = live ? std::max(m_mainFanSeenRpm, rpm) : 0.0;
    const double radioTop = has && def->high > 0.0 ? def->high : 8000.0;
    const double top = !has ? 0.0
                     : m_mainFanSeenRpm <= 2000.0 && radioTop > 2000.0 ? 2000.0
                     : m_mainFanSeenRpm <= 4000.0 && radioTop > 4000.0 ? 4000.0 : radioTop;
    if (has == m_hasMainFan && live == m_mainFanLive && qRound(rpm) == qRound(m_mainFanRpm) && top == m_mainFanMaxRpm) {
        return;
    }
    if (live && !m_mainFanLive) {
        qCInfo(lcMobile).noquote() << QStringLiteral("main fan: %1 RPM (the radio's scale for it: to %2)").arg(qRound(rpm)).arg(qRound(radioTop));
    }
    const bool offerChanged = has != m_hasMainFan;
    m_hasMainFan = has;
    m_mainFanLive = live;
    m_mainFanRpm = rpm;
    m_mainFanMaxRpm = top;
    noteTxMeters();
    if (offerChanged) {
        // The meters offer the reading, and a remembered choice of it holds,
        // only while the radio reports it.
        emit meterSelectionChanged();
    }
}

QStringList MobileEngine::meterKinds() const
{
    return {QStringLiteral("S"), QStringLiteral("Power"), QStringLiteral("SWR"), QStringLiteral("ALC"),
            QStringLiteral("Mic"), QStringLiteral("Comp"), QStringLiteral("PA temp"), QStringLiteral("Volts"),
            QStringLiteral("Fan")};
}

QStringList MobileEngine::meterKindsFor(const QString& side, bool tx) const
{
    QStringList kinds = meterKinds();
    if (!tx) {
        // Read only while transmitting.
        for (const char* txOnly : {"Power", "SWR", "ALC", "Comp"}) {
            kinds.removeAll(QLatin1String(txOnly));
        }
    } else {
        // The S meter has nothing to read while transmitting (the user); a
        // transmit choice of S falls back to the side's default.
        kinds.removeAll(QStringLiteral("S"));
    }
    if (side.startsWith(QLatin1String("right"))) {
        kinds.removeAll(QStringLiteral("Mic"));
    }
    // The radio's main fan, where the radio reports its speed (roadmap 213).
    if (!m_hasMainFan) {
        kinds.removeAll(QStringLiteral("Fan"));
    }
    // RADE's own SNR while it decodes (Scott L Stanford, roadmap 45),
    // beside the S meter; receive only.
    if (!tx && radeActive()) {
        kinds.insert(1, QStringLiteral("SNR"));
    }
    // The amplifier's readings on every meter, receive and transmit, while
    // one is set up (Radio Setup › Amp: an RF2K-S, Sebastian Schu DG5CST; a
    // KPA1500, Rich Yost N2RY), or a Power Genius XL is there (the radio
    // reports it, or the app reads it).
    const RadioModel& rm = m_session.radioModel();
    // A Mercury LUX on a serial port too (roadmap 480).
    if (m_ampSet || m_kpaSet || m_kpa500Set || hasLux() || rm.amplifier().present() || (m_pgxlConn && m_pgxlConn->isConnected())) {
        kinds << QStringLiteral("Amp power") << QStringLiteral("Amp refl") << QStringLiteral("Amp SWR")
              << QStringLiteral("Amp temp") << QStringLiteral("Amp volts") << QStringLiteral("Amp current");
        // A KPA1500's fan speed (0-5), when it is the amplifier the meters
        // read (an RF2K-S set up goes first, MeterView.qml).
        if (m_kpaSet && !m_ampSet) {
            kinds << QStringLiteral("Amp fan");
        }
    }
    // A Tuner Genius XL's power and SWR, as the RF2K-S's under Amplifier;
    // a KAT500's SWR (it reads no watts).
    if (const_cast<RadioModel&>(rm).tunerModel().isPresent()) {
        kinds << QStringLiteral("Tuner power") << QStringLiteral("Tuner SWR");
    } else if (m_kat500Set) {
        kinds << QStringLiteral("Tuner SWR");
    } else if (m_ampSet || m_kpaSet) {
        // An RF2K-S's or a KPA1500's own ATU (roadmap 285; the user,
        // 2026-12-03): the amplifier's SWR, the only one it reports, under
        // Tuner, so the name can carry the ATU's state.
        kinds << QStringLiteral("Tuner SWR");
    }
    // Where the antenna points, with a rotator set up (roadmap 184).
    if (!rotators().isEmpty()) {
        kinds << QStringLiteral("Heading");
    }
    return kinds;
}

QString MobileEngine::meterStyle(const QString& side) const
{
    const bool right = side.startsWith(QLatin1String("right"));
    // Roadmap 423: an own layout with a meter style of its own (the ready
    // Radio face's analog faces); Classic keeps the app's.
    if (m_workspace) {
        const QString own = m_workspace->layoutMeterStyle(side);
        if (!own.isEmpty()) {
            return own;
        }
    }
    // Stored 0 bar, 1 analog, 2 two bars, 3 two analog faces; roadmap 424:
    // 4 three and 5 four analog faces, 6 three and 7 four bars. Until chosen: the analog setting
    // (per side, else the older shared one); a left meter whose second
    // transmit bar was chosen (builds 107-112 stacked it while
    // transmitting) keeps two bars.
    const bool analog = displayInt(right ? "MobileMeterAnalogRight" : "MobileMeterAnalogLeft",
                                   displayInt("MobileMeterAnalog", 0)) != 0;
    const int before = analog ? 1
                     : (!right && AppSettings::instance().contains(QStringLiteral("MobileMeterLeft2Tx"))) ? 2 : 0;
    switch (displayInt(right ? "MobileMeterStyleRight" : "MobileMeterStyleLeft", before)) {
    case 1:
        return QStringLiteral("analog");
    case 2:
        return QStringLiteral("two");
    case 3:
        return QStringLiteral("analog2");
    case 4:
        return QStringLiteral("analog3");
    case 5:
        return QStringLiteral("analog4");
    case 6:
        return QStringLiteral("bars3");
    case 7:
        return QStringLiteral("bars4");
    case 8:
        return QStringLiteral("all");
    default:
        return QStringLiteral("bar");
    }
}

void MobileEngine::setMeterStyle(const QString& side, const QString& style)
{
    if (m_workspace && m_workspace->setLayoutMeterStyle(side, style)) {
        emit displayLevelsChanged();
        return;
    }
    const int v = style == QLatin1String("analog") ? 1 : style == QLatin1String("two") ? 2
                : style == QLatin1String("analog2") ? 3 : style == QLatin1String("analog3") ? 4
                : style == QLatin1String("analog4") ? 5 : style == QLatin1String("bars3") ? 6
                : style == QLatin1String("bars4") ? 7 : style == QLatin1String("all") ? 8 : 0;
    setDisplayInt(side.startsWith(QLatin1String("right")) ? "MobileMeterStyleRight" : "MobileMeterStyleLeft", v);
}

QString MobileEngine::meterChoice(const char* key, const char* fallback) const
{
    const QString k = QLatin1String(key);
    // Big buttons' bars offer the left meter's kinds (the mic level too).
    const QString side = k.contains(QLatin1String("Left")) || k.contains(QLatin1String("Big")) ? QStringLiteral("left")
                                                                                             : QStringLiteral("right");
    const QString kind = AppSettings::instance().value(k, QLatin1String(fallback)).toString();
    return meterKindsFor(side, k.endsWith(QLatin1String("Tx"))).contains(kind) ? kind : QString::fromLatin1(fallback);
}

QString MobileEngine::meterLeft2() const
{
    return meterChoice("MobileMeterLeft2", meterRight() == QLatin1String("Volts") ? "PA temp" : "Volts");
}

QString MobileEngine::meterRight2() const
{
    return meterChoice("MobileMeterRight2", meterRight() == QLatin1String("Volts") ? "PA temp" : "Volts");
}

void MobileEngine::setMeter(const QString& side, bool tx, const QString& kind)
{
    if (!tx && side == QLatin1String("left")) {
        setMeterLeft(kind);
        return;
    }
    if (!tx && side == QLatin1String("right")) {
        setMeterRight(kind);
        return;
    }
    const QString base = side == QLatin1String("left")     ? QStringLiteral("MobileMeterLeft")
                         : side == QLatin1String("left2")  ? QStringLiteral("MobileMeterLeft2")
                         : side == QLatin1String("right2") ? QStringLiteral("MobileMeterRight2")
                         : side == QLatin1String("left3")  ? QStringLiteral("MobileMeterLeft3")
                         : side == QLatin1String("left4")  ? QStringLiteral("MobileMeterLeft4")
                         : side == QLatin1String("right3") ? QStringLiteral("MobileMeterRight3")
                         : side == QLatin1String("right4") ? QStringLiteral("MobileMeterRight4")
                         : side == QLatin1String("big1")   ? QStringLiteral("MobileMeterBig1")
                         : side == QLatin1String("big2")   ? QStringLiteral("MobileMeterBig2")
                                                           : QStringLiteral("MobileMeterRight");
    const QString key = tx ? base + QStringLiteral("Tx") : base;
    if (meterKindsFor(side, tx).contains(kind) && AppSettings::instance().value(key).toString() != kind) {
        AppSettings::instance().setValue(key, kind);
        AppSettings::instance().save();
        emit meterSelectionChanged();
    }
}

QString MobileEngine::meterLeft() const
{
    return meterChoice("MobileMeterLeft", "S");
}

void MobileEngine::setMeterLeft(const QString& kind)
{
    if (meterKindsFor(QStringLiteral("left"), false).contains(kind) && kind != meterLeft()) {
        AppSettings::instance().setValue(QStringLiteral("MobileMeterLeft"), kind);
        AppSettings::instance().save();
        emit meterSelectionChanged();
    }
}

QString MobileEngine::meterRight() const
{
    return meterChoice("MobileMeterRight", "Volts");
}

void MobileEngine::setMeterRight(const QString& kind)
{
    if (meterKindsFor(QStringLiteral("right"), false).contains(kind) && kind != meterRight()) {
        AppSettings::instance().setValue(QStringLiteral("MobileMeterRight"), kind);
        AppSettings::instance().save();
        emit meterSelectionChanged();
    }
}

bool MobileEngine::tuning() const
{
    return m_session.radioModel().transmitModel().isTuning();
}

bool MobileEngine::tuneAvailable() const
{
    return m_connected && m_caps.canTransmit && m_session.radioModel().transmitModel().tuneAvailable();
}

int MobileEngine::tunePower() const
{
    return m_session.radioModel().transmitModel().tunePower();
}

void MobileEngine::setTunePower(int power)
{
    if (m_connected && m_caps.canTransmit) {
        m_session.radioModel().transmitModel().setTunePower(std::clamp(power, 0, 100));
    }
}

bool MobileEngine::hasTuner() const
{
    return m_connected && m_session.radioModel().transmitModel().hasTuner();
}

bool MobileEngine::hasTunerMemories() const
{
    return m_connected && m_session.radioModel().transmitModel().hasTunerMemories();
}

QString MobileEngine::atuStatusText() const
{
    using S = ATUStatus;
    switch (m_session.radioModel().transmitModel().atuStatus()) {
    case S::InProgress: return tr("Tuning…");
    case S::Successful:
    case S::OK: return tr("Tuned");
    case S::Bypass:
    case S::ManualBypass: return tr("Bypass");
    case S::FailBypass:
    case S::Fail: return tr("Tune failed");
    case S::Aborted: return tr("Aborted");
    case S::None:
    case S::NotStarted: return {};
    }
    return {};
}

bool MobileEngine::atuTuned() const
{
    const auto status = m_session.radioModel().transmitModel().atuStatus();
    return status == ATUStatus::Successful || status == ATUStatus::OK;
}

bool MobileEngine::atuMemories() const
{
    return m_session.radioModel().transmitModel().memoriesEnabled();
}

void MobileEngine::setAtuMemories(bool on)
{
    if (hasTunerMemories()) {
        m_session.radioModel().transmitModel().setAtuMemories(on);
    }
}

QString MobileEngine::dvkStateName(int status)
{
    switch (status) {
    case DvkModel::Recording: return QStringLiteral("recording");
    case DvkModel::Preview: return QStringLiteral("preview");
    case DvkModel::Playback: return QStringLiteral("playback");
    case DvkModel::Disabled: return QStringLiteral("unavailable");
    default: return QStringLiteral("idle");
    }
}

bool MobileEngine::radioFeatureLicensed(const QString& feature) const
{
    // SmartSDR+ features: the radio's `license feature` status says which it
    // has. Until it has said, not present (roadmap 53: a radio without
    // SmartSDR+ got the radio's DVK, Ian Gilchrist VK1HF): the app's own
    // way serves meanwhile, and always on firmware that never says.
    const RadioModel& rm = m_session.radioModel();
    for (const QString& name : {feature.toLower(), feature.toUpper()}) {
        if (rm.licenseFeatureSeen(name)) {
            return rm.licenseFeatureEnabled(name);
        }
    }
    return false;
}

bool MobileEngine::dvkOnRadio() const
{
    // The radio's DVK needs SmartSDR+; without it the app keeps its own.
    const RadioModel& rm = m_session.radioModel();
    return m_connected && !rm.dvkLicenseRefused() && radioFeatureLicensed(QString(DvkModel::kLicenseFeature));
}

namespace {
QString voiceClipPath(int id)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/voice/F%1.f32").arg(id);
}
QString voiceNameKey(int id) { return QStringLiteral("MobileVoiceName%1").arg(id); }
QString voiceRateKey(int id) { return QStringLiteral("MobileVoiceRate%1").arg(id); }
// 30 s (roadmap 393, Ian Gilchrist VK1HF: a CQ did not fit in 15 s).
constexpr int kVoiceClipMaxMs = 30000;
} // namespace

QVariantList MobileEngine::dvkSlots() const
{
    QVariantList list;
    if (dvkOnRadio()) {
        // RadioModel has no const DvkModel accessor; only const DvkModel calls follow.
        const DvkModel& dvk = const_cast<RadioModel&>(m_session.radioModel()).dvkModel();
        for (int id = 1; id <= DvkModel::kSlotCount; ++id) {
            QString name;
            int ms = 0;
            for (const DvkRecording& r : dvk.recordings()) {
                if (r.id == id) {
                    name = r.name;
                    ms = r.durationMs;
                }
            }
            list.append(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("name"), name.isEmpty() ? DvkModel::defaultName(id) : name},
                {QStringLiteral("seconds"), ms / 1000.0},
            });
        }
        return list;
    }
    // The app's own clips, on this device.
    for (int id = 1; id <= DvkModel::kSlotCount; ++id) {
        const int rate = AppSettings::instance().value(voiceRateKey(id), 0).toInt();
        const qint64 bytes = QFileInfo(voiceClipPath(id)).size();
        const QString name = AppSettings::instance().value(voiceNameKey(id)).toString();
        list.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), name.isEmpty() ? tr("Voice %1").arg(id) : name},
            {QStringLiteral("seconds"), rate > 0 ? bytes / static_cast<double>(sizeof(float)) / rate : 0.0},
        });
    }
    return list;
}

QString MobileEngine::dvkState() const
{
    if (!m_connected) {
        return QStringLiteral("unavailable");
    }
    if (!dvkOnRadio()) {
        return m_voiceState;
    }
    return dvkStateName(const_cast<RadioModel&>(m_session.radioModel()).dvkModel().status());
}

int MobileEngine::dvkActiveId() const
{
    if (!dvkOnRadio()) {
        return m_voiceActiveId;
    }
    return const_cast<RadioModel&>(m_session.radioModel()).dvkModel().activeId();
}

void MobileEngine::dvkPlay(int id)
{
    if (!dvkOnRadio()) {
        if (m_voiceState == QLatin1String("playback")) {
            cancelMacroRepeat(QStringLiteral("voice macro stopped"));
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
            return;
        }
        if (m_voiceState != QLatin1String("idle")) {
            return;
        }
        QFile file(voiceClipPath(id));
        const int rate = AppSettings::instance().value(voiceRateKey(id), 0).toInt();
        if (rate <= 0 || !file.open(QIODevice::ReadOnly)) {
            return;
        }
        const QByteArray clip = file.readAll();
        if (!transmitAvailable()) {
            // Roadmap 143 (Christoph Steinert DM5HF: a headset on the
            // radio's microphone input with VOX, POTA): the clip goes out
            // with the mic input on this device's for its time, and the
            // radio's comes back after it (and between Repeat's sends, so
            // the headset and VOX answer in the gap).
            TransmitModel& tm = m_session.radioModel().transmitModel();
            if (m_connected && m_caps.canTransmit && tm.micSelection() != kDeviceMicSelection
                && tm.micInputList().contains(kDeviceMicSelection)) {
                if (tm.isTransmitting()) {
                    setLastError(tr("Not while the radio transmits (its PTT or VOX)."));
                    return;
                }
                if (txLockRefuses("a voice macro")) {
                    return;
                }
                m_dvkRadioMic = tm.micSelection();
                m_dvkMicPendingId = id;
                qCInfo(lcMobile).noquote() << "voice macro F" << id << ": mic input" << m_dvkRadioMic << "-> PC for the macro";
                tm.setMicSelection(kDeviceMicSelection);
                m_dvkMicTimer.start(3000);
                return;   // played when the radio reports PC (micStateChanged)
            }
            setLastError(transmitUnavailableReason());
            return;
        }
        if (txLockRefuses("a voice macro")) {
            restoreDvkMic(QStringLiteral("TX locked"));
            return;
        }
        // The clip plays in the microphone's place for one PTT press.
        m_macroKeying = true;
        setPtt(true);
        m_macroKeying = false;
        if (!m_pttHeld) {
            restoreDvkMic(QStringLiteral("PTT refused"));
            return;
        }
        m_voiceState = QStringLiteral("playback");
        m_voiceActiveId = id;
        armMacroRepeat(QStringLiteral("voice"), id);
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, clip, rate] { audio->playTxClip(clip, rate); }, Qt::QueuedConnection);
        qCInfo(lcMobile) << "voice macro play F" << id << clip.size() / sizeof(float) / double(rate) << "s";
        // The clip takes the microphone's place block by block, so it runs
        // on the capture's clock: with no blocks coming it neither plays nor
        // ends, and the radio would stay keyed with nothing to send (roadmap
        // 199: seen on a machine with no microphone at all, keyed for ten
        // seconds until something else let PTT go; a capture taken by a call
        // or stopped by the system would do the same, and a repeat would
        // never end). Two checks end such a macro and say so: no transmit
        // audio three seconds after keying, or no end three seconds past
        // the clip's own length.
        constexpr int kGuardStartMs = 3000;
        constexpr int kGuardTailMs = 3000;
        const int clipMs = int(clip.size() / sizeof(float) * 1000.0 / rate);
        const quint64 guard = ++m_voiceGuardId;
        QTimer::singleShot(kGuardStartMs, this, [this, guard] {
            if (guard == m_voiceGuardId && m_voiceState == QLatin1String("playback") && m_txSendStats->packets.load() == 0) {
                endStalledVoiceMacro(QStringLiteral("no transmit audio 3 s after keying"));
            }
        });
        QTimer::singleShot(clipMs + kGuardTailMs, this, [this, guard] {
            if (guard == m_voiceGuardId && m_voiceState == QLatin1String("playback")) {
                endStalledVoiceMacro(QStringLiteral("the clip did not end 3 s past its length"));
            }
        });
        emit dvkChanged();
        return;
    }
    DvkModel& dvk = m_session.radioModel().dvkModel();
    if (dvk.status() == DvkModel::Playback) {
        cancelMacroRepeat(QStringLiteral("voice keyer stopped"));
        dvk.playbackStop();
        return;
    }
    // The radio's voice keyer plays its own recording, whatever its mic
    // input (roadmap 143: the radio's microphone in use).
    if (!transmitAvailable()
        && !(m_connected && m_caps.canTransmit
             && m_session.radioModel().transmitModel().micSelection() != kDeviceMicSelection)) {
        setLastError(transmitUnavailableReason());
        return;
    }
    // The radio's voice keyer plays its recording through the radio's own
    // analog chain: in RADE that went out as plain SSB on a RADE frequency
    // (Christoph Steinert DM5HF, build 170). The app's own recordings take
    // the microphone's place before the RADE encoder, so they go as RADE.
    if (radeActive()) {
        qCInfo(lcMobile) << "DVK play slot" << id << "refused: RADE is on";
        setLastError(tr("Not in RADE: the radio's voice keyer sends its recording as analog audio, not RADE."));
        return;
    }
    if (txLockRefuses("the voice keyer")) {
        return;
    }
    if (!dvk.canStartOperation()) {
        return;
    }
    qCInfo(lcMobile) << "DVK play slot" << id;
    armMacroRepeat(QStringLiteral("voice"), id);
    dvk.playbackStart(id);
}

// Roadmap 143: the radio's own microphone input back after a voice macro
// sent with this device's.
void MobileEngine::restoreDvkMic(const QString& why)
{
    m_dvkMicPendingId = 0;
    m_dvkMicTimer.stop();
    if (m_dvkRadioMic.isEmpty()) {
        return;
    }
    const QString mic = m_dvkRadioMic;
    m_dvkRadioMic.clear();
    if (m_connected) {
        qCInfo(lcMobile).noquote() << "voice macro: mic input back to" << mic << "(" + why + ")";
        m_session.radioModel().transmitModel().setMicSelection(mic);
    }
}

void MobileEngine::setTestVoiceClip(int id, double seconds)
{
    if (id < 1 || id > DvkModel::kSlotCount || seconds <= 0.0) {
        return;
    }
    // A 700 Hz tone with a soft start and end, float mono at 24 kHz.
    constexpr int rate = 24000;
    const int n = int(std::min(seconds, 15.0) * rate);
    QByteArray clip(n * int(sizeof(float)), Qt::Uninitialized);
    auto* f = reinterpret_cast<float*>(clip.data());
    for (int i = 0; i < n; ++i) {
        const double ramp = std::min({1.0, i / 2400.0, (n - i) / 2400.0});
        f[i] = float(0.3 * ramp * std::sin(2.0 * M_PI * 700.0 * i / rate));
    }
    QDir().mkpath(QFileInfo(voiceClipPath(id)).absolutePath());
    QFile file(voiceClipPath(id));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(clip);
        AppSettings::instance().setValue(voiceRateKey(id), rate);
        AppSettings::instance().save();
        qCInfo(lcMobile) << "voice macro F" << id << "test tone" << seconds << "s";
        emit dvkChanged();
    }
}

void MobileEngine::setTestMicInput(const QString& mic)
{
    if (m_connected && m_session.radioModel().transmitModel().micInputList().contains(mic)) {
        qCInfo(lcMobile).noquote() << "mic input set to" << mic << "(test)";
        m_session.radioModel().transmitModel().setMicSelection(mic);
    }
}

void MobileEngine::dvkRecord(int id)
{
    if (!dvkOnRadio()) {
        AudioEngine* audio = m_audio;
        if (m_voiceState == QLatin1String("recording")) {
            QMetaObject::invokeMethod(audio, &AudioEngine::stopTxClipRecording, Qt::QueuedConnection);
            return;
        }
        if (m_voiceState != QLatin1String("idle") || m_pttHeld) {
            return;
        }
        // Recording opens the microphone into a clip; nothing is sent.
        m_voiceState = QStringLiteral("recording");
        m_voiceActiveId = id;
        startDeviceMicrophoneCapture();
        // Receive silent while recording, as while the microphone is keyed
        // (roadmap 393): the speaker's audio stays out of the clip.
        duckReceive(true, "voice macro recording");
        QMetaObject::invokeMethod(audio, [audio] { audio->startTxClipRecording(kVoiceClipMaxMs); },
                                  Qt::QueuedConnection);
        qCInfo(lcMobile) << "voice macro record F" << id;
        emit dvkChanged();
        return;
    }
    DvkModel& dvk = m_session.radioModel().dvkModel();
    if (dvk.status() == DvkModel::Recording) {
        dvk.recStop();
        return;
    }
    if (!dvk.canStartOperation()) {
        return;
    }
    // Recording does not transmit; the device microphone feeds the radio's
    // PC mic input meanwhile.
    m_dvkRecordingMic = true;
    m_dvkRecordSlot = id;
    m_txSendStats->reset();
    startDeviceMicrophoneCapture();
    duckReceive(true, "voice keyer recording");
    qCInfo(lcMobile) << "DVK record slot" << id;
    dvk.recStart(id);
}

void MobileEngine::onVoiceClipRecorded(const QByteArray& clip, int rate)
{
    // The voice button's recording (roadmap 79): to the recogniser.
    if (m_speechRecording) {
        m_speechRecording = false;
        if (!m_pttHeld) {
            stopDeviceMicrophoneCapture();
        }
        recognizeVoiceClip(clip, rate);
        return;
    }
    const int id = m_voiceActiveId;
    if (!m_pttHeld) {
        stopDeviceMicrophoneCapture();
        duckReceive(false, "voice macro recorded");
    }
    m_voiceState = QStringLiteral("idle");
    if (id >= 1 && id <= DvkModel::kSlotCount && !clip.isEmpty() && rate > 0) {
        QDir().mkpath(QFileInfo(voiceClipPath(id)).absolutePath());
        QFile file(voiceClipPath(id));
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            file.write(clip);
            AppSettings::instance().setValue(voiceRateKey(id), rate);
            AppSettings::instance().save();
            qCInfo(lcMobile) << "voice macro saved F" << id << clip.size() / sizeof(float) / double(rate) << "s at"
                             << rate << "Hz";
        } else {
            setLastError(tr("The voice macro could not be saved."));
        }
    }
    emit dvkChanged();
}

// A voice macro whose clip does not run (dvkPlay's guard): the macro and its
// repeat end, PTT is let go and the operator is told why.
void MobileEngine::endStalledVoiceMacro(const QString& what)
{
    qCWarning(lcMobile).noquote() << "voice macro F" << m_voiceActiveId << "ended by its guard:" << what
                                  << "(the clip runs on the microphone's capture)";
    cancelMacroRepeat(QStringLiteral("voice macro not sent"));
    m_voiceState = QStringLiteral("idle");
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio] { audio->stopTxClip(); }, Qt::QueuedConnection);
    releasePtt(QStringLiteral("voice macro not sent: no audio from the microphone"));
    restoreDvkMic(QStringLiteral("voice macro not sent"));
    setLastError(tr("The voice macro was not sent: this device's microphone gave no audio, so PTT was let go."));
    emit dvkChanged();
}

void MobileEngine::onVoiceClipFinished()
{
    if (m_digiTransmitting) {
        onDigiTxFinished();
        return;
    }
    if (m_textTransmitting) {
        onTextTxFinished();
        return;
    }
    if (m_sstvTransmitting) {
        onSstvTxFinished();
        return;
    }
    if (m_voiceState == QLatin1String("playback")) {
        m_voiceState = QStringLiteral("idle");
        releasePtt(QStringLiteral("voice macro done"));
        restoreDvkMic(QStringLiteral("voice macro done"));
        if (m_repeatSending && m_repeatKind == QLatin1String("voice")) {
            scheduleMacroRepeat();
        }
        emit dvkChanged();
    }
}

void MobileEngine::dvkPreview(int id)
{
    if (!dvkOnRadio()) {
        // The app's own clip, played on this device only (nothing is sent).
        if (m_voiceState == QLatin1String("preview")) {
            stopVoicePreview();
            return;
        }
        if (m_voiceState != QLatin1String("idle")) {
            return;
        }
        QFile file(voiceClipPath(id));
        const int rate = AppSettings::instance().value(voiceRateKey(id), 0).toInt();
        if (rate <= 0 || !file.open(QIODevice::ReadOnly)) {
            return;
        }
        const QByteArray clip = file.readAll();
        const auto* in = reinterpret_cast<const float*>(clip.constData());
        const qsizetype inFrames = clip.size() / qsizetype(sizeof(float));
        if (inFrames < 2) {
            return;
        }
        // To the receive output's 24 kHz stereo (linear interpolation is
        // plenty for a voice check).
        constexpr int kOutRate = 24000;
        const qsizetype outFrames = inFrames * kOutRate / rate;
        m_voicePreviewPcm.resize(outFrames * 2 * qsizetype(sizeof(float)));
        auto* out = reinterpret_cast<float*>(m_voicePreviewPcm.data());
        for (qsizetype i = 0; i < outFrames; ++i) {
            const double t = double(i) * rate / kOutRate;
            const qsizetype k = std::min<qsizetype>(qsizetype(t), inFrames - 2);
            const float v = in[k] + float(t - k) * (in[k + 1] - in[k]);
            out[2 * i] = v;
            out[2 * i + 1] = v;
        }
        m_voicePreviewPos = 0;
        m_radeSpeechHeld->store(true);
        m_voiceState = QStringLiteral("preview");
        m_voiceActiveId = id;
        m_voicePreviewClock.start();
        if (!m_voicePreviewTimer.isActive()) {
            m_voicePreviewTimer.setInterval(20);
            connect(&m_voicePreviewTimer, &QTimer::timeout, this, &MobileEngine::feedVoicePreview,
                    Qt::UniqueConnection);
            m_voicePreviewTimer.start();
        }
        feedVoicePreview();
        qCInfo(lcMobile) << "voice macro listen F" << id << outFrames / double(kOutRate) << "s";
        emit dvkChanged();
        return;
    }
    DvkModel& dvk = m_session.radioModel().dvkModel();
    if (dvk.status() == DvkModel::Preview) {
        dvk.previewStop();
        return;
    }
    if (dvk.canStartOperation()) {
        dvk.previewStart(id);
    }
}

void MobileEngine::feedVoicePreview()
{
    // Kept ~80 ms ahead of real time: the output trims anything much longer.
    constexpr qsizetype kFrameBytes = 2 * qsizetype(sizeof(float));
    const qsizetype due = (m_voicePreviewClock.elapsed() + 80) * 24 * kFrameBytes;
    const qsizetype end = std::min(due, m_voicePreviewPcm.size());
    if (end > m_voicePreviewPos) {
        const QByteArray chunk = m_voicePreviewPcm.mid(m_voicePreviewPos, end - m_voicePreviewPos);
        m_voicePreviewPos = end;
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, chunk] { audio->feedDecodedSpeech(chunk); }, Qt::QueuedConnection);
    }
    if (m_voicePreviewPos >= m_voicePreviewPcm.size() && due >= m_voicePreviewPcm.size() + 100 * 24 * kFrameBytes) {
        stopVoicePreview();
    }
}

namespace {
constexpr int kMacroRepeatGapMin = 2;
constexpr int kMacroRepeatGapMax = 60;
}

void MobileEngine::setMacroRepeat(bool on)
{
    if (on == m_macroRepeat) {
        return;
    }
    if (!on) {
        cancelMacroRepeat(QStringLiteral("Repeat off"));
    }
    m_macroRepeat = on;
    qCInfo(lcMobile) << "macro repeat" << (on ? "on, every" : "off") << (on ? macroRepeatGap() : 0) << (on ? "s" : "");
    emit macroRepeatChanged();
}

int MobileEngine::macroRepeatGap() const
{
    return std::clamp(AppSettings::instance().value(QStringLiteral("MobileMacroRepeatGap"), 5).toInt(),
                      kMacroRepeatGapMin, kMacroRepeatGapMax);
}

void MobileEngine::setMacroRepeatGap(int seconds)
{
    seconds = std::clamp(seconds, kMacroRepeatGapMin, kMacroRepeatGapMax);
    if (seconds == macroRepeatGap()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileMacroRepeatGap"), seconds);
    AppSettings::instance().save();
    // A gap already counting takes the new length from now.
    if (m_repeatTimer.isActive()) {
        scheduleMacroRepeat();
    }
    emit macroRepeatChanged();
}

QString MobileEngine::macroRepeatSlot() const
{
    if (m_repeatKind == QLatin1String("voice")) {
        return QStringLiteral("F%1").arg(m_repeatIndex);
    }
    if (m_repeatKind == QLatin1String("cw")) {
        return QStringLiteral("M%1").arg(m_repeatIndex + 1);
    }
    if (m_repeatKind == QLatin1String("text")) {
        return QStringLiteral("F%1").arg(m_repeatIndex + 1);
    }
    return {};
}

// A slot started on the air: with Repeat on it becomes the repeating one
// (another slot replaces it); the engine's own resend keeps it as it is.
void MobileEngine::armMacroRepeat(const QString& kind, int index)
{
    if (!m_macroRepeat) {
        return;
    }
    m_repeatTimer.stop();
    m_repeatDueAt = 0;
    m_repeatSending = true;
    if (!m_repeatFiring && (kind != m_repeatKind || index != m_repeatIndex)) {
        m_repeatKind = kind;
        m_repeatIndex = index;
        qCInfo(lcMobile).noquote() << QStringLiteral("macro repeat: %1 every %2 s").arg(macroRepeatSlot()).arg(macroRepeatGap());
    }
    emit macroRepeatChanged();
}

// The slot ended: the gap starts.
void MobileEngine::scheduleMacroRepeat()
{
    if (!m_macroRepeat || m_repeatKind.isEmpty()) {
        return;
    }
    m_repeatSending = false;
    const int gapMs = macroRepeatGap() * 1000;
    m_repeatDueAt = static_cast<double>(QDateTime::currentMSecsSinceEpoch() + gapMs);
    m_repeatTimer.start(gapMs);
    emit macroRepeatChanged();
}

void MobileEngine::fireMacroRepeat()
{
    const QString kind = m_repeatKind;
    const int index = m_repeatIndex;
    // The mode changed under the repeat (voice to CW or a text mode).
    const bool fits = kind == QLatin1String("cw")     ? cwMode()
                    : kind == QLatin1String("text") ? textModeActive() && textMode() != QLatin1String("SSTV")
                                                    : (!cwMode() && !textModeActive());
    if (!m_macroRepeat || kind.isEmpty() || !m_connected || !fits) {
        cancelMacroRepeat(fits ? QStringLiteral("not connected") : QStringLiteral("mode changed"));
        return;
    }
    m_repeatFiring = true;
    m_repeatSending = false;
    if (kind == QLatin1String("voice")) {
        dvkPlay(index);
    } else if (kind == QLatin1String("text")) {
        sendTextMacro(index);
    } else {
        sendCwMemory(index);
    }
    m_repeatFiring = false;
    // Refused (the transmit lock, another station transmitting, an empty
    // slot): nothing went out, so nothing would end it.
    if (!m_repeatSending) {
        cancelMacroRepeat(QStringLiteral("the slot could not be sent"));
    }
}

void MobileEngine::cancelMacroRepeat(const QString& reason)
{
    if (m_repeatKind.isEmpty() || m_repeatFiring) {
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("macro repeat of %1 ended: %2").arg(macroRepeatSlot(), reason);
    m_repeatTimer.stop();
    m_repeatAwaitUnkey = false;
    m_repeatUnkeyFallback.stop();
    m_repeatKind.clear();
    m_repeatIndex = -1;
    m_repeatDueAt = 0;
    m_repeatSending = false;
    emit macroRepeatChanged();
}

// Roadmap 514 (Jerry DiPietro K9GD, an Aurora AU-510M): the radio refused
// to transmit (there a PA fault after "Return loss fault occurred"), and
// the FT8 sequence went on keying into the fault every slot for minutes.
// The radio's refusal now ends every transmit that would come back by itself:
// the FTx sequence (as Halt TX), a macro / voice keyer repeat, a text or JS8
// message under way, the SWR sweep and ATU pre-tune.
void MobileEngine::haltAutoTransmit(const QString& why)
{
    QStringList stopped;
    if (m_digiTransmitting || m_digiState != QLatin1String("idle") || m_digiAutoAnswer || !m_digiWaitCalls.isEmpty()) {
        digiHalt();
        setDigiStatus(tr("Stopped: the radio refused to transmit"));
        stopped << QStringLiteral("FTx");
    }
    if (!m_repeatKind.isEmpty()) {
        cancelMacroRepeat(QStringLiteral("the radio refused to transmit"));
        stopped << QStringLiteral("macro repeat");
    }
    if (m_textTransmitting) {
        stopTextTx();
        stopped << QStringLiteral("text / JS8 message");
    }
    if (m_swpIndex >= 0) {
        swrSweepStop();
        stopped << QStringLiteral("SWR sweep");
    }
    if (m_ptIndex >= 0) {
        preTuneStop();
        stopped << QStringLiteral("ATU pre-tune");
    }
    if (!stopped.isEmpty()) {
        qCWarning(lcMobile).noquote() << "the radio refused to transmit (" + why + "): stopped" << stopped.join(QStringLiteral(", "));
    }
}

void MobileEngine::stopVoicePreview()
{
    m_voicePreviewTimer.stop();
    m_radeSpeechHeld->store(false);
    m_voicePreviewPcm.clear();
    m_voicePreviewPos = 0;
    if (m_voiceState == QLatin1String("preview")) {
        m_voiceState = QStringLiteral("idle");
        emit dvkChanged();
    }
}

void MobileEngine::dvkStop()
{
    cancelMacroRepeat(QStringLiteral("Stop"));
    if (!dvkOnRadio()) {
        if (m_voiceState == QLatin1String("preview")) {
            stopVoicePreview();
            return;
        }
        if (m_voiceState == QLatin1String("recording")) {
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClipRecording, Qt::QueuedConnection);
        } else if (m_voiceState == QLatin1String("playback")) {
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
        }
        return;
    }
    DvkModel& dvk = m_session.radioModel().dvkModel();
    switch (dvk.status()) {
    case DvkModel::Recording: dvk.recStop(); break;
    case DvkModel::Preview: dvk.previewStop(); break;
    case DvkModel::Playback: dvk.playbackStop(); break;
    default: break;
    }
}

void MobileEngine::dvkClear(int id)
{
    if (!dvkOnRadio()) {
        QFile::remove(voiceClipPath(id));
        AppSettings::instance().remove(voiceRateKey(id));
        AppSettings::instance().save();
        emit dvkChanged();
        return;
    }
    m_session.radioModel().dvkModel().clear(id);
}

void MobileEngine::dvkRename(int id, const QString& name)
{
    if (!dvkOnRadio()) {
        AppSettings::instance().setValue(voiceNameKey(id), name.trimmed().left(40));
        AppSettings::instance().save();
        emit dvkChanged();
        return;
    }
    m_session.radioModel().dvkModel().setName(id, DvkModel::sanitizeName(name));
}

QVariantMap MobileEngine::phone() const
{
    const TransmitModel& tm = m_session.radioModel().transmitModel();
    return {
        {QStringLiteral("voxOn"), tm.voxEnable()},
        {QStringLiteral("voxLevel"), tm.voxLevel()},
        {QStringLiteral("voxDelay"), tm.voxDelay()},
        {QStringLiteral("dexpOn"), tm.dexpOn()},
        {QStringLiteral("dexpLevel"), tm.dexpLevel()},
        {QStringLiteral("amCarrier"), tm.amCarrierLevel()},
    };
}

void MobileEngine::setPhone(const QString& key, int value)
{
    if (!m_connected) {
        return;
    }
    TransmitModel& tm = m_session.radioModel().transmitModel();
    const int level = std::clamp(value, 0, 100);
    if (key == QLatin1String("voxOn")) tm.setVoxEnable(value != 0);
    else if (key == QLatin1String("voxLevel")) tm.setVoxLevel(level);
    else if (key == QLatin1String("voxDelay")) tm.setVoxDelay(level);
    else if (key == QLatin1String("dexpOn")) tm.setDexp(value != 0);
    else if (key == QLatin1String("dexpLevel")) tm.setDexpLevel(level);
    else if (key == QLatin1String("amCarrier")) tm.setAmCarrierLevel(level);
}

void MobileEngine::toggleMox()
{
    // Same keying path and refusals as PTT; only the release is the next tap.
    if (transmitting()) {
        setPtt(false, QStringLiteral("MOX off"));
    } else {
        qCInfo(lcMobile) << "MOX on";
        setPtt(true);
    }
}

bool MobileEngine::procEnabled() const
{
    return m_session.radioModel().transmitModel().speechProcessorEnable();
}

void MobileEngine::setProcEnabled(bool on)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setSpeechProcessorEnable(on);
    }
}

int MobileEngine::procLevel() const
{
    return m_session.radioModel().transmitModel().speechProcessorLevel();
}

void MobileEngine::setProcLevel(int level)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setSpeechProcessorLevel(std::clamp(level, 0, procLevelMax()));
    }
}

int MobileEngine::procLevelMax() const
{
    return m_session.radioModel().transmitModel().speechProcessorLevelMaximum();
}

bool MobileEngine::monitor() const
{
    return m_session.radioModel().transmitModel().sbMonitor();
}

void MobileEngine::setMonitor(bool on)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setSbMonitor(on);
    }
}

bool MobileEngine::dax() const
{
    return m_session.radioModel().transmitModel().daxOn();
}

void MobileEngine::setDax(bool on)
{
    if (m_connected) {
        qCInfo(lcMobile) << "TX: DAX" << (on ? "on" : "off") << "from the TX tab";
        m_radeDaxLeftOn = false;
        m_session.radioModel().transmitModel().setDax(on);
    }
}

int MobileEngine::monitorGain() const
{
    return m_session.radioModel().transmitModel().monGainSb();
}

void MobileEngine::setMonitorGain(int gain)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setMonGainSb(std::clamp(gain, 0, 100));
    }
}

int MobileEngine::radioMicLevel() const
{
    return m_session.radioModel().transmitModel().micLevel();
}

void MobileEngine::setRadioMicLevel(int level)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setMicLevel(std::clamp(level, 0, 100));
    }
}

void MobileEngine::toggleTune()
{
    TransmitModel& tx = m_session.radioModel().transmitModel();
    if (tx.isTuning()) {
        stopTransmit(QStringLiteral("tune button"));
        // A two-tone tune stopped before the radio ever transmitted it:
        // its mode back once the stop has gone through.
        if (!m_twoToneRestoreMode.isEmpty() && !m_twoToneOn) {
            QTimer::singleShot(1500, this, [this] {
                TransmitModel& t = m_session.radioModel().transmitModel();
                if (!m_twoToneRestoreMode.isEmpty() && !m_twoToneOn && !t.isTuning()) {
                    t.setTuneMode(std::exchange(m_twoToneRestoreMode, QString()));
                }
            });
        }
        return;
    }
    keyTune();
}

bool MobileEngine::keyTune()
{
    RadioModel& rm = m_session.radioModel();
    if (!tuneAvailable()) {
        qCInfo(lcMobile) << "tune press ignored: tune not available";
        return false;
    }
    if (txLockRefuses("TUNE")) {
        return false;
    }
    m_tuneInput = rm.localTxController()->capture(TxController::Activity::Tune);
    if (!m_tuneInput.start()) {
        m_tuneInput.stop();
        qCWarning(lcMobile) << "tune start refused by the TX controller";
        setLastError(tr("The radio did not accept the tune request."));
        return false;
    }
    qCInfo(lcMobile) << "tune keyed";
    return true;
}

void MobileEngine::toggleTwoToneTune()
{
    TransmitModel& tx = m_session.radioModel().transmitModel();
    if (tx.isTuning()) {
        toggleTune();   // its mode goes back when the tune ends
        return;
    }
    const QString mode = tx.tuneMode();
    if (mode != QLatin1String("two_tone")) {
        tx.setTuneMode(QStringLiteral("two_tone"));
    }
    m_twoToneRestoreMode = mode.isEmpty() ? QStringLiteral("single_tone") : mode;
    m_twoToneOn = false;
    // Not keyed (the transmit lock, no TX here): the mode as it was. Keyed,
    // it goes back when the tune ends: the radio's tune state comes back
    // later, and a FLEX ignores a tune mode set while it tunes (the first
    // test left it two_tone).
    if (!keyTune()) {
        tx.setTuneMode(std::exchange(m_twoToneRestoreMode, QString()));
        return;
    }
    qCInfo(lcMobile) << "two-tone tune keyed";
}

void MobileEngine::atuPressed()
{
    atuPress(false);
}

void MobileEngine::atuTune()
{
    atuPress(true);
}

void MobileEngine::atuPress(bool tuneOnly)
{
    if (!hasTuner() || !m_caps.canTransmit || txLockRefuses("the ATU")) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    m_atuInput = rm.localTxController()->capture(TxController::Activity::Atu);
    // Already tuned on this transmit frequency: the button bypasses the ATU
    // (the A key always tunes, as the desktop's ATU Start: it bypassed the
    // FLEX's tuned ATU in its first test).
    const bool sameFreq = m_atuTunedFreqMhz > 0.0
        && std::abs(rm.transmitModel().transmitFreq() - m_atuTunedFreqMhz) < 1e-6;
    if (!tuneOnly && atuTuned() && sameFreq) {
        if (!m_atuInput.bypassAtu()) {
            setLastError(tr("The radio did not accept the ATU bypass."));
        }
        qCInfo(lcMobile) << "ATU bypass requested";
        return;
    }
    if (!m_atuInput.start()) {
        m_atuInput.stop();
        setLastError(tr("The radio did not accept the ATU tune request."));
        return;
    }
    qCInfo(lcMobile) << "ATU tune cycle started";
}

void MobileEngine::stopTransmit(const QString& reason, bool keepAmpTune, bool keepFtx)
{
    if (!m_txHere && m_peer) {   // whatever is on the air stops, from either page (413 a)
        m_peer->stopTransmit(reason, keepAmpTune, keepFtx);
    }
    if (!keepFtx && (m_digiTransmitting || m_digiState != QLatin1String("idle"))) {
        digiHalt();
    }
    // An FT8 / FT4 transmission left on the air (a desktop window that only
    // lost the keyboard focus) keeps its PTT.
    if (!(keepFtx && m_digiTransmitting)) {
        releasePtt(reason);
    }
    setCwKey(false, reason);
    releasePaddles();
    if (m_cwxInput.valid()) {
        m_cwxInput.stop();
        m_cwxInput = {};
    }
    if (m_session.radioModel().transmitModel().isTuning() && m_tuneInput.valid()) {
        if (keepAmpTune && m_ampTune == QLatin1String("carrier")) {
            qCInfo(lcMobile).noquote() << "tune kept for the amplifier's tuner:" << reason;
        } else {
            m_tuneInput.stop();
            qCInfo(lcMobile).noquote() << "tune stopped:" << reason;
        }
    }
    if (m_atuInput.valid()
        && m_session.radioModel().transmitModel().atuStatus() == ATUStatus::InProgress) {
        m_atuInput.stop();
        qCInfo(lcMobile).noquote() << "ATU cycle stopped:" << reason;
    }
}

double MobileEngine::micGainDb() const
{
    AppSettings& settings = AppSettings::instance();
    const QVariant db = settings.value(QStringLiteral("MobileMicGainDb"));
    if (db.isValid()) {
        return std::clamp(db.toDouble(), -20.0, 30.0);
    }
    // Before build 78 the app kept an attenuation-only trim in percent.
    const int percent = settings.value(QStringLiteral("PcMicGain"), 100).toInt();
    return percent >= 100 ? 0.0 : std::max(-20.0, 20.0 * std::log10(std::max(1, percent) / 100.0));
}

void MobileEngine::setMicGainDb(double db)
{
    db = std::clamp(std::round(db), -20.0, 30.0);
    if (std::abs(db - micGainDb()) < 0.01) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileMicGainDb"), db);
    AppSettings::instance().save();
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio, db] { audio->setPcMicGainDb(float(db)); }, Qt::QueuedConnection);
    emit micGainChanged();
}

void MobileEngine::defaultMicToDevice()
{
    // On a phone or tablet the only microphone is the device itself, so each
    // connection starts with the radio's mic input on PC. Once per
    // connection: a later change made elsewhere is respected.
    if (!m_micDefaultEnabled || m_micDefaulted) {
        return;
    }
    // Found on PC, the connect's work is done: an input picked later is the
    // operator's (it was switched back to PC before). Roadmap 253: PC may be
    // what an earlier session left when the system ended it without its
    // Disconnect; the input the radio had before is kept per radio.
    if (m_connected && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection) {
        const QString key = micBeforeAppKey();
        if (!key.isEmpty()) {
            m_micBeforeApp = AppSettings::instance().value(key).toString();
        }
        m_micDefaulted = true;
        qCInfo(lcMobile).noquote() << "mic input found on PC"
                                   << (m_micBeforeApp.isEmpty() ? QStringLiteral("(nothing to put back at Disconnect)")
                                                                : QStringLiteral("(%1 back at Disconnect, kept from an earlier session)").arg(m_micBeforeApp));
        return;
    }
    if (!canUseDeviceMicrophone()) {
        return;
    }
    // With the audio on the radio its own microphone is the one in use.
    if (audioOnRadio()) {
        m_micDefaulted = true;
        return;
    }
    m_micDefaulted = true;
    // Roadmap 253: what the radio had, so leaving puts it back.
    const QString was = m_session.radioModel().transmitModel().micSelection();
    m_micBeforeApp = was;
    const QString key = micBeforeAppKey();
    if (!key.isEmpty()) {
        AppSettings::instance().setValue(key, was);
        AppSettings::instance().save();
    }
    qCInfo(lcMobile).noquote() << "mic input" << was << "-> PC (this device;" << was << "back at Disconnect)";
    m_micDefaultEarly = !m_session.radioModel().guiClientRegistered();
    useDeviceMicrophone();
    m_micDefaultSentClock.start();
    m_micDefaultResent = false;
}

void MobileEngine::recheckConnectMic()
{
    // Roadmap 348 (Larry Averbeck W9FLA): after Disconnect and Connect in one
    // run the connect's "mic input PC" went out at once, as the transmit
    // state still held the last session's inputs, but before "client gui";
    // the radio answers such a client 0 and keeps the station's own input,
    // so PTT keyed the radio's microphone with nothing on it. The transmit
    // status comes only after "client gui": when the switch went out before
    // it, another input than PC reported soon after, with no pick of the
    // operator's, gets PC once more.
    if (!m_connected || !m_micDefaultEarly || !m_micDefaultSentClock.isValid() || m_micDefaultResent
        || m_micPickedByOperator || m_micDefaultSentClock.elapsed() > 20000
        || !m_session.radioModel().guiClientRegistered()) {
        return;
    }
    const QString mic = m_session.radioModel().transmitModel().micSelection();
    if (mic.isEmpty() || mic == kDeviceMicSelection || !canUseDeviceMicrophone()) {
        return;
    }
    m_micDefaultResent = true;
    qCInfo(lcMobile).noquote() << "mic input: the radio kept" << mic
                               << "after the connect's PC (sent before the radio took the app as its client); PC again";
    useDeviceMicrophone();
}

QString MobileEngine::micBeforeAppKey() const
{
    // The radio's serial, or the address it was connected to by.
    const QString radio = sliceRadioId();
    return radio.isEmpty() ? QString() : QStringLiteral("MobileMicBeforeApp_") + radio;
}

void MobileEngine::restoreRadioMicOnLeave(const QString& why)
{
    // Roadmap 253 (Tommy Pierson W6TPR): after the app had left, the radio's
    // own microphone sent nothing until the radio was reset, as the input the
    // app set to PC stayed PC. Put back at the operator's Disconnect and when
    // the app closes, if still PC; not after a lost link (the app comes back
    // and wants PC again). An input changed meanwhile is the operator's.
    if (!m_connected || m_micBeforeApp.isEmpty()) {
        return;
    }
    TransmitModel& tm = m_session.radioModel().transmitModel();
    const QString back = std::exchange(m_micBeforeApp, QString());
    if (tm.micSelection() == kDeviceMicSelection && tm.micInputList().contains(back)) {
        qCInfo(lcMobile).noquote() << "mic input back to" << back << "(" + why + ")";
        tm.setMicSelection(back);
    } else {
        qCInfo(lcMobile).noquote() << "mic input left as" << tm.micSelection() << "(" + why + "; it was" << back + ")";
    }
    const QString key = micBeforeAppKey();
    if (!key.isEmpty()) {
        AppSettings::instance().remove(key);
        AppSettings::instance().save();
    }
}

void MobileEngine::useDeviceMicrophone()
{
    if (canUseDeviceMicrophone()) {
        m_session.radioModel().transmitModel().setMicSelection(kDeviceMicSelection);
    }
}

bool MobileEngine::usingDeviceMicrophone() const
{
    return m_connected && m_caps.canTransmit
        && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection;
}

bool MobileEngine::canUseRadioMicrophone() const
{
    const TransmitModel& tm = m_session.radioModel().transmitModel();
    if (!m_connected || !m_caps.canTransmit || tm.micSelection() != kDeviceMicSelection) {
        return false;
    }
    const QStringList inputs = tm.micInputList();
    return std::any_of(inputs.cbegin(), inputs.cend(),
                       [](const QString& in) { return in != kDeviceMicSelection; });
}

void MobileEngine::useRadioMicrophone()
{
    if (!canUseRadioMicrophone()) {
        return;
    }
    m_micPickedByOperator = true;
    TransmitModel& tm = m_session.radioModel().transmitModel();
    const QStringList inputs = tm.micInputList();
    QString mic = inputs.contains(m_lastRadioMic) ? m_lastRadioMic : QString();
    if (mic.isEmpty()) {
        mic = inputs.contains(QStringLiteral("MIC")) ? QStringLiteral("MIC") : QString();
    }
    for (const QString& in : inputs) {
        if (mic.isEmpty() && in != kDeviceMicSelection) {
            mic = in;
        }
    }
    tm.setMicSelection(mic);
}

bool MobileEngine::audioRouteSelectable() const
{
    // A backend that modulates on the host has no audio but this device's.
    return !(m_caps.takesTxAudioOverSeam && m_caps.canTransmit && m_caps.hostModulates);
}

bool MobileEngine::audioOnRadio() const
{
    return audioRouteSelectable()
        && AppSettings::instance().value(QStringLiteral("PcAudioEnabled"), QStringLiteral("True")).toString()
               != QLatin1String("True");
}

void MobileEngine::setAudioOnRadio(bool radio)
{
    if (radio == audioOnRadio() || (radio && !audioRouteSelectable())) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("PcAudioEnabled"),
                                     radio ? QStringLiteral("False") : QStringLiteral("True"));
    RadioModel& rm = m_session.radioModel();
    qCInfo(lcMobile).noquote() << "audio: receive audio to" << (radio ? "the radio's outputs" : "this device");
    if (m_connected) {
        // As the desktop's PC audio button: the remote_audio_rx stream
        // decides where the radio plays (stream: here; none: its own outputs).
        if (radio) {
            stopAudio();
            rm.removeRxAudioStream();
        } else {
            startAudio();
            rm.createRxAudioStream();
        }
        applyTxAudioCapabilities(true, m_caps);
        // Roadmap 245 (the user, 2026-11-29): the microphone follows the
        // sound on this tap, so a headset on the radio is one choice. The
        // radio's mic input is shared by every station on it (multiFLEX), so
        // it changes only here, on the user's own tap (Sound from is set
        // only from Controls › Audio), and Microphone just below it shows
        // and changes it on its own.
        if (radio && canUseRadioMicrophone()) {
            qCInfo(lcMobile) << "audio: the microphone follows: the radio's";
            useRadioMicrophone();
        } else if (!radio && canUseDeviceMicrophone()) {
            qCInfo(lcMobile) << "audio: the microphone follows: this device's";
            useDeviceMicrophone();
        }
    }
    emit audioRouteChanged();
}

void MobileEngine::setPtt(bool down, const QString& reason)
{
    // Roadmap 413 (a): PTT keys the radio whose slice has the red TX, as it
    // keys another slice of one radio. FT8 / FT4 and the macros of the radio
    // without TX are refused where they start.
    if (!m_txHere && m_peer && !m_digiKeying && !m_macroKeying) {
        m_peer->setPtt(down, reason);
        return;
    }
    // PTT ends an ATU pre-tune (roadmap 296).
    if (down && m_ptIndex >= 0) {
        preTuneStop();
    }
    if (!down) {
        armHold(false);
        const QString why = reason.isEmpty() ? QStringLiteral("operator release") : reason;
        if (!startPttTail(why)) {
            releasePtt(why);
        }
        return;
    }
    if (m_pttTail.isActive()) {
        if (!m_digiKeying && !m_macroKeying) {
            // Pressed again before the last over had ended: it goes on.
            m_pttTail.stop();
            m_watchDeadman.disarm();   // it may have been the watch's
            qCInfo(lcMobile) << "PTT pressed again within the end of the over: on the air still";
            return;
        }
        releasePtt(m_pttTailReason);
    }
    if (!m_macroKeying) {
        cancelMacroRepeat(QStringLiteral("PTT"));
    }
    // The eSSB recorder's playback ends at PTT (its replay never reaches the
    // radio; the audio engine ends that itself too); a recording goes on.
    essbStopPlay(QStringLiteral("PTT"));
    // The operator's PTT ends TX Playback (and keys as usual after it).
    if (!m_macroKeying) {
        stopTxPlayback(QStringLiteral("PTT"));
    }
    if (m_pttHeld) {
        return;
    }
    if (!m_digiKeying) {
        noteOperator();
    }
    // A developer-link test plan: nothing keys, FT8 / FT4 and the text
    // modes included, and no hold arms.
    if (m_txBlocked) {
        qCInfo(lcMobile) << "transmit blocked: refused" << (reason.isEmpty() ? QStringLiteral("PTT") : reason)
                         << "(developer link test)";
        return;
    }
    // Transmit lock in standby: a press held for a second arms (the Space
    // key; the PTT button arms the same way itself). FT8 / FT4 are refused
    // where they start.
    if (txLocked() && !m_digiKeying) {
        armHold(true);
        return;
    }
    // Roadmap 246 (Christoph Steinert DM5HF: a headset on the Flex, keyed with
    // the Space key or a Bluetooth PTT button): with the radio's own mic input
    // the press keys the radio and sends nothing from this device. FT8 / FT4,
    // the text modes and voice macros send this device's audio and keep
    // needing its microphone.
    const bool radioMic = !transmitAvailable() && !m_digiKeying && !m_macroKeying && radioMicPttReady();
    if (!transmitAvailable() && !radioMic) {
        qCInfo(lcMobile) << "PTT press ignored:" << transmitUnavailableReason();
        return;
    }
    if (radioMic && radeActive()) {
        const QString why = tr("RADE sends this device's microphone: Microphone › This device (Audio or TX tab) to talk in RADE.");
        qCInfo(lcMobile).noquote() << "PTT press ignored:" << why;
        setLastError(why);
        return;
    }
    // Voice PTT on a TX slice in DIGU / DIGL: the radio refuses it ("You
    // cannot transmit voice in DIGU/DIGL mode"), and the app said only that
    // the request was not accepted (an Aurora tester). Said plainly, and
    // the microphone stays shut. RADE and FT8 / FT4 transmit there on
    // purpose.
    if (!radeActive() && !m_digiKeying) {
        for (SliceModel* s : m_session.radioModel().slices()) {
            if (s && s->isTxSlice() && (s->mode() == QLatin1String("DIGU") || s->mode() == QLatin1String("DIGL"))) {
                const QString why = tr("The TX slice is in %1: PTT is for voice. Switch it to USB / LSB to talk; FT8 / FT4 run from the FTx tab, RADE from the FreeDV tab.")
                                        .arg(s->mode());
                qCInfo(lcMobile).noquote() << "PTT press ignored:" << why;
                setLastError(why);
                return;
            }
        }
    }
    TransmitModel& tm = m_session.radioModel().transmitModel();
    if (radioMic) {
        // Only the key: the radio's own microphone is heard, nothing opens
        // here and receive plays on.
        qCInfo(lcMobile).noquote() << QStringLiteral("PTT: mic input %1 (the radio's own microphone): keying only")
                                          .arg(tm.micSelection());
        m_pttInput = m_session.radioModel().localTxController()->capture(TxController::Activity::Mox);
        m_pttHeld = true;
        m_pttMicSelection = tm.micSelection();
        if (!m_pttInput.start()) {
            m_pttHeld = false;
            m_pttInput.stop();
            qCWarning(lcMobile) << "PTT start refused by the TX controller";
            if (QDateTime::currentMSecsSinceEpoch() - m_lastInterlockMs > 1000) {
                setLastError(tr("The radio did not accept the transmit request."));
            }
            return;
        }
        m_pttPeakW = 0.0;
        m_pttPressedMs = QDateTime::currentMSecsSinceEpoch();
        ++m_pttGen;
        qCInfo(lcMobile) << "PTT keyed (the radio's microphone)";
        return;
    }
    // The microphone opens first, so its audio is flowing when the radio
    // keys: opened after keying, the first ~0.6 s went out as silence or the
    // capture's start-up noise.
    m_txSendStats->reset();
    m_pttPressMonoMs = TxCoordinator::monotonicMs();
    // The device mic's level starts over (it is metered only while sent),
    // unless a shown TX tab was metering it already.
    if (!m_micCheckOpen) {
        m_micLevelDbfs = -100.0;
        m_micPeakDbfs = -100.0;
    }
    // With the radio's DAX transmit on, the radio takes its transmit audio
    // from the DAX stream and ignores this device's (no modulation, nothing
    // in the monitor). It is left on by digital-mode software on a PC; with
    // this device's microphone the operator means it to be heard.
    qCInfo(lcMobile).noquote() << QStringLiteral("PTT: mic input %1, DAX transmit %2")
                                      .arg(tm.micSelection(), tm.daxOn() ? QStringLiteral("on") : QStringLiteral("off"));
    if (tm.micSelection() == kDeviceMicSelection && tm.daxOn() && !radeActive()) {
        qCWarning(lcMobile) << "DAX transmit was on: turned off so this device's microphone is heard";
        tm.setDax(false);
    }
    // The speaker goes quiet before the microphone opens: the radio keys
    // some 150-300 ms after the press and receive audio plays until then
    // (and its buffer after), which a phone's microphone sent out as a loud
    // burst of band noise at the start of every transmission (Jeff Stinger,
    // Pixel 7). FT8 / FT4 send no microphone audio.
    if (!m_digiKeying) {
        duckReceive(true, "microphone keyed");
    }
    if (!m_watchVoice) {   // the watch's microphone: this device's is not needed
        startDeviceMicrophoneCapture();
    }
    m_pttInput = m_session.radioModel().localTxController()->capture(TxController::Activity::Mox);
    m_pttHeld = true;
    // Roadmap 319 b: the microphone's audio goes to the radio from here on,
    // before the radio is asked to key (in receive it is not even processed).
    updateTxVoiceNeed();
    m_pttMicSelection = tm.micSelection();
    if (!m_pttInput.start()) {
        m_pttHeld = false;
        updateTxVoiceNeed();
        m_pttInput.stop();
        stopDeviceMicrophoneCapture();
        duckReceive(false, "transmit refused");
        qCWarning(lcMobile) << "PTT start refused by the TX controller";
        // The radio's own reason, when it gave one just now, stays shown.
        if (QDateTime::currentMSecsSinceEpoch() - m_lastInterlockMs > 1000) {
            setLastError(tr("The radio did not accept the transmit request."));
        }
        return;
    }
    m_pttPeakW = 0.0;
    m_pttPressedMs = QDateTime::currentMSecsSinceEpoch();
    ++m_pttGen;
    qCInfo(lcMobile) << "PTT keyed";
}

void MobileEngine::duckReceive(bool on, const char* why)
{
    if (on == m_rxDucked || !m_audio) {
        return;
    }
    m_rxDucked = on;
    qCInfo(lcMobile).noquote() << (on ? "receive playback silent:" : "receive playback back:") << why;
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, on] { audio->setRxDucked(on); }, Qt::QueuedConnection);
}

// The end of the voice is on its way for a while after it is spoken: the
// microphone's buffer, the Opus packets, the radio's own buffer. "xmit 0"
// passes it, and the last syllable was missing on the air (roadmap 591, Ian
// Gilchrist VK1HF, heard on a web receiver) and came out at the start of the
// next over. Measured: 0.25 s from the microphone to the transmitter, 0.18 s
// from the release to its stop. A phone far from the radio needs more
// (591 b: a tester's Android over the internet), so the time is a setting.
int MobileEngine::pttTailMs() const
{
    static const int forced = qEnvironmentVariableIntValue("OKSASDR_TEST_PTT_TAIL");
    if (qEnvironmentVariableIsSet("OKSASDR_TEST_PTT_TAIL")) {
        return forced;
    }
    return std::clamp(displayInt("MobilePttTailMs", kPttTailMs), 0, kPttTailMaxMs);
}

void MobileEngine::setPttTailMs(int ms)
{
    ms = std::clamp(ms, 0, kPttTailMaxMs);
    if (ms != pttTailMs()) {
        setDisplayInt("MobilePttTailMs", ms);
        emit pttToggleChanged();
    }
}

// This over's: the watch's voice waits longer on its way (roadmap 531).
int MobileEngine::pttTailNowMs() const
{
    return pttTailMs() + (m_watchVoice ? LiveVoiceBuffer::startMs(m_watchPieceMs) + 80 : 0);
}

bool MobileEngine::startPttTail(const QString& reason)
{
    if (m_pttTail.isActive()) {
        return true;   // let go already, its end is coming
    }
    // Only an over of this device's microphone that the operator ends. What
    // stops for safety (the page or the button's link lost, the transmit
    // lock, a time limit) stops at once. RADE has an end of its own.
    const bool operatorEnds = reason == QLatin1String("operator release") || reason == QLatin1String("toggled off")
        || reason == QLatin1String("MOX off") || reason == QLatin1String("shot plan") || reason.endsWith(QLatin1String("released"));
    if (!m_pttHeld || !operatorEnds || pttTailNowMs() <= 0 || m_digiKeying || m_macroKeying || m_txPlaybackOn || radeActive()
        || m_voiceState == QLatin1String("playback") || !m_connected || !radioTransmitting() || cwMode()
        || m_session.radioModel().transmitModel().micSelection() != kDeviceMicSelection) {
        return false;
    }
    m_pttTailReason = reason;
    if (!m_pttTail.isSingleShot()) {
        m_pttTail.setSingleShot(true);
        connect(&m_pttTail, &QTimer::timeout, this, [this] { releasePtt(m_pttTailReason); });
    }
    m_pttTail.start(pttTailNowMs());
    qCInfo(lcMobile).noquote() << QStringLiteral("PTT let go (%1): on the air %2 ms more for the end of the voice").arg(reason).arg(pttTailNowMs());
    return true;
}

void MobileEngine::releasePtt(const QString& reason)
{
    m_pttTail.stop();
    m_watchDeadman.disarm();
    m_txSendStats->shut = false;
    if (!m_pttHeld) {
        return;
    }
    m_pttHeld = false;
    endWatchVoice();   // the next over may be another microphone's
    // Unkeyed from elsewhere (a release, the transmit lock, a disconnect):
    // TX Playback ends with it.
    if (m_txPlaybackOn) {
        m_txPlaybackOn = false;
        m_txPlaybackLimit.stop();
        if (m_slice && m_slice->playOn()) {
            m_slice->setPlayOn(false);
        }
        m_audio->setTxMicSilenced(false);
        qCInfo(lcMobile).noquote() << "TX Playback ended:" << reason;
        emit recordPlayChanged();
    }
    // (Sent on until the radio reports that it stopped: radioTransmitting.)
    updateTxVoiceNeed();
    if (m_pttLatched) {
        m_pttLatched = false;
        m_pttToggleLimit.stop();
        m_pttToggleWarning.stop();
        emit pttToggleChanged();
    }
    m_pttInput.stop();
    // A Bluetooth headset's microphone stays open at least a second from the
    // press (roadmap 144, the user's OnePlus with beta 117: a short tap still
    // left the headset chirping now and then, with Media audio on too, while
    // a press of a second or more never did; the microphone took 0.1-0.2 s to
    // open and was shut at once). The radio is let go at once; only the
    // microphone and the receive's return after it wait.
    qint64 micHoldMs = 0;
#ifdef Q_OS_ANDROID
    // (Not when the microphone stays open anyway, for the headset's link or
    // a meter: nothing closes at this release.)
    if (!m_micCheckOpen && headsetInUse()
        && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection) {
        micHoldMs = std::max<qint64>(0, 1000 - (QDateTime::currentMSecsSinceEpoch() - m_pttPressedMs));
    }
#endif
    if (micHoldMs > 0) {
        qCInfo(lcMobile).noquote() << QStringLiteral("PTT released after %1 ms: the headset's microphone kept open %2 ms more")
                                          .arg(1000 - micHoldMs).arg(micHoldMs);
        QTimer::singleShot(int(micHoldMs), this, [this, gen = m_pttGen] {
            if (gen == m_pttGen && !m_pttHeld) {
                stopDeviceMicrophoneCapture();
            }
        });
    } else {
        stopDeviceMicrophoneCapture();
    }
    duckReceive(false, "PTT released");
#ifdef Q_OS_ANDROID
    // A Bluetooth headset (roadmap 144; Mattias SM6YEC, beta 112 on a Galaxy
    // S24+ with a Jabra Evolve2 65 and a second headset: silent after the
    // first transmission until a restart): the microphone opened on the
    // headset's hands-free link ends the receive stream playing on it, and
    // the release only turned receive back on (the log's underruns from
    // then on). Receive opens again once the microphone has closed, as it
    // does after a route change.
    // That alone did not do it with the headset's media audio off in
    // Android's Bluetooth settings (hands-free only, the user's OnePlus with
    // beta 115, 2026-11-23: silent after PTT; with media audio on it played),
    // and a short press (0.1 s, let go before the microphone had opened on
    // the headset) did not even try, the route question at the release
    // saying no headset. Now as a connect does it: once the microphone has
    // closed the hands-free route is taken again, receive opens again, and
    // the link watch opens it once more if Android brings the link up after
    // that; the log line says the headset's state (its link, media audio).
    // With the microphone held open (roadmap 201: for the headset's link
    // while the app is in front, or by a meter) nothing changed route at this
    // release: the link is up and receive plays on, back at once. Measured
    // on the user's OnePlus Open with a Jabra Evolve2 65: 1.1 s of silence
    // with the microphone closed after PTT, two reopenings in it; with it
    // held, the link stayed up and one reopening 0.3 s after the release was
    // all (receive running 0.45 s after it).
    // Receive is still opened again, as it has been after every transmission
    // since beta 114 (on some phones the transmission ends the stream), but
    // at once: nothing to wait for.
    if (m_micCheckOpen && m_connected && m_audio && headsetRouteOk()) {
        qCInfo(lcMobile) << "receive opened again at once on the Bluetooth headset: its link was held through the transmission";
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
    } else if (m_connected && m_audio && audioOutput() == QLatin1String("Auto")
        && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection) {
        QTimer::singleShot(int(300 + micHoldMs), this, [this, gen = m_pttGen] {
            if (!m_connected || !m_audio || m_pttHeld || gen != m_pttGen) {
                return;
            }
            const QString route = reassertHeadsetRoute();
            if (route.isEmpty()) {
                return;   // no headset in use
            }
            qCInfo(lcMobile).noquote() << "receive opened again on the Bluetooth headset after transmitting ("
                                              + route + "; " + headsetState() + ")";
            QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
            watchHeadsetLink();
        });
    }
#endif
    // A voice macro ends with its PTT press.
    if (m_voiceState == QLatin1String("playback")) {
        m_voiceState = QStringLiteral("idle");
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
        emit dvkChanged();
    }
    // A voice macro sent with this device's input for the radio's
    // microphone (roadmap 143): the radio's back however the press ended
    // (the clip's end, Stop, the controls drawer, a disconnect).
    if (!m_dvkRadioMic.isEmpty() && m_dvkMicPendingId == 0) {
        restoreDvkMic(reason);
    }
    // The power out at its peak: none with PTT down says the audio did not
    // reach the transmitter (the microphone, the slice's playback).
    qCInfo(lcMobile).noquote() << "PTT released:" << reason
                               << QStringLiteral("(peak %1 W)").arg(m_pttPeakW, 0, 'f', 1);
    // What left for the radio during this press: a steady rate and short
    // gaps mean stutter heard on the air comes from the network (VPN) or the
    // radio, long gaps that the phone sent unevenly.
    const TxSendStats& st = *m_txSendStats;
    const int packets = st.packets;
    const qint64 spanMs = packets > 1 ? st.lastMs - st.firstMs : 0;
    // The microphone's real rate: a 10 ms Opus packet each, so 100/s is real
    // time, and the mic must deliver its nominal rate for that.
    const qint64 micSpanMs = m_audio->txMicLastMs() - m_audio->txMicFirstMs();
    const int micRate = micSpanMs > 200 ? qRound(m_audio->txMicFramesDelivered() * 1000.0 / micSpanMs) : 0;
    qCInfo(lcMobile).noquote()
        << QStringLiteral("TX audio: %1 packets in %2 s (%3/s, 100/s is real time), %4 bytes each, send gap max %5 ms, "
                          "%6 stopped by the fence; mic delivered %7 Hz of nominal %8 Hz; first packet %9")
               .arg(packets)
               .arg(spanMs / 1000.0, 0, 'f', 1)
               .arg(spanMs > 0 ? qRound(packets * 1000.0 / spanMs) : 0)
               .arg(packets > 0 ? qRound(static_cast<double>(st.bytes) / packets) : 0)
               .arg(static_cast<qint64>(st.maxGapMs))
               .arg(static_cast<int>(st.fenced))
               .arg(micRate)
               .arg(m_audio->txInputRate())
               // Roadmap 319 b: in receive nothing is sent, so the stream
               // starts at the press; how soon tells whether a start was cut.
               .arg(packets > 0 && m_pttPressMonoMs > 0
                        ? QStringLiteral("%1 ms after the press").arg(st.firstMs.load() - m_pttPressMonoMs)
                        : QStringLiteral("none"));
    if (m_pttPeakW < 0.05 && !cwMode() && usingDeviceMicrophone()) {
        logOverWithoutPower();
    }
}

void MobileEngine::logOverWithoutPower()
{
    // Roadmap 596 (Manoj Ramawarrier VU2CPL: on a Mac the radio keys and the
    // audio goes out, but there is no power). The app's own picture of the
    // microphone input is what it last asked for, so the radio is asked: it
    // repeats its transmit status at a subscription. Only for the log, and
    // once in ten seconds; silence in SSB has no power either.
    if (m_noPowerAsked.isValid() && m_noPowerAsked.elapsed() < 10000) {
        return;
    }
    m_noPowerAsked.start();
    RadioModel& rm = m_session.radioModel();
    const TransmitModel& tm = rm.transmitModel();
    qCInfo(lcMobile).noquote()
        << QStringLiteral("no power in this over: the app has mic input %1, RF power %2 W, TX mode %3, voice need %4, link %5; asking the radio")
               .arg(tm.micSelection()).arg(tm.rfPower()).arg(tm.txSliceMode()).arg(m_txVoiceNeedSet)
               .arg(m_wanActive ? QStringLiteral("SmartLink") : QStringLiteral("direct"));
    rm.sendCmdPublic(QStringLiteral("sub tx all"), [this, self = QPointer<MobileEngine>(this)](int code, const QString&) {
        if (!self) {
            return;
        }
        QTimer::singleShot(1000, this, [this, code] {
            const TransmitModel& now = m_session.radioModel().transmitModel();
            qCInfo(lcMobile).noquote()
                << QStringLiteral("no power in that over: the radio says mic input %1, RF power %2 W, TX mode %3 (reply 0x%4)")
                       .arg(now.micSelection()).arg(now.rfPower()).arg(now.txSliceMode()).arg(uint(code), 0, 16);
        });
    });
}

// ---- tuning, bands, filters ------------------------------------------------

void MobileEngine::tuneTo(double mhz)
{
    if (!m_slice || mhz <= 0.0) {
        return;
    }
    if (radeActive() && BandSettings::bandForFrequency(mhz) != BandSettings::bandForFrequency(m_slice->frequency())) {
        stopRadeBeforeLeaving("move to another band");
    }
    if (!m_pan || m_pan->bandwidthMhz() <= 0.0) {
        m_slice->tuneAndRecenter(mhz);
        return;
    }
    m_slice->setFrequency(mhz);
    if (centreLock()) {
        panTo(mhz);
        return;
    }
    // Near or past an edge the view follows, keeping the whole passband
    // kPanFollowEdge of a span inside it, so dragging keeps going up or down
    // the band instead of stopping at the edge of the display. The passband,
    // not the carrier (roadmap 66): an SSB one lies on one side of it, so at
    // a narrow span an LSB slice tuned down showed only part of its filter.
    const double bandwidth = m_pan->bandwidthMhz();
    const double center = panCenterMhz();
    const double margin = bandwidth * kPanFollowEdge;
    const double low = mhz + m_slice->filterLow() / 1.0e6;
    const double high = mhz + m_slice->filterHigh() / 1.0e6;
    if (high - low > bandwidth - 2.0 * margin) {
        // Wider than the view less both margins: the passband's middle.
        const double middle = (low + high) / 2.0;
        if (std::abs(middle - center) > bandwidth * 0.01) {
            panTo(middle);
        }
    } else if (low < center - bandwidth / 2.0 + margin) {
        panTo(low + bandwidth / 2.0 - margin);
    } else if (high > center + bandwidth / 2.0 - margin) {
        panTo(high - bandwidth / 2.0 + margin);
    }
}

// Roadmap 445: a slice that is not the active one (tuned by its own MIDI
// knob, 412) keeps its passband inside its own panadapter's view by the rule
// tuneTo follows for the active slice: near an edge the view moves with it.
void MobileEngine::keepSliceInView(SliceModel* slice, double mhz)
{
    if (!slice || mhz <= 0.0) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const PanadapterModel* pan = rm.panadapter(slice->panId());
    if (!pan || pan->bandwidthMhz() <= 0.0) {
        return;
    }
    const double bandwidth = pan->bandwidthMhz();
    const double center = pan->centerMhz();
    const double margin = bandwidth * kPanFollowEdge;
    const double low = mhz + slice->filterLow() / 1.0e6;
    const double high = mhz + slice->filterHigh() / 1.0e6;
    double to = 0.0;
    if (high - low > bandwidth - 2.0 * margin) {
        const double middle = (low + high) / 2.0;
        if (std::abs(middle - center) > bandwidth * 0.01) {
            to = middle;
        }
    } else if (low < center - bandwidth / 2.0 + margin) {
        to = low + bandwidth / 2.0 - margin;
    } else if (high > center + bandwidth / 2.0 - margin) {
        to = high - bandwidth / 2.0 + margin;
    }
    if (to > 0.0) {
        rm.requestPanCenter(pan->panId(), to);
    }
}

void MobileEngine::tuneToCentred(double mhz)
{
    if (!m_slice || mhz <= 0.0) {
        return;
    }
    if (const QString band = BandSettings::bandForFrequency(mhz);
        band != BandSettings::bandForFrequency(m_slice->frequency())
        && moveSliceToOwnPan(band, [this, mhz] { tuneToCentred(mhz); })) {
        return;
    }
    if (radeActive() && BandSettings::bandForFrequency(mhz) != BandSettings::bandForFrequency(m_slice->frequency())) {
        stopRadeBeforeLeaving("move to another band");
    }
    if (!m_pan || m_pan->bandwidthMhz() <= 0.0) {
        m_slice->tuneAndRecenter(mhz);
        return;
    }
    m_slice->setFrequency(mhz);
    // Centre lock (359): the slice itself in the middle, not its passband.
    if (centreLock()) {
        cancelCentring();
        panTo(mhz);
        return;
    }
    // At once on the passband as it is now; again if the band plan changes
    // the mode (and so the filter) as the slice lands.
    m_centredMhz = passbandCentreMhz(mhz);
    panTo(m_centredMhz);
    centreWhenSettled();
}

double MobileEngine::passbandCentreMhz(double carrierMhz) const
{
    // USB's 100..2800 Hz is 1.45 kHz above the carrier, LSB's below, CW, AM
    // and FM straddle it, DIGU / DIGL the audio band's middle.
    return m_slice ? carrierMhz + (m_slice->filterLow() + m_slice->filterHigh()) / 2.0e6 : carrierMhz;
}

void MobileEngine::centreWhenSettled()
{
    m_centreUntilMs = QDateTime::currentMSecsSinceEpoch() + kCentreWithinMs;
    m_centreSettleTimer.start();
}

void MobileEngine::cancelCentring()
{
    m_centreUntilMs = 0;
    m_centreSettleTimer.stop();
}

void MobileEngine::noteCentreChange()
{
    if (m_centreUntilMs > QDateTime::currentMSecsSinceEpoch()) {
        m_centreSettleTimer.start();  // wait for the radio's last word
    }
}

void MobileEngine::centreOnPassband()
{
    const bool within = m_centreUntilMs > 0;
    m_centreUntilMs = 0;
    if (!within || !m_slice || !m_pan || m_pan->bandwidthMhz() <= 0.0) {
        return;
    }
    // Centre lock (359) keeps the slice itself in the middle.
    if (centreLock()) {
        applyCentreLock();
        return;
    }
    const double centre = passbandCentreMhz(m_slice->frequency());
    // Already there (a typed frequency centred at once): no second move.
    if (std::abs(centre - m_centredMhz) < 1e-6 && std::abs(centre - panCenterMhz()) < m_pan->bandwidthMhz() * 0.01) {
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("view centred on the passband: %1 MHz (%2 %3..%4 Hz)")
                                      .arg(centre, 0, 'f', 6)
                                      .arg(m_slice->mode())
                                      .arg(m_slice->filterLow())
                                      .arg(m_slice->filterHigh());
    m_centredMhz = centre;
    panTo(centre);
}

// Roadmap 380 (Joe N9VX, 356): the Prof tab's Auto-save, the radio's own
// setting (SmartSDR's): on, every change goes into the TX and Mic profiles
// in use. The radio's status confirms it (autoSaveChanged).
void MobileEngine::setProfileAutoSave(bool on)
{
    if (!m_connected || on == profileAutoSave()) {
        return;
    }
    qCInfo(lcMobile) << "profiles: auto-save" << (on ? "on" : "off") << "asked of the radio";
    m_session.radioModel().sendCommand(QStringLiteral("profile autosave %1").arg(on ? QStringLiteral("on") : QStringLiteral("off")));
}

void MobileEngine::applyCentreLock()
{
    if (!centreLock() || !m_slice || !m_pan || m_pan->bandwidthMhz() <= 0.0) {
        return;
    }
    const double mhz = m_slice->frequency();
    if (std::abs(panCenterMhz() - mhz) > m_pan->bandwidthMhz() * 0.001) {
        panTo(mhz);
    }
}

void MobileEngine::panTo(double centerMhz)
{
    if (!m_pan || centerMhz <= 0.0) {
        return;
    }
    m_pendingPanCenterMhz = centerMhz;
    if (!m_panMoveTimer.isActive()) {
        m_panMoveTimer.start();
    }
    m_panPreviewMhz = centerMhz;
    m_panPreviewUntilMs = QDateTime::currentMSecsSinceEpoch() + kPanPreviewHoldMs;
    m_panPreviewEndTimer.start();
    emit panGeometryChanged();
}

namespace {
// The radio's transverters (Radio Setup > XVTR in SmartSDR or the desktop),
// in their configured order, as the band policy takes them.
QVector<XvtrPolicy::Transverter> transvertersOf(const RadioModel& rm)
{
    QVector<XvtrPolicy::Transverter> list;
    for (const RadioModel::XvtrInfo& x : rm.xvtrList()) {
        list.append({x.index, x.order, x.name, x.rfFreq, x.ifFreq, x.isValid});
    }
    std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
        return (a.order < 0 ? a.index : a.order) < (b.order < 0 ? b.index : b.order);
    });
    return list;
}
} // namespace

QVariantList MobileEngine::transverters() const
{
    QVariantList out;
    if (!m_connected) {
        return out;
    }
    const RadioModel& rm = m_session.radioModel();
    for (const RadioModel::XvtrInfo& x : rm.xvtrList()) {
        const XvtrPolicy::MaxPowerRange range = XvtrPolicy::maxPowerRangeFor(x.ifFreq, rm.model());
        out.append(QVariantMap{{QStringLiteral("index"), x.index},
                               {QStringLiteral("name"), x.name},
                               {QStringLiteral("rfMhz"), x.rfFreq},
                               {QStringLiteral("ifMhz"), x.ifFreq},
                               {QStringLiteral("loMhz"), x.rfFreq - x.ifFreq},
                               {QStringLiteral("loErrorMhz"), x.loError},
                               {QStringLiteral("rxGain"), x.rxGain},
                               {QStringLiteral("maxPowerDbm"), x.maxPower},
                               {QStringLiteral("maxPowerMin"), range.minimumDbm},
                               {QStringLiteral("maxPowerMax"), range.maximumDbm},
                               {QStringLiteral("rxOnly"), x.rxOnly},
                               {QStringLiteral("valid"), x.isValid}});
    }
    return out;
}

void MobileEngine::addTransverter()
{
    if (m_connected) {
        m_session.radioModel().sendCommand(QStringLiteral("xvtr create"));
    }
}

void MobileEngine::setTransverter(int index, const QString& key, const QVariant& value)
{
    if (!m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const auto it = rm.xvtrList().constFind(index);
    if (it == rm.xvtrList().cend()) {
        return;
    }
    QString v;
    if (key == QLatin1String("name")) {
        v = value.toString().trimmed().remove(QLatin1Char(' '));
        if (v.isEmpty()) {
            return;
        }
    } else if (key == QLatin1String("rx_only")) {
        v = value.toBool() ? QStringLiteral("1") : QStringLiteral("0");
    } else if (key == QLatin1String("max_power")) {
        // Within what the radio allows at this IF (the desktop's clamp).
        v = QString::number(XvtrPolicy::clampMaxPowerDbm(value.toDouble(), it->ifFreq, rm.model()), 'f', 1);
    } else if (key == QLatin1String("rf_freq") || key == QLatin1String("if_freq") || key == QLatin1String("lo_error")
               || key == QLatin1String("rx_gain")) {
        bool ok = false;
        const double d = value.toString().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (!ok) {
            setLastError(tr("Not a number: %1").arg(value.toString()));
            return;
        }
        v = QString::number(d, 'f', key == QLatin1String("lo_error") ? 6 : (key == QLatin1String("rx_gain") ? 1 : 6));
    } else {
        return;
    }
    rm.sendCommand(QStringLiteral("xvtr set %1 %2=%3").arg(index).arg(key, v));
}

void MobileEngine::removeTransverter(int index)
{
    if (m_connected) {
        m_session.radioModel().sendCommand(QStringLiteral("xvtr remove %1").arg(index));
    }
}

bool MobileEngine::fmMode() const
{
    if (!m_slice) {
        return false;
    }
    const QString mode = m_slice->mode();
    return mode == QLatin1String("FM") || mode == QLatin1String("NFM") || mode == QLatin1String("DFM");
}

QString MobileEngine::repeaterDir() const
{
    const QString dir = m_slice ? m_slice->repeaterOffsetDir().toLower() : QString();
    return (dir == QLatin1String("down") || dir == QLatin1String("up")) ? dir : QStringLiteral("simplex");
}

void MobileEngine::setRepeaterDir(const QString& dir)
{
    if (m_slice && (dir == QLatin1String("simplex") || dir == QLatin1String("down") || dir == QLatin1String("up"))) {
        m_slice->setRepeaterOffsetDir(dir);
        // Direction and magnitude are only labels to the radio:
        // tx_offset_freq is what moves the transmitter.
        m_slice->setTxOffsetFreq(SliceModel::txOffsetForDirection(dir, m_slice->fmRepeaterOffsetFreq()));
    }
}

double MobileEngine::repeaterOffsetMhz() const
{
    return m_slice ? m_slice->fmRepeaterOffsetFreq() : 0.0;
}

void MobileEngine::setRepeaterOffsetMhz(double mhz)
{
    if (m_slice && std::isfinite(mhz) && mhz >= 0.0 && mhz <= 100.0) {
        m_slice->setFmRepeaterOffsetFreq(mhz);
        m_slice->setTxOffsetFreq(SliceModel::txOffsetForDirection(m_slice->repeaterOffsetDir(), mhz));
    }
}

double MobileEngine::txOffsetMhz() const
{
    return m_slice ? m_slice->txOffsetFreq() : 0.0;
}

bool MobileEngine::ctcssOn() const
{
    return m_slice && m_slice->fmToneMode().toLower() == QLatin1String("ctcss_tx");
}

void MobileEngine::setCtcssOn(bool on)
{
    if (m_slice) {
        m_slice->setFmToneMode(on ? QStringLiteral("ctcss_tx") : QStringLiteral("off"));
    }
}

QString MobileEngine::ctcssTone() const
{
    bool ok = false;
    const double hz = m_slice ? m_slice->fmToneValue().toDouble(&ok) : 0.0;
    return ok && hz > 0.0 ? QString::number(hz, 'f', 1) : QString();
}

void MobileEngine::setCtcssTone(const QString& tone)
{
    if (m_slice && ctcssTones().contains(tone)) {
        m_slice->setFmToneValue(tone);
    }
}

QStringList MobileEngine::ctcssTones() const
{
    QStringList list;
    for (const CtcssTone& tone : kCtcssTones) {
        list << QString::number(tone.frequency, 'f', 1);
    }
    return list;
}

QString MobileEngine::activeBand() const
{
    if (!m_connected || !m_slice) {
        return {};
    }
    const double mhz = m_slice->frequency();
    // Transverters first, as the desktop: their band is what they tune
    // through the radio's IF range (to 54 MHz), moved by their offset.
    for (const XvtrPolicy::Transverter& x : transvertersOf(m_session.radioModel())) {
        const double offset = x.rfFreqMhz - x.ifFreqMhz;
        if (x.isValid && !x.name.isEmpty() && mhz >= offset && mhz <= offset + 54.0) {
            return x.name;
        }
    }
    for (const double wwv : {2.5, 5.0, 10.0, 15.0, 20.0, 25.0}) {
        if (std::abs(mhz - wwv) < 0.005) {
            return QStringLiteral("WWV");
        }
    }
    const QString band = BandSettings::bandForFrequency(mhz);
    return bands().contains(band) ? band : QStringLiteral("GEN");
}

double MobileEngine::frequencyFromEntry(const QString& entry) const
{
    QString text = entry.trimmed();
    text.replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    const double value = text.toDouble(&ok);
    if (!ok || !std::isfinite(value) || value <= 0.0) {
        return 0.0;
    }
    // A transverter tunes its RF band through the radio's IF range (to
    // 54 MHz), moved by its offset (RF minus IF).
    const QVector<XvtrPolicy::Transverter> xvtrs =
        m_connected ? transvertersOf(m_session.radioModel()) : QVector<XvtrPolicy::Transverter>{};
    const auto onTransverter = [&xvtrs](double mhz) {
        for (const XvtrPolicy::Transverter& x : xvtrs) {
            const double offset = x.rfFreqMhz - x.ifFreqMhz;
            if (x.isValid && mhz >= offset && mhz <= offset + 54.0) {
                return true;
            }
        }
        return false;
    };
    const auto tunable = [&onTransverter](double mhz) { return mhz <= 54.0 || onTransverter(mhz); };
    const double asMhz = value;
    const double asKhz = value / 1000.0;
    if (text.contains(QLatin1Char('.'))) {
        if (tunable(asMhz)) {
            return asMhz;
        }
        if (tunable(asKhz)) {
            return asKhz;
        }
    } else if (onTransverter(asMhz)) {
        return asMhz;
    }
    return value < 100.0 ? asMhz : asKhz;
}

QVariantMap MobileEngine::decodeColours() const
{
    return QJsonDocument::fromJson(AppSettings::instance().value(QStringLiteral("MobileDecodeColours")).toString().toUtf8())
        .object().toVariantMap();
}

bool MobileEngine::decodeColoursOn() const
{
    return AppSettings::instance().value(QStringLiteral("MobileDecodeColoursOn"), QStringLiteral("True")).toString() == QLatin1String("True");
}

QVariantMap MobileEngine::decodeColourDefaults() const
{
    return {{QStringLiteral("mycall"), QStringLiteral("#ff6666")},     {QStringLiteral("continent"), QStringLiteral("#ff0063")},
            {QStringLiteral("continentBand"), QStringLiteral("#ff99c2")}, {QStringLiteral("cqzone"), QStringLiteral("#ffbf00")},
            {QStringLiteral("cqzoneBand"), QStringLiteral("#ffe499")},  {QStringLiteral("dxcc"), QStringLiteral("#ff00ff")},
            {QStringLiteral("dxccBand"), QStringLiteral("#ffaaff")},    {QStringLiteral("cq"), QStringLiteral("#66ff66")},
            {QStringLiteral("tx"), QStringLiteral("#ffff00")}};
}

void MobileEngine::setDecodeColoursOn(bool on)
{
    if (on == decodeColoursOn()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileDecodeColoursOn"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "decode colours:" << (on ? "on" : "off");
    emit decodeColoursChanged();
}

void MobileEngine::setDecodeColour(const QString& key, const QString& colour)
{
    QVariantMap m = decodeColours();
    if (colour.isEmpty()) {
        m.remove(key);
    } else {
        m.insert(key, colour);
    }
    AppSettings::instance().setValue(QStringLiteral("MobileDecodeColours"),
                                     QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "decode colours:" << key << "->" << (colour.isEmpty() ? QStringLiteral("default") : colour);
    emit decodeColoursChanged();
}

void MobileEngine::resetDecodeColours()
{
    AppSettings::instance().remove(QStringLiteral("MobileDecodeColours"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "decode colours: back to the defaults";
    emit decodeColoursChanged();
}

bool MobileEngine::standbyOnDisconnect() const
{
    return AppSettings::instance().value(QStringLiteral("MobileStandbyOnDisconnect"), QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setStandbyOnDisconnect(bool on)
{
    if (on == standbyOnDisconnect()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileStandbyOnDisconnect"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "Standby at Disconnect:" << (on ? "on" : "off");
    emit standbyOnDisconnectChanged();
}

QStringList MobileEngine::hiddenBands() const
{
    return AppSettings::instance().value(QStringLiteral("MobileHiddenBands")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
}

QStringList MobileEngine::shownBands() const
{
    const QStringList hidden = hiddenBands();
    QStringList shown;
    for (const QString& b : bands()) {
        if (!hidden.contains(b)) {
            shown << b;
        }
    }
    return shown.isEmpty() ? bands() : shown;
}

void MobileEngine::setBandShown(const QString& band, bool shown)
{
    QStringList hidden = hiddenBands();
    if (shown == !hidden.contains(band)) {
        return;
    }
    if (shown) {
        hidden.removeAll(band);
    } else {
        hidden << band;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileHiddenBands"), hidden.join(QLatin1Char(',')));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "band buttons:" << band << (shown ? "shown" : "hidden")
                               << (hidden.isEmpty() ? QString() : QStringLiteral("(hidden: %1)").arg(hidden.join(QStringLiteral(", "))));
    emit bandsChanged();
}

QStringList MobileEngine::bands() const
{
    QStringList list{QStringLiteral("160m"), QStringLiteral("80m"), QStringLiteral("60m"), QStringLiteral("40m"),
                     QStringLiteral("30m"), QStringLiteral("20m"), QStringLiteral("17m"), QStringLiteral("15m"),
                     QStringLiteral("12m"), QStringLiteral("10m"), QStringLiteral("6m")};
    // Transverter bands between HF and the utility stacks, as the desktop's
    // band panel: the radio tunes the RF frequency and does the IF itself.
    if (m_connected) {
        for (const XvtrPolicy::Transverter& x : transvertersOf(m_session.radioModel())) {
            if (x.isValid && !x.name.isEmpty() && !list.contains(x.name)) {
                list << x.name;
            }
        }
    }
    // The radio's WWV and general-coverage stacks, as the desktop's band panel.
    list << QStringLiteral("WWV") << QStringLiteral("GEN");
    return list;
}

bool MobileEngine::bandsAvailable() const
{
    return m_connected && m_session.radioModel().usesFlexCommandPlane();
}

bool MobileEngine::moveSliceToOwnPan(const QString& targetBand, std::function<void()> retry)
{
    RadioModel& rm = m_session.radioModel();
    // Never under a transmission: the slice is removed and made again.
    if (!m_slice || m_ownPanMove || !rm.usesFlexCommandPlane() || BandSettings::bandDef(targetBand).lowMhz <= 0.0
        || radioTransmitting()) {
        return false;
    }
    // This client's other slices on the same panadapter, on another band.
    QStringList left;
    for (SliceModel* s : rm.slices()) {
        if (s != m_slice && s->panId() == m_slice->panId()
            && BandSettings::bandForFrequency(s->frequency()) != targetBand) {
            left << s->letter();
        }
    }
    if (left.isEmpty()) {
        return false;
    }
    // The radio's own counts (its "slices=" / "panadapters=" status, its
    // model's only before that): a 6700 has room for eight, a 6400 for two.
    if (rm.panadapters().size() >= rm.maxPanadapters()) {
        qCInfo(lcMobile).noquote() << QStringLiteral("own panadapter: none free for slice %1 to %2 (slices %3 stay on its panadapter)")
                                          .arg(m_slice->letter(), targetBand, left.join(QStringLiteral(", ")));
        setLastError(tr("No panadapter is free for slice %1 on %2. On its panadapter with %3 the radio does not receive "
                        "it there: close a panadapter, or keep these slices on one band.")
                         .arg(m_slice->letter(), targetBand, left.join(QStringLiteral(", "))));
        return false;
    }
    OwnPanMove move;
    move.oldId = m_slice->sliceId();
    move.oldPanId = m_slice->panId();
    move.letter = m_slice->letter();
    move.mode = m_slice->mode();
    move.oldMhz = m_slice->frequency();
    move.wasTx = m_slice->isTxSlice();
    move.band = targetBand;
    move.retry = std::move(retry);
    m_ownPanMove = move;
    const quint64 gen = ++m_ownPanGeneration;
    qCInfo(lcMobile).noquote() << QStringLiteral("own panadapter: slice %1 to %2 would leave %3 on another band on its panadapter: a panadapter of its own first")
                                      .arg(move.letter, targetBand, left.join(QStringLiteral(", ")));
    // The slice goes first: the radio gives the new one the lowest free
    // letter, so the slice keeps its letter (and with every slice in use it
    // makes the room the new panadapter's slice needs). A panadapter that
    // does not come puts it back where it was (below).
    m_ownPanMove->oldRemoved = true;
    rm.removeSlice(move.oldId);
    rm.createPanadapter();
    QTimer::singleShot(8000, this, [this, gen] {
        if (!m_ownPanMove || gen != m_ownPanGeneration) {
            return;
        }
        const OwnPanMove failed = *m_ownPanMove;
        m_ownPanMove.reset();
        qCWarning(lcMobile) << "own panadapter: none came in 8 s for slice" << failed.letter;
        if (failed.oldRemoved && !failed.arrived) {
            m_session.radioModel().addSliceOnPan(failed.oldPanId, failed.oldMhz);
        }
        setLastError(tr("The radio gave no panadapter for slice %1; it stays on its band.").arg(failed.letter));
    });
    return true;
}

void MobileEngine::ownPanSliceArrived(SliceModel* slice)
{
    if (!m_ownPanMove || m_ownPanMove->arrived || !slice) {
        return;
    }
    m_ownPanMove->arrived = true;
    RadioModel& rm = m_session.radioModel();
    // As the slice it replaces: its mode and transmit; the action that was
    // asked (the band, the frequency, the memory) then sets the rest.
    if (!m_ownPanMove->mode.isEmpty() && slice->mode() != m_ownPanMove->mode) {
        slice->setMode(m_ownPanMove->mode);
    }
    if (m_ownPanMove->wasTx) {
        slice->setTxSlice(true);
    }
    if (!m_ownPanMove->oldRemoved && rm.slice(m_ownPanMove->oldId)) {
        rm.removeSlice(m_ownPanMove->oldId);
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("own panadapter: slice %1 on %2 (was %3 on %4)")
                                      .arg(slice->letter(), m_ownPanMove->newPanId, m_ownPanMove->letter, m_ownPanMove->oldPanId);
    selectSlice(slice->sliceId());
    finishOwnPanMove(slice->sliceId(), 40);
}

void MobileEngine::finishOwnPanMove(int newId, int triesLeft)
{
    if (!m_ownPanMove) {
        return;
    }
    // The action again once the new slice is the active one (its own
    // panadapter, alone there: no second move).
    if ((m_slice && m_slice->sliceId() == newId) || triesLeft <= 0) {
        const std::function<void()> retry = m_ownPanMove->retry;
        m_ownPanMove.reset();
        ++m_ownPanGeneration;
        if (retry) {
            retry();
        }
        return;
    }
    QTimer::singleShot(100, this, [this, newId, triesLeft] { finishOwnPanMove(newId, triesLeft - 1); });
}

void MobileEngine::selectBand(const QString& band)
{
    RadioModel& rm = m_session.radioModel();
    if (!bandsAvailable() || !m_pan) {
        return;
    }
    const auto result = XvtrPolicy::resolveBandStackKey(band, transvertersOf(rm), rm.capabilities());
    if (!result.isSupported()) {
        setLastError(result.unsupportedReason);
        return;
    }
    if (moveSliceToOwnPan(band, [this, band] { selectBand(band); })) {
        return;
    }
    stopRadeBeforeLeaving("band change");
    armModeAgc();
    const bool hadTx = m_slice && m_slice->isTxSlice();
    rm.requestPanBand(m_pan->panId(), result.key);
    centreWhenSettled();
    // The radio's band memory holds the slice's TX as well (roadmap 562): a
    // band last left while another slice transmitted comes back without it,
    // and then no slice had TX and PTT was refused.
    if (hadTx) {
        QTimer::singleShot(2500, this, [this] {
            if (!m_slice || !m_connected || transmitting() || radioTransmitting() || !m_caps.canTransmit) {
                return;
            }
            const auto slices = m_session.radioModel().slices();
            if (std::none_of(slices.cbegin(), slices.cend(), [](const SliceModel* s) { return s && s->isTxSlice(); })) {
                m_slice->setTxSlice(true);
                qCInfo(lcMobile).noquote() << "band change: no slice had TX after it, TX back to slice" << m_slice->letter();
            }
        });
    }
    // A band the radio remembers muted (RADE's mute kept by earlier builds
    // when the band changed under it: a tester heard nothing on 40 m until
    // the app was reinstalled): say where the sound went.
    QTimer::singleShot(2000, this, [this] {
        if (m_slice && m_slice->audioMute() && !radeActive() && m_slice->sliceId() != m_splitTxId) {
            setLastError(tr("This slice is muted on this band: tap the speaker on the info panel to hear it."));
        }
    });
}

// RADE mutes the slice and puts it in DIGU / DIGL; the radio keeps a band's
// slice settings when the slice leaves the band, so RADE goes off first and
// the band is remembered as it was before RADE.
void MobileEngine::stopRadeBeforeLeaving(const char* why)
{
    if (!radeActive()) {
        return;
    }
    qCInfo(lcMobile) << "RADE: off before the" << why << "(its mute and mode stay out of the band's memory)";
    deactivateRade();
    emit radeChanged();
}

void MobileEngine::tuneBySteps(int steps)
{
    if (!m_slice || steps == 0) {
        return;
    }
    const qint64 step = stepHz();
    const qint64 hz = std::llround(m_slice->frequency() * 1e6);
    // Land on the grid first, then move: 14.074 37 +1 step(100) -> 14.074 40.
    qint64 base = (hz / step) * step;
    if (steps < 0 && base != hz) {
        base += step;
    }
    tuneTo(static_cast<double>(base + steps * step) / 1e6);
}

void MobileEngine::tuneByHz(int hz)
{
    if (hz == 0) {
        return;
    }
    const qint64 step = std::abs(static_cast<qint64>(hz));
    qint64 freq = std::llround(frequencyMhz() * 1e6);
    // Steps less than 0.5 s apart (a held button) go on from the last target,
    // not from a frequency the radio has not confirmed yet (unless the
    // slice has gone elsewhere meanwhile: a drag, a spot).
    if (m_stepClock.isValid() && m_stepClock.elapsed() < 500 && m_stepTargetHz > 0
        && std::abs(m_stepTargetHz - freq) <= 4 * step) {
        freq = m_stepTargetHz;
    }
    // Floor/ceil to the grid; on the grid, take a full step.
    qint64 target = hz > 0 ? (freq / step + 1) * step
                           : ((freq + step - 1) / step - 1) * step;
    m_stepTargetHz = target;
    m_stepClock.start();
    tuneTo(static_cast<double>(target) / 1e6);
}

void MobileEngine::tuneToSnapped(double mhz)
{
    const qint64 step = stepHz();
    tuneTo(static_cast<double>(std::llround(mhz * 1e6 / step) * step) / 1e6);
}

void MobileEngine::zoom(double factor)
{
    if (factor <= 0.0) {
        return;
    }
    if (!m_pan || m_pan->bandwidthMhz() <= 0.0) {
        setLastError(tr("Zoom is not available: no panadapter is bound yet."));
        qCWarning(lcMobile) << "zoom refused: no bound pan";
        return;
    }
    double bandwidth = m_pan->bandwidthMhz() * factor;
    if (m_pan->bandwidthLimitsKnown() && m_pan->minBandwidthMhz() < m_pan->maxBandwidthMhz()) {
        bandwidth = std::clamp(bandwidth, m_pan->minBandwidthMhz(), m_pan->maxBandwidthMhz());
    }
    // Centre on the slice's passband so the zoom closes in on what is being
    // heard: on its carrier a USB / DIGU passband went half off the right
    // edge at a narrow span (the user's FTx slices on the ThinkPad, L5).
    const double center = m_slice ? passbandCentreMhz(m_slice->frequency()) : m_pan->centerMhz();
    const bool sent = m_session.radioModel().requestPanCenter(m_pan->panId(), center, bandwidth);
    qCInfo(lcMobile) << "zoom pan" << m_pan->panId() << "bandwidth" << m_pan->bandwidthMhz()
                     << "->" << bandwidth << "sent" << sent;
    if (!sent && qFuzzyCompare(bandwidth, m_pan->bandwidthMhz())) {
        setLastError(tr("Already at the radio's span limit."));
    }
}

namespace {
constexpr int kRitXitLimitHz = 9999;
}

bool MobileEngine::ritOn() const { return m_slice && m_slice->ritOn(); }
int MobileEngine::ritHz() const { return m_slice ? m_slice->ritFreq() : 0; }
bool MobileEngine::xitOn() const { return m_slice && m_slice->xitOn(); }
int MobileEngine::xitHz() const { return m_slice ? m_slice->xitFreq() : 0; }

void MobileEngine::setRitOn(bool on)
{
    if (m_slice) {
        m_slice->setRit(on, m_slice->ritFreq());
    }
}

void MobileEngine::setRitHz(int hz)
{
    if (m_slice) {
        m_slice->setRit(m_slice->ritOn(), std::clamp(hz, -kRitXitLimitHz, kRitXitLimitHz));
    }
}

void MobileEngine::setXitOn(bool on)
{
    if (m_slice) {
        m_slice->setXit(on, m_slice->xitFreq());
    }
}

void MobileEngine::setXitHz(int hz)
{
    if (m_slice) {
        m_slice->setXit(m_slice->xitOn(), std::clamp(hz, -kRitXitLimitHz, kRitXitLimitHz));
    }
}

bool MobileEngine::squelchAvailable() const
{
    // DFM too (upstream #6464): digital FM synchronises on its own, an audio
    // squelch would only gate the data.
    static const QStringList kNoSquelch{QStringLiteral("DIGU"), QStringLiteral("DIGL"), QStringLiteral("NT"),
                                        QStringLiteral("RTTY"), QStringLiteral("CW"),   QStringLiteral("CWL"),
                                        QStringLiteral("DFM")};
    return m_slice && !kNoSquelch.contains(m_slice->mode());
}

bool MobileEngine::squelchOn() const { return m_slice && m_slice->receiveSquelchOn(); }
int MobileEngine::squelchLevel() const { return m_slice ? m_slice->receiveSquelchLevel() : 0; }

void MobileEngine::setSquelchOn(bool on)
{
    if (m_slice && squelchAvailable()) {
        m_slice->setManualSquelch(on, m_slice->receiveSquelchLevel());
    }
}

void MobileEngine::setSquelchLevel(int level)
{
    if (m_slice && squelchAvailable()) {
        m_slice->setManualSquelch(m_slice->receiveSquelchOn(), std::clamp(level, 0, 100));
    }
}

QString MobileEngine::rxAntenna() const
{
    if (!m_slice) {
        return QString();
    }
    // Roadmap 50: a slice listening through a KiwiSDR shows it as its antenna.
    if (!m_kiwiActive.isEmpty() && m_slice->sliceId() == m_kiwiSliceId) {
        return (m_kiwiFlex ? QStringLiteral("FLEX:") : QStringLiteral("KIWI:")) + m_kiwiActive;
    }
    return m_slice->rxAntenna();
}
QString MobileEngine::txAntenna() const { return m_slice ? m_slice->txAntenna() : QString(); }

QStringList MobileEngine::rxAntennas() const
{
    if (!m_slice) {
        return {};
    }
    QStringList list = m_slice->rxAntennaList().isEmpty() ? m_session.radioModel().antennaList() : m_slice->rxAntennaList();
    // Roadmap 50: the saved KiwiSDR receivers after the radio's own.
    for (const QVariant& v : kiwiReceivers()) {
        list << QStringLiteral("KIWI:") + v.toMap().value(QStringLiteral("name")).toString();
    }
    // Roadmap 413 (d): the operator's other FlexRadios.
    for (const QVariant& v : flexReceivers()) {
        list << QStringLiteral("FLEX:") + v.toMap().value(QStringLiteral("name")).toString();
    }
    return list;
}

QVariantList MobileEngine::kiwiReceivers() const
{
    const QJsonArray a = QJsonDocument::fromJson(AppSettings::instance().value(QStringLiteral("MobileKiwiReceivers")).toString().toUtf8()).array();
    return a.toVariantList();
}

bool MobileEngine::addKiwiReceiver(const QString& name, const QString& address)
{
    QString n = name.simplified();
    QString addr = address.trimmed();
    addr.remove(QRegularExpression(QStringLiteral("^https?://")));
    while (addr.endsWith(QLatin1Char('/'))) addr.chop(1);
    if (!addr.contains(QLatin1Char(':')) && !addr.isEmpty()) addr += QStringLiteral(":8073");
    if (n.isEmpty()) n = addr.section(QLatin1Char(':'), 0, 0).section(QLatin1Char('.'), 0, 0);
    if (addr.isEmpty() || n.isEmpty()) {
        setLastError(tr("Give the receiver's address, e.g. kiwi.example.org:8073."));
        return false;
    }
    QVariantList list = kiwiReceivers();
    for (const QVariant& v : list) {
        if (v.toMap().value(QStringLiteral("name")).toString().compare(n, Qt::CaseInsensitive) == 0) {
            setLastError(tr("A receiver named %1 is already in the list.").arg(n));
            return false;
        }
    }
    list.append(QVariantMap{{QStringLiteral("name"), n}, {QStringLiteral("address"), addr}});
    AppSettings::instance().setValue(QStringLiteral("MobileKiwiReceivers"),
                                     QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "kiwi: receiver added" << n << addr;
    emit kiwiChanged();
    emit antennaChanged();
    return true;
}

void MobileEngine::removeKiwiReceiver(int index)
{
    QVariantList list = kiwiReceivers();
    if (index < 0 || index >= list.size()) {
        return;
    }
    list.removeAt(index);
    AppSettings::instance().setValue(QStringLiteral("MobileKiwiReceivers"),
                                     QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit kiwiChanged();
    emit antennaChanged();
}

void MobileEngine::findKiwiReceivers()
{
    QDesktopServices::openUrl(QUrl(QStringLiteral("http://kiwisdr.com/public/")));
}

int MobileEngine::sleepLeft() const
{
    if (m_sleepEndMs <= 0) {
        return 0;
    }
    const qint64 left = m_sleepEndMs - QDateTime::currentMSecsSinceEpoch();
    return left <= 0 ? 0 : int((left + 59999) / 60000);
}

void MobileEngine::setSleepTimer(int minutes)
{
    setSleepTimerMs(minutes > 0 ? qint64(minutes) * 60000 : 0);
}

void MobileEngine::setSleepTimerMs(qint64 ms)
{
    if (!m_sleepTimer) {
        m_sleepTimer = new QTimer(this);
        m_sleepTimer->setInterval(15000);
        connect(m_sleepTimer, &QTimer::timeout, this, [this] {
            if (m_sleepEndMs > 0 && QDateTime::currentMSecsSinceEpoch() >= m_sleepEndMs) {
                m_sleepEndMs = 0;
                m_sleepTimer->stop();
                qCInfo(lcMobile) << "sleep timer: time is up, disconnecting";
                emit sleepChanged();
                disconnectRadio(tr("Sleep timer"));
                return;
            }
            emit sleepChanged();
        });
    }
    if (ms <= 0) {
        m_sleepEndMs = 0;
        m_sleepTimer->stop();
        qCInfo(lcMobile) << "sleep timer: off";
    } else {
        m_sleepEndMs = QDateTime::currentMSecsSinceEpoch() + ms;
        m_sleepTimer->setInterval(int(std::clamp<qint64>(ms / 4, 1000, 15000)));
        m_sleepTimer->start();
        qCInfo(lcMobile) << "sleep timer:" << ms / 1000 << "s";
    }
    emit sleepChanged();
}

QStringList MobileEngine::txAntennas() const
{
    if (!m_slice) {
        return {};
    }
    // The radio's TX list; never offer a made-up port.
    QStringList list = m_slice->txAntennaList();
    if (!m_slice->txAntenna().isEmpty() && !list.contains(m_slice->txAntenna())) {
        list.prepend(m_slice->txAntenna());
    }
    return list;
}

void MobileEngine::setRxAntenna(const QString& antenna)
{
    if (!m_slice || !rxAntennas().contains(antenna)) {
        return;
    }
    // Roadmap 50: KIWI:<name> listens through that receiver; a radio
    // antenna ends it. The radio is never told of a Kiwi.
    if (antenna.startsWith(QLatin1String("KIWI:"))) {
        startKiwi(antenna.mid(5));
        return;
    }
    if (antenna.startsWith(QLatin1String("FLEX:"))) {
        startFlexReceiver(antenna.mid(5));
        return;
    }
    if (!m_kiwiActive.isEmpty() && m_slice->sliceId() == m_kiwiSliceId) {
        stopKiwi();
    }
    if (antenna != m_slice->rxAntenna()) {
        m_slice->setRxAntenna(antenna);
    }
    emit antennaChanged();
}

void MobileEngine::setTxAntenna(const QString& antenna)
{
    if (m_slice && txAntennas().contains(antenna) && antenna != m_slice->txAntenna()) {
        m_slice->setTxAntenna(antenna);
    }
}

QVariantMap MobileEngine::antennaNames() const
{
    QVariantMap names;
    if (!m_connected) {
        return names;
    }
    const QMap<QString, QString> own = m_session.radioModel().antennaAliases();
    for (auto it = own.cbegin(); it != own.cend(); ++it) {
        names.insert(it.key(), it.value());
    }
    return names;
}

QStringList MobileEngine::antennaPorts() const
{
    return m_connected ? m_session.radioModel().knownAntennaTokens() : QStringList();
}

void MobileEngine::setAntennaName(const QString& port, const QString& name)
{
    if (!m_connected || !antennaPorts().contains(port)) {
        return;
    }
    // As long as the desktop's field takes.
    m_session.radioModel().setAntennaAlias(port, name.simplified().left(16));
}

// A slice on another band than its panadapter's middle (roadmap 92): the
// radio gives it noise or another slice's audio there.
static bool sliceOffPanBand(const RadioModel& rm, const SliceModel* s)
{
    const PanadapterModel* pan = s ? rm.panadapter(s->panId()) : nullptr;
    if (!pan || pan->centerMhz() <= 0.0) {
        return false;
    }
    const QString band = BandSettings::bandForFrequency(s->frequency());
    return band != BandSettings::bandForFrequency(pan->centerMhz());
}

QVariantList MobileEngine::slices() const
{
    QVariantList list;
    // In letter order: a slice made again (a panadapter of its own, roadmap
    // 92) comes last in the radio's list, so the chips read B A C D on the
    // ThinkPad's L5 until they were sorted.
    QList<SliceModel*> ordered = m_session.radioModel().slices();
    std::stable_sort(ordered.begin(), ordered.end(), [](const SliceModel* a, const SliceModel* b) {
        return a->letter() == b->letter() ? a->sliceId() < b->sliceId() : a->letter() < b->letter();
    });
    for (SliceModel* s : ordered) {
        list.append(QVariantMap{
            {QStringLiteral("offBand"), sliceOffPanBand(m_session.radioModel(), s)},
            {QStringLiteral("id"), s->sliceId()},
            {QStringLiteral("letter"), s->letter()},
            {QStringLiteral("frequency"), s->frequency()},
            {QStringLiteral("mode"), s->mode()},
            {QStringLiteral("active"), m_slice == s},
            {QStringLiteral("tx"), s->isTxSlice() && m_txHere},
            // The TX tag's lock (roadmap 281): FTx keeps TX on this slice.
            {QStringLiteral("txKept"), s->isTxSlice() && m_txHere && ftxKeepTx()},
            // Roadmap 282: the slice this one follows (its letter), and by how much.
            {QStringLiteral("follows"), s->sliceId() == m_followId && m_session.radioModel().slice(m_followLeadId)
                                            ? m_session.radioModel().slice(m_followLeadId)->letter() : QString()},
            {QStringLiteral("followKhz"), s->sliceId() == m_followId ? m_followOffsetMhz * 1000.0 : 0.0},
            {QStringLiteral("detached"), s->isDetached()},
            {QStringLiteral("panId"), s->panId()},
            {QStringLiteral("filterLow"), s->filterLow()},
            {QStringLiteral("filterHigh"), s->filterHigh()},
            {QStringLiteral("gain"), static_cast<double>(s->audioGain())},
            {QStringLiteral("pan"), s->audioPan()},
            {QStringLiteral("mute"), sliceMuted(s)},
        });
    }
    return list;
}

void MobileEngine::setSliceAudio(int sliceId, const QString& what, double value)
{
    // Per-slice receive audio, as the desktop's RX applet: AF gain (0-100),
    // pan (0 left, 50 centre, 100 right) and mute.
    SliceModel* s = m_session.radioModel().slice(sliceId);
    if (!s) {
        return;
    }
    if (what == QLatin1String("gain")) {
        s->setAudioGain(static_cast<float>(std::clamp(value, 0.0, 100.0)));
        noteSliceGain(s, std::clamp(value, 0.0, 100.0));
    } else if (what == QLatin1String("pan")) {
        s->setAudioPan(std::clamp(qRound(value), 0, 100));
    } else if (what == QLatin1String("mute")) {
        muteSlice(s, value != 0.0);
    }
}

int MobileEngine::activeSliceId() const
{
    return m_slice ? m_slice->sliceId() : -1;
}

bool MobileEngine::canAddSlice() const
{
    const RadioModel& rm = m_session.radioModel();
    return m_testAddButtons || (m_connected && rm.slices().size() < rm.maxSlices());
}

bool MobileEngine::canAddPanadapter() const
{
    const RadioModel& rm = m_session.radioModel();
    return m_testAddButtons || (m_connected && rm.usesFlexCommandPlane() && rm.panadapters().size() < rm.maxPanadapters());
}

void MobileEngine::selectSlice(int sliceId)
{
    RadioModel& rm = m_session.radioModel();
    SliceModel* s = rm.slice(sliceId);
    if (!s) {
        return;
    }
    rm.setActivePanId(s->panId());
    if (!s->isActive()) {
        s->setActive(true);
    }
    bindSlice(s);
    bindPan(rm.panadapter(s->panId()));
}

void MobileEngine::scheduleRepeaterFix(int delayMs)
{
    if (!m_repeaterFixTimer.isActive() || m_repeaterFixTimer.remainingTime() < delayMs) {
        m_repeaterFixTimer.start(delayMs);
    }
}

// Roadmap 457 (Rich Yost N2RY, build 257: after switching to another
// profile and back to his 10 m repeater profile the radio transmitted on
// 29.62, not 29.52, until he set the offset to simplex and back to minus).
// Measured on the FLEX-6600 (SmartSDR 4.3.16), 2026-12-20: a global profile
// saved with 29.620 FM, minus 100 kHz and CTCSS comes back with
// repeater_offset_dir=DOWN, fm_repeater_offset_freq=0.1 and the tone, but
// tx_offset_freq=0, and tx_offset_freq is what moves the transmitter. The
// screen showed minus while the radio transmitted on the repeater's own
// frequency (the radio's memory apply does the same; recallMemory mends it).
// So whenever one of this client's FM slices has a direction whose TX
// offset does not match, the offset is sent; during a profile load's write
// hold (slice commands dropped for 10 s) it waits for the hold's end.
void MobileEngine::fixRepeaterTxOffsets()
{
    if (!m_connected) {
        return;
    }
    const qint64 held = m_repeaterHoldUntilMs - QDateTime::currentMSecsSinceEpoch();
    if (held > 0) {
        m_repeaterFixTimer.start(int(held));
        return;
    }
    RadioModel& rm = m_session.radioModel();
    for (SliceModel* s : rm.slices()) {
        const QString mode = s->mode();
        if (mode != QLatin1String("FM") && mode != QLatin1String("NFM") && mode != QLatin1String("DFM")) {
            continue;
        }
        const QString dir = s->repeaterOffsetDir().toLower();
        if (dir != QLatin1String("down") && dir != QLatin1String("up")) {
            continue;
        }
        const double want = SliceModel::txOffsetForDirection(dir, s->fmRepeaterOffsetFreq());
        if (std::abs(s->txOffsetFreq() - want) < 1e-6) {
            continue;
        }
        qCInfo(lcMobile).noquote() << "repeater: slice" << s->letter() << dir << s->fmRepeaterOffsetFreq()
                                   << "MHz had tx_offset_freq" << s->txOffsetFreq() << "-> sent" << want;
        s->setTxOffsetFreq(want);
    }
}

void MobileEngine::chooseSlice(int sliceId)
{
    selectSlice(sliceId);
    if (txFollowsSlice()) {
        takeTx("the slice selected");
        followTxToSlice(m_session.radioModel().slice(sliceId), "selected");
    }
}

// Roadmap 459 (Juan Carlos EA5WA, GitHub #28, after 443's Select slice on
// the Starlight: "it should move from one slice to another when you change
// the focus"): the transmitter follows the operator's selection when the
// switch is on (off by default, as SmartSDR, where TX moves only when the
// operator moves it). It never moves while transmitting, nor away from a
// second-slice split or a slice that follows another (282, QO-100): there
// the operator has set where TX is on purpose.
void MobileEngine::followTxToSlice(SliceModel* s, const char* why)
{
    if (!s || s->isTxSlice() || !m_caps.canTransmit) {
        return;
    }
    const auto stays = [&](const char* reason) {
        qCInfo(lcMobile).noquote() << "TX follows the slice: stays (" + QString::fromLatin1(reason) + "), slice"
                                   << s->letter() << why;
    };
    if (transmitting()) {
        stays("transmitting");
        return;
    }
    if (splitMethod() == QLatin1String("slice") && splitActive()) {
        stays("split");
        return;
    }
    if (m_followId >= 0) {
        stays("a slice follows another");
        return;
    }
    s->setTxSlice(true);
    qCInfo(lcMobile).noquote() << "TX follows the slice: TX to slice" << s->letter() << why;
}

bool MobileEngine::txFollowsSlice() const
{
    return AppSettings::instance().value(QStringLiteral("MobileTxFollowsSlice"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setTxFollowsSlice(bool on)
{
    if (on == txFollowsSlice()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileTxFollowsSlice"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "TX follows the selected slice" << (on ? "on" : "off");
    emit txFollowsSliceChanged();
    // Turned on, TX goes to the slice selected now, so what the switch says
    // holds from this moment.
    if (on) {
        followTxToSlice(m_slice.data(), "switch on");
    }
}

void MobileEngine::addSlice()
{
    if (!canAddSlice()) {
        return;
    }
    // With no slice there is no active pan yet: use the one the radio gave
    // this client (its restored layout), as the retry after a refused slice.
    RadioModel& rm = m_session.radioModel();
    PanadapterModel* pan = m_pan;
    if (!pan && !rm.panadapters().isEmpty()) {
        pan = rm.panadapters().first();
    }
    if (!pan) {
        return;
    }
    setLastError(QString());
    rm.addSliceOnPan(pan->panId());
}

bool MobileEngine::splitActive() const
{
    if (splitMethod() == QLatin1String("xit")) {
        return m_slice && m_slice->xitOn() && m_slice->xitFreq() != 0;
    }
    return m_splitPending || (m_splitTxId >= 0 && m_session.radioModel().slice(m_splitTxId));
}

bool MobileEngine::splitAvailable() const
{
    if (splitMethod() == QLatin1String("xit")) {
        return m_slice && m_caps.canTransmit;
    }
    return splitActive() || (m_slice && canAddSlice() && m_caps.canTransmit);
}

QString MobileEngine::splitMethod() const
{
    return AppSettings::instance().value(QStringLiteral("MobileSplitMethod"), QStringLiteral("slice")).toString()
               == QLatin1String("xit") ? QStringLiteral("xit") : QStringLiteral("slice");
}

void MobileEngine::setSplitMethod(const QString& method)
{
    const QString m = method == QLatin1String("xit") ? QStringLiteral("xit") : QStringLiteral("slice");
    if (m == splitMethod()) {
        return;
    }
    // A split running the other way ends first, so none is left behind.
    if (splitActive()) {
        toggleSplit();
    }
    AppSettings::instance().setValue(QStringLiteral("MobileSplitMethod"), m);
    qCInfo(lcMobile) << "split method" << m;
    emit slicesChanged();
}

void MobileEngine::toggleSplitUp(int khz)
{
    toggleSplitUpHz(std::clamp(khz, 0, 100) * 1000);
}

void MobileEngine::toggleSplitUpHz(int hz)
{
    m_splitUpHz = splitActive() ? 0 : std::clamp(hz, -100000, 100000);
    toggleSplit();
    m_splitUpHz = 0;
}

QVariantMap MobileEngine::panDisplay() const
{
    if (!m_pan) {
        return {};
    }
    return {
        {QStringLiteral("average"), std::max(0, m_pan->average())},
        {QStringLiteral("fps"), m_pan->fps() > 0 ? m_pan->fps() : 25},
        {QStringLiteral("wfRate"), m_pan->waterfallLineDuration() > 0 ? m_pan->waterfallLineDuration() : 50},
        {QStringLiteral("bandZoom"), m_pan->bandZoomOn()},
    };
}

void MobileEngine::setDisplayActive(bool onScreen)
{
    if (onScreen == m_displayActive) {
        return;
    }
    m_displayActive = onScreen;
    qCInfo(lcMobile) << "display" << (onScreen ? "resumed" : "paused (app in the background)");
    markCwDecodedAway(!onScreen);
    updateAwayRates();
    emit displayActiveChanged();
}

// Roadmap 538 (the user, 1.1 (271) on a OnePlus Open): in the background the
// spectrum and waterfall nobody sees went on at full speed, about 140 kB/s.
// The phone let them through late, the answers to the pings with them, and
// the link was given up every 16 s; with the slowest rates it held. So while
// the app is away the radio is asked for one frame a second and its slowest
// waterfall, and for the user's own rates again when the app is back. The
// audio is a stream of its own. The radio keeps the waterfall rate with the
// band, so the user's rates are also saved: an app ended in the background
// puts them back at its next start.
// Roadmap 581 (Tyler Akerman K0OTC's recording, 1.1 (275)): a tune link woke
// the app on another band, and the band it left stayed at the slowest in the
// radio: the next time there the waterfall was black, a line in many seconds.
// The saved rates are kept now, so every band left slow gets them back when
// the app comes to it, whenever that is.
namespace {
constexpr int kAwayFps = 1;
constexpr int kAwayRate = 1;
constexpr int kUsualFps = 25;
constexpr int kUsualRate = 80;
const QString kOwnPanRates = QStringLiteral("MobilePanRatesBeforeAway");   // "fps,rate"
const QString kOwnSlowest = QStringLiteral("MobileWaterfallSlowest");      // the slider put at 1

QPair<int, int> ownPanRates()
{
    const QStringList saved = AppSettings::instance().value(kOwnPanRates, QString()).toString().split(QLatin1Char(','));
    return saved.size() == 2 ? qMakePair(saved.at(0).toInt(), saved.at(1).toInt()) : qMakePair(0, 0);
}

void saveOwnPanRates(int fps, int rate)
{
    AppSettings::instance().setValue(kOwnPanRates, QStringLiteral("%1,%2").arg(fps).arg(rate));
    AppSettings::instance().save();
}
}  // namespace

void MobileEngine::updateAwayRates()
{
    RadioModel& rm = m_session.radioModel();
    // Roadmap 413 (a): a radio whose page and display are not in view, too.
    const bool away = !m_displayActive || m_outOfView;
    rm.setPatientPings(!m_displayActive);
    if (!m_connected || !rm.usesFlexCommandPlane()) {
        return;
    }
    const auto [savedFps, savedRate] = ownPanRates();
    // The slowest is this app's doing, unless the user's slider is there.
    const bool ownSlowest = AppSettings::instance().value(kOwnSlowest, QStringLiteral("False")).toString()
                            == QLatin1String("True");
    const auto send = [&rm](PanadapterModel* pan, int fps, int rate) {
        rm.sendCommand(QStringLiteral("display pan set %1 fps=%2").arg(pan->panId()).arg(fps));
        rm.sendCommand(QStringLiteral("display panafall set %1 line_duration=%2").arg(pan->waterfallId()).arg(rate));
    };
    const QList<PanadapterModel*> pans = rm.panadapters();
    for (PanadapterModel* pan : pans) {
        if (!pan || pan->waterfallId().isEmpty()) {
            continue;
        }
        const QString id = pan->panId();
        const bool leftSlow = pan->waterfallLineDuration() == kAwayRate && !ownSlowest;
        const int fps = leftSlow && savedFps > kAwayFps ? savedFps : pan->fps() > kAwayFps ? pan->fps() : kUsualFps;
        const int rate = leftSlow ? (savedRate > kAwayRate ? savedRate : kUsualRate)
                         : pan->waterfallLineDuration() > 0 ? pan->waterfallLineDuration() : kUsualRate;
        if (away && !m_awayRates.contains(id)) {
            m_awayRates.insert(id, {fps, rate});
            if (!leftSlow) {
                saveOwnPanRates(fps, rate);
            }
            send(pan, kAwayFps, kAwayRate);
            qCInfo(lcMobile) << "spectrum: slowest while away, pan" << id << "was fps" << fps << "waterfall" << rate;
        } else if (!away && (m_awayRates.contains(id) || leftSlow)) {
            const QPair<int, int> own = m_awayRates.value(id, {fps, rate});
            send(pan, own.first, own.second);
            pan->setDisplayRates(own.first, own.second);
            qCInfo(lcMobile) << "spectrum: back to fps" << own.first << "waterfall" << own.second << "pan" << id;
        }
    }
    if (!away) {
        m_awayRates.clear();
    }
}

// A link opens the app from the background and tunes before its page is back:
// the radio would keep the slowest waterfall with the band it leaves, and take
// seconds to speed it up at the next visit (roadmap 581). The band it comes to
// is slowed again by its own report, if the app is still away.
void MobileEngine::wakeAwayRates()
{
    if (m_displayActive || !m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const QList<PanadapterModel*> pans = rm.panadapters();
    for (PanadapterModel* pan : pans) {
        if (!pan || pan->waterfallId().isEmpty() || !m_awayRates.contains(pan->panId())) {
            continue;
        }
        const QPair<int, int> own = m_awayRates.take(pan->panId());
        rm.sendCommand(QStringLiteral("display pan set %1 fps=%2").arg(pan->panId()).arg(own.first));
        rm.sendCommand(QStringLiteral("display panafall set %1 line_duration=%2").arg(pan->waterfallId()).arg(own.second));
    }
}

void MobileEngine::setPanDisplay(const QString& key, int value)
{
    if (!m_pan || !m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const QString id = m_pan->panId();
    const int fps = m_pan->fps() > 0 ? m_pan->fps() : 25;
    const int rate = m_pan->waterfallLineDuration() > 0 ? m_pan->waterfallLineDuration() : 50;
    if (key == QLatin1String("average")) {
        rm.requestPanAverage(id, std::clamp(value, 0, 100));
    } else if (key == QLatin1String("fps")) {
        // The radio accepts fps and line_duration (code 0) but echoes neither
        // in its status (FLEX-6600M, 4.2.20): hold the accepted value here,
        // or the slider would spring back to the old one.
        const int v = std::clamp(value, 5, 60);
        saveOwnPanRates(v, rate > kAwayRate ? rate : ownPanRates().second);  // the user's choice now
        if (rm.requestPanDisplayRates(id, v, rate)) {
            m_pan->setDisplayRates(v, 0);
        }
    } else if (key == QLatin1String("wfRate")) {
        const int v = std::clamp(value, 1, 100);
        AppSettings::instance().setValue(kOwnSlowest, v == kAwayRate ? QStringLiteral("True") : QStringLiteral("False"));
        saveOwnPanRates(fps, v);  // the user's choice now
        if (rm.requestPanDisplayRates(id, fps, v)) {
            m_pan->setDisplayRates(0, v);
        }
    } else if (key == QLatin1String("bandZoom")) {
        // FlexLib's per-pan band zoom: the radio fits the pan to the band
        // its centre is in, and does nothing outside every band (a pan
        // dragged from 40 m down to 6.94 MHz: Band did nothing). Back to a
        // band first: the slice's, else the nearest one.
        if (value && BandSettings::bandForFrequency(m_pan->centerMhz()) == QLatin1String("GEN")) {
            const double center = m_pan->centerMhz();
            double target = 0.0;
            if (m_slice && BandSettings::bandForFrequency(m_slice->frequency()) != QLatin1String("GEN")) {
                target = m_slice->frequency();
            } else {
                double nearest = std::numeric_limits<double>::max();
                for (const BandDef& band : kBands) {
                    const double distance = center < band.lowMhz ? band.lowMhz - center : center - band.highMhz;
                    if (distance < nearest) {
                        nearest = distance;
                        target = (band.lowMhz + band.highMhz) / 2.0;
                    }
                }
            }
            if (target > 0.0) {
                rm.requestPanCenter(id, target);
                qCInfo(lcMobile) << "band zoom: pan centre" << center << "is outside the bands, back to" << target;
            }
        }
        rm.sendCommand(QStringLiteral("display pan set %1 band_zoom=%2").arg(id).arg(value ? 1 : 0));
    }
    qCInfo(lcMobile) << "pan display" << key << value;
}

// SPLIT's offset unless Split up is chosen: 1 kHz up in CW, and in the data
// modes too (roadmap 71: 5 kHz put DIGU's TX slice on 14.079, outside the
// FT8 segment; RTTY DX listens "up 1"), 5 kHz in voice as SmartSDR.
int MobileEngine::splitDefaultHz(const QString& mode)
{
    static const QStringList narrow = {QStringLiteral("CW"),   QStringLiteral("CWL"),  QStringLiteral("CWU"),
                                       QStringLiteral("DIGU"), QStringLiteral("DIGL"), QStringLiteral("RTTY")};
    return narrow.contains(mode) ? 1000 : 5000;
}

void MobileEngine::toggleSplit()
{
    RadioModel& rm = m_session.radioModel();
    if (splitMethod() == QLatin1String("xit")) {
        // Split by XIT: this slice transmits the offset away (1 kHz up in
        // CW and the data modes, 5 kHz in voice, or the chosen Split up),
        // receives where it is.
        if (!m_slice) {
            return;
        }
        if (splitActive()) {
            stopTransmit(QStringLiteral("split off"));
            m_slice->setXit(false, 0);
            qCInfo(lcMobile) << "split (XIT) off";
        } else {
            const int hz = std::clamp(m_splitUpHz != 0 ? m_splitUpHz : splitDefaultHz(m_slice->mode()),
                                      -kRitXitLimitHz, kRitXitLimitHz);
            if (!m_slice->isTxSlice()) {
                stopTransmit(QStringLiteral("TX slice changed"));
                m_slice->setTxSlice(true);
            }
            m_slice->setXit(true, hz);
            setLastError(QString());
            qCInfo(lcMobile) << "split (XIT) on" << hz << "Hz";
        }
        emit slicesChanged();
        return;
    }
    if (splitActive()) {
        SliceModel* rx = rm.slice(m_splitRxId);
        SliceModel* tx = rm.slice(m_splitTxId);
        stopTransmit(QStringLiteral("split off"));
        if (rx) {
            rx->setTxSlice(true);
        }
        m_splitPending = false;
        m_splitRxId = m_splitTxId = -1;
        if (tx && rm.slices().size() > 1) {
            rm.removeSlice(tx->sliceId());
        }
        if (rx) {
            selectSlice(rx->sliceId());
        }
        qCInfo(lcMobile) << "split off";
        emit slicesChanged();
        return;
    }
    if (!m_slice || !m_pan || !canAddSlice()) {
        setLastError(tr("No free slice for the transmit side of a split."));
        return;
    }
    const double txMhz = m_slice->frequency() + (m_splitUpHz != 0 ? m_splitUpHz : splitDefaultHz(m_slice->mode())) / 1e6;
    m_splitRxId = m_slice->sliceId();
    m_splitTxId = -1;
    m_splitPending = true;
    setLastError(QString());
    rm.addSliceOnPan(m_pan->panId(), txMhz);
    emit slicesChanged();
}

void MobileEngine::removeSlice(int sliceId)
{
    RadioModel& rm = m_session.radioModel();
    if (rm.slices().size() <= 1) {
        setLastError(tr("The last slice cannot be closed."));
        return;
    }
    if (SliceModel* s = rm.slice(sliceId); s && s->isTxSlice()) {
        stopTransmit(QStringLiteral("TX slice closed"));
        // Hand transmit to the slice that stays (the active one if it is not
        // the one going): otherwise no slice transmits and PTT/TUNE stop.
        SliceModel* heir = (m_slice && m_slice != s) ? m_slice : nullptr;
        for (SliceModel* o : rm.slices()) {
            if (!heir && o != s) {
                heir = o;
            }
        }
        if (heir) {
            qCInfo(lcMobile) << "TX slice" << s->letter() << "closed: transmit moves to" << heir->letter();
            heir->setTxSlice(true);
        }
    }
    // Its panadapter closes with it once the radio confirms the slice gone,
    // if no slice is left there (roadmap 127, in the sliceRemoved handler).
    if (SliceModel* s = rm.slice(sliceId)) {
        m_closingSlicePans.insert(sliceId, s->panId());
    }
    if (!rm.removeSlice(sliceId)) {
        m_closingSlicePans.remove(sliceId);
    }
}

void MobileEngine::makeTxSlice(int sliceId)
{
    takeTx("made the transmit slice");
    if (SliceModel* s = m_session.radioModel().slice(sliceId); s && !s->isTxSlice()) {
        stopTransmit(QStringLiteral("TX slice changed"));
        s->setTxSlice(true);
    }
}

// Roadmap 282: one slice follows another by the offset between them when it
// is set (QO-100: the TX slice on the upconverter's IF follows the receive
// slice on the downconverter's, 500 kHz apart). Only the leader's tuning
// moves the follower; the follower tuned by hand keeps the set offset at the
// leader's next move. Ends when either slice closes or the session ends.
void MobileEngine::setSliceFollow(int followerId, int leaderId)
{
    RadioModel& rm = m_session.radioModel();
    disconnect(m_followConn);
    disconnect(m_followGoneConn);
    SliceModel* follower = rm.slice(followerId);
    SliceModel* leader = rm.slice(leaderId);
    if (!follower || !leader || follower == leader) {
        if (m_followId >= 0) {
            qCInfo(lcMobile) << "slice follow: off";
        }
        m_followId = -1;
        m_followLeadId = -1;
        emit slicesChanged();
        return;
    }
    m_followId = followerId;
    m_followLeadId = leaderId;
    m_followOffsetMhz = follower->frequency() - leader->frequency();
    qCInfo(lcMobile).noquote() << "slice follow:" << follower->letter() << "follows" << leader->letter() << "at"
                               << QString::number(m_followOffsetMhz * 1000.0, 'f', 3) << "kHz";
    m_followConn = connect(leader, &SliceModel::frequencyChanged, this, [this](double mhz) {
        SliceModel* f = m_session.radioModel().slice(m_followId);
        if (!f) {
            setSliceFollow(-1, -1);
            return;
        }
        const double want = mhz + m_followOffsetMhz;
        if (std::abs(f->frequency() - want) > 0.0000005) {
            f->setFrequency(want);
        }
    });
    // Either slice closed: nothing follows any more.
    m_followGoneConn = connect(&rm, &RadioModel::sliceRemoved, this, [this](int id) {
        if (id == m_followId || id == m_followLeadId) {
            setSliceFollow(-1, -1);
        }
    });
    emit slicesChanged();
}

// A slice the operator closed was the last on its panadapter: the panadapter
// closes too (roadmap 127). The app shows one panadapter, so an empty one was
// invisible, still streamed to the device and held one of the radio's slots
// (the iPad's three after three slices closed left an Android phone without
// a panadapter). Never the last panadapter, the shown one or one a slice is
// still on; only this station's are in the model. Selected first, so a shown
// slice closed alone on its panadapter has already moved the app to another.
void MobileEngine::closeEmptiedPanadapter(int sliceId)
{
    const QString panId = m_closingSlicePans.take(sliceId);
    RadioModel& rm = m_session.radioModel();
    if (panId.isEmpty() || !rm.panadapter(panId) || rm.panadapters().size() <= 1 || (m_pan && m_pan->panId() == panId)) {
        return;
    }
    for (SliceModel* s : rm.slices()) {
        if (s && s->panId() == panId) {
            return;
        }
    }
    qCInfo(lcMobile) << "slice" << sliceId << "closed: its panadapter" << panId << "closed too (no slice left on it)";
    rm.removePanadapter(panId);
}

int MobileEngine::panCount() const
{
    return m_connected ? static_cast<int>(m_session.radioModel().panadapters().size()) : 0;
}

// ---- Several panadapters on a large screen (roadmap 269) ---------------------

void MobileEngine::updatePanIds()
{
    // This client's pans, in the order of their views: by the first slice
    // letter on each (A over B, as the chips read), then by id (a pan without
    // a slice yet: the order it came in).
    QStringList ids;
    if (m_connected) {
        RadioModel& rm = m_session.radioModel();
        const quint32 ours = rm.ourClientHandle();
        QList<QPair<QString, QString>> keyed;
        for (PanadapterModel* p : rm.panadapters()) {
            if (!p || (ours != 0 && !p->ownedByClient(ours))) {
                continue;
            }
            QString first = QStringLiteral("~");
            for (SliceModel* s : rm.slices()) {
                if (s->panId() == p->panId() && s->letter() < first) {
                    first = s->letter();
                }
            }
            keyed.append({first + QLatin1Char(' ') + p->panId(), p->panId()});
        }
        std::sort(keyed.begin(), keyed.end());
        for (const auto& k : std::as_const(keyed)) {
            ids.append(k.second);
        }
        // The Maestro's two stay where they are as RX A and RX B move a slice
        // from one to the other (roadmap 566): by the letters the one with A
        // would always be the upper, and the press would seem to do nothing.
        if (m_maestroPans.size() == 2) {
            const qsizetype first = ids.indexOf(m_maestroPans.at(0));
            const qsizetype second = ids.indexOf(m_maestroPans.at(1));
            if (first > second && second >= 0) {
                ids.swapItemsAt(first, second);
            }
        }
    }
    if (ids != m_panIds) {
        m_panIds = ids;
        qCInfo(lcMobile) << "pans for the views:" << ids;
        emit panIdsChanged();
    }
}

QString MobileEngine::shownPanId() const
{
    return m_shownPanId;
}

QVariantList MobileEngine::panViews() const
{
    QVariantList list;
    const RadioModel& rm = m_session.radioModel();
    for (const QString& id : m_panIds) {
        const PanadapterModel* p = rm.panadapter(id);
        if (!p) {
            continue;
        }
        list.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("centerMhz"), p->centerMhz()},
            {QStringLiteral("bandwidthMhz"), p->bandwidthMhz()},
            {QStringLiteral("rfGain"), p->rfGain()},
        });
    }
    return list;
}

double MobileEngine::panCenterMhzOf(const QString& panId) const
{
    const PanadapterModel* p = m_session.radioModel().panadapter(panId);
    return p ? p->centerMhz() : 0.0;
}

double MobileEngine::panBandwidthMhzOf(const QString& panId) const
{
    const PanadapterModel* p = m_session.radioModel().panadapter(panId);
    return p ? p->bandwidthMhz() : 0.0;
}

int MobileEngine::panRfGainOf(const QString& panId) const
{
    const PanadapterModel* p = m_session.radioModel().panadapter(panId);
    return p ? p->rfGain() : 0;
}

void MobileEngine::setSeveralPanViews(bool on)
{
    if (on == m_severalPanViews) {
        return;
    }
    m_severalPanViews = on;
    qCInfo(lcMobile) << "pan views:" << (on ? "several" : "one") << (spectrum3D() ? "3D" : "2D");
    emit displayLevelsChanged();
}

void MobileEngine::setPanViewPixels(const QString& panId, int width)
{
    if (panId.isEmpty()) {
        return;
    }
    if (width <= 0) {
        if (m_panViewWidths.remove(panId) > 0) {
            // No view shows it now: narrow, unless it is the one in focus.
            QTimer::singleShot(0, this, [this] {
                if (m_pan) {
                    narrowHiddenPans(m_pan->panId());
                }
            });
        }
        return;
    }
    if (m_panViewWidths.value(panId) == width) {
        return;
    }
    m_panViewWidths.insert(panId, width);
    m_panViewTimer.start();
}

void MobileEngine::sendPanViewWidths()
{
    for (auto it = m_panViewWidths.cbegin(); it != m_panViewWidths.cend(); ++it) {
        const QString& id = it.key();
        if (m_pan && m_pan->panId() == id) {
            continue;  // the main display's own (setPanPixels)
        }
        sendPanDimensions(id, m_narrowPans.remove(id));
    }
}

QString MobileEngine::viewedPanForStream(quint32 streamId, bool waterfall) const
{
    for (auto it = m_panViewWidths.cbegin(); it != m_panViewWidths.cend(); ++it) {
        const PanadapterModel* p = m_session.radioModel().panadapter(it.key());
        if (p && (waterfall ? p->wfStreamId() : p->panStreamId()) == streamId) {
            return it.key();
        }
    }
    return {};
}

QString MobileEngine::panViewsReport() const
{
    QStringList parts;
    for (const QString& id : m_panIds) {
        parts << QStringLiteral("%1%2 view=%3 sent=%4%5")
                     .arg(id, id == m_shownPanId ? QStringLiteral("*") : QString())
                     .arg(id == m_shownPanId ? m_panWidth : m_panViewWidths.value(id))
                     .arg(m_sentWidthByPan.value(id))
                     .arg(m_narrowPans.contains(id) ? QStringLiteral(" narrow") : QString());
    }
    return QStringLiteral("several=%1 3D=%2 sideBySide=%3 | %4")
        .arg(m_severalPanViews).arg(spectrum3DShown()).arg(panSideBySide()).arg(parts.join(QStringLiteral(" | ")));
}

void MobileEngine::focusPan(const QString& panId)
{
    RadioModel& rm = m_session.radioModel();
    if (panId.isEmpty() || (m_pan && m_pan->panId() == panId)) {
        return;
    }
    const int last = m_lastSliceOnPan.value(panId, -1);
    SliceModel* chosen = nullptr;
    for (SliceModel* s : rm.slices()) {
        if (s->panId() != panId) {
            continue;
        }
        if (s->sliceId() == last) {
            chosen = s;
            break;
        }
        if (!chosen || s->letter() < chosen->letter()) {
            chosen = s;
        }
    }
    if (!chosen) {
        qCInfo(lcMobile) << "pan view" << panId << "tapped: no slice on it";
        return;
    }
    qCInfo(lcMobile).noquote() << "pan view" << panId << "in focus: slice" << chosen->letter();
    selectSlice(chosen->sliceId());
}

void MobileEngine::closeOtherPanadapters()
{
    RadioModel& rm = m_session.radioModel();
    if (!m_pan) {
        return;
    }
    const QString keep = m_pan->panId();
    QStringList closing;
    for (PanadapterModel* pan : rm.panadapters()) {
        if (pan && pan->panId() != keep) {
            closing << pan->panId();
        }
    }
    closePanadapters(closing, keep);
}

void MobileEngine::closePanadapter(const QString& panId)
{
    RadioModel& rm = m_session.radioModel();
    if (rm.panadapters().size() < 2 || !rm.panadapter(panId)) {
        return;  // never the last one
    }
    // Transmit goes to a slice on the panadapter that stays in use.
    const auto used = [&rm](const QString& id) {
        const QList<SliceModel*> slices = rm.slices();
        return std::any_of(slices.cbegin(), slices.cend(), [&id](const SliceModel* s) { return s->panId() == id; });
    };
    QString keep = m_pan && m_pan->panId() != panId ? m_pan->panId() : QString();
    for (PanadapterModel* pan : rm.panadapters()) {
        if (pan && pan->panId() != panId && (keep.isEmpty() || (!used(keep) && used(pan->panId())))) {
            keep = pan->panId();
        }
    }
    // Every slice is on the one to close: the empty one goes instead.
    if (!used(keep) && used(panId)) {
        closePanadapters({keep}, panId);
        return;
    }
    closePanadapters({panId}, keep);
}

void MobileEngine::closePanadapters(const QStringList& closing, const QString& keep)
{
    RadioModel& rm = m_session.radioModel();
    for (SliceModel* s : rm.slices()) {
        if (s->isTxSlice() && closing.contains(s->panId())) {
            stopTransmit(QStringLiteral("TX slice's panadapter closed"));
            // Hand transmit to a slice that stays (the active one when it is
            // on the kept panadapter), as closing the TX slice itself does:
            // otherwise no slice transmits and PTT / TUNE stop (the user,
            // 2026-12-18, Windows preview: four slices, Close 3 other pans,
            // slice D left without TX).
            SliceModel* heir = (m_slice && m_slice->panId() == keep) ? m_slice : nullptr;
            for (SliceModel* o : rm.slices()) {
                if (!heir && o->panId() == keep) {
                    heir = o;
                }
            }
            if (heir) {
                qCInfo(lcMobile) << "TX slice" << s->letter() << "closes with its panadapter: transmit moves to"
                                 << heir->letter();
                heir->setTxSlice(true);
            }
        }
    }
    qCInfo(lcMobile) << "closing other panadapters" << closing << "keeping" << keep;
    for (const QString& id : closing) {
        rm.removePanadapter(id);
    }
}

// ---- This computer's audio devices (the Linux build, roadmap 91 e) ----------

namespace {
const QString kAudioOutputKey = QStringLiteral("AudioOutputDeviceId");
const QString kAudioInputKey = QStringLiteral("AudioInputDeviceId");

QVariantList audioDeviceList(const QList<QAudioDevice>& devices, const QAudioDevice& systemDefault,
                             const QByteArray& saved)
{
    QVariantList list;
    list.append(QVariantMap{{QStringLiteral("id"), QString()},
                            {QStringLiteral("name"), systemDefault.description().isEmpty()
                                                         ? MobileEngine::tr("System default")
                                                         : MobileEngine::tr("System default (%1)").arg(systemDefault.description())},
                            {QStringLiteral("current"), saved.isEmpty()}});
    bool found = saved.isEmpty();
    for (const QAudioDevice& d : devices) {
        list.append(QVariantMap{{QStringLiteral("id"), QString::fromUtf8(d.id())},
                                {QStringLiteral("name"), d.description()},
                                {QStringLiteral("current"), d.id() == saved}});
        found = found || d.id() == saved;
    }
    if (!found) {
        // The chosen one unplugged: kept, and the system's default used meanwhile.
        list.append(QVariantMap{{QStringLiteral("id"), QString::fromUtf8(saved)},
                                {QStringLiteral("name"), MobileEngine::tr("%1 (not connected)").arg(QString::fromUtf8(saved))},
                                {QStringLiteral("current"), true}});
    }
    return list;
}
} // namespace

bool MobileEngine::audioDevicesChoosable() const
{
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    return true;
#else
    return false;
#endif
}

QVariantList MobileEngine::audioOutputs() const
{
    return audioDeviceList(QMediaDevices::audioOutputs(), QMediaDevices::defaultAudioOutput(),
                           AppSettings::instance().value(kAudioOutputKey, QString()).toByteArray());
}

QVariantList MobileEngine::audioInputs() const
{
    return audioDeviceList(QMediaDevices::audioInputs(), QMediaDevices::defaultAudioInput(),
                           AppSettings::instance().value(kAudioInputKey, QString()).toByteArray());
}

void MobileEngine::setAudioOutputId(const QString& id)
{
    if (!audioDevicesChoosable()) {
        return;
    }
    QAudioDevice device = QMediaDevices::defaultAudioOutput();
    AudioDeviceSelection selection = AudioDeviceSelection::Fallback;
    if (id.isEmpty()) {
        AppSettings::instance().remove(kAudioOutputKey);
    } else {
        bool found = false;
        for (const QAudioDevice& d : QMediaDevices::audioOutputs()) {
            if (QString::fromUtf8(d.id()) == id) {
                device = d;
                found = true;
            }
        }
        if (!found) {
            return;
        }
        AppSettings::instance().setValue(kAudioOutputKey, id);
        selection = AudioDeviceSelection::OperatorChoice;
    }
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "audio output:" << (id.isEmpty() ? QStringLiteral("the system default") : device.description());
    if (m_audio) {
        QMetaObject::invokeMethod(m_audio, [audio = m_audio, device, selection] { audio->setOutputDevice(device, selection); },
                                  Qt::QueuedConnection);
    }
    emit audioDevicesChanged();
}

void MobileEngine::setAudioInputId(const QString& id)
{
    if (!audioDevicesChoosable()) {
        return;
    }
    QAudioDevice device = QMediaDevices::defaultAudioInput();
    AudioDeviceSelection selection = AudioDeviceSelection::Fallback;
    if (id.isEmpty()) {
        AppSettings::instance().remove(kAudioInputKey);
    } else {
        bool found = false;
        for (const QAudioDevice& d : QMediaDevices::audioInputs()) {
            if (QString::fromUtf8(d.id()) == id) {
                device = d;
                found = true;
            }
        }
        if (!found) {
            return;
        }
        AppSettings::instance().setValue(kAudioInputKey, id);
        selection = AudioDeviceSelection::OperatorChoice;
    }
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "audio input:" << (id.isEmpty() ? QStringLiteral("the system default") : device.description());
    if (m_audio) {
        QMetaObject::invokeMethod(m_audio, [audio = m_audio, device, selection] { audio->setInputDevice(device, selection); },
                                  Qt::QueuedConnection);
    }
    emit audioDevicesChanged();
}

void MobileEngine::addPanadapter()
{
    if (canAddPanadapter()) {
        m_session.radioModel().createPanadapter();
    }
}

// ---- CW ----------------------------------------------------------------------

namespace {
constexpr int kCwDecodedMaxChars = 2000;
const QString kCwDecoderKey = QStringLiteral("MobileCwDecoder");
}

void MobileEngine::wireCw()
{
    RadioModel& rm = m_session.radioModel();
    // Local sidetone follows the key the radio actually sends, and the
    // radio's sidetone, pitch and CW monitor gain.
    connect(&rm, &RadioModel::cwKeyDownChanged, this, [this](bool down) {
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, down] { audio->setCwKeyDown(down); }, Qt::QueuedConnection);
    });
    auto syncSidetone = [this] {
        const TransmitModel& tm = m_session.radioModel().transmitModel();
        const bool on = tm.cwSidetone();
        const float pitch = static_cast<float>(tm.cwPitch());
        const float volume = static_cast<float>(tm.monGainCw()) / 100.0f;
        AudioEngine* audio = m_audio;
        QMetaObject::invokeMethod(audio, [audio, on, pitch, volume] {
            if (CwSidetoneGenerator* sidetone = audio->cwSidetone()) {
                sidetone->setEnabled(on);
                sidetone->setPitchHz(pitch);
                sidetone->setVolume(volume);
            }
        }, Qt::QueuedConnection);
        emit cwChanged();
    };
    connect(&rm.transmitModel(), &TransmitModel::phoneStateChanged, this, syncSidetone);
    connect(&rm.transmitModel(), &TransmitModel::stateChanged, this, &MobileEngine::cwChanged);
    // Roadmap 419: the operator's break-in delay is sent again after a speed
    // change (the desktop's opt-in "hold break-in delay", always on here).
    rm.transmitModel().setHoldBreakInDelay(true);
    connect(&rm.transmitModel(), &TransmitModel::cwPitchChanged, this, &MobileEngine::repairCwPitch);

    // CWX (memories, CW text, Live) keys in the radio, which tells nothing of
    // the elements: a local keyer plays the same text at the same speed into
    // the sidetone, on its own thread against steady_clock (the desktop's
    // CwxLocalKeyer). Feedback only; it may drift a little from the radio.
    m_cwxLocalKeyer = std::make_unique<CwxLocalKeyer>();
    m_cwxLocalKeyer->setOnKeyDownChange([this](bool down, std::chrono::steady_clock::time_point when) {
        if (m_audio) {
            m_audio->setCwKeyDown(down, when);
        }
        if (down) {
            m_cwxSidetoneDowns.fetch_add(1, std::memory_order_relaxed);
            m_cwxSidetoneDownAt = when;
        } else if (m_cwxSidetoneDownAt.time_since_epoch().count() != 0) {
            m_cwxSidetoneKeyedMs.fetch_add(
                std::chrono::duration_cast<std::chrono::milliseconds>(when - m_cwxSidetoneDownAt).count(),
                std::memory_order_relaxed);
        }
    });
    connect(&rm.cwxModel(), &CwxModel::transmissionRequested, this, [this](const QString& text, int wpm) {
        if (m_audio) {
            m_audio->noteCwOverSpeed(wpm);
        }
        m_cwxSidetoneDowns.store(0, std::memory_order_relaxed);
        m_cwxSidetoneKeyedMs.store(0, std::memory_order_relaxed);
        qCInfo(lcMobile) << "CWX sidetone:" << text.size() << "characters at" << wpm << "WPM";
        if (m_cwxLocalKeyer) {
            m_cwxLocalKeyer->start(text, wpm);
        }
    });
    // Roadmap 411: each character the radio keys turns its letter.
    connect(&rm.cwxModel(), &CwxModel::charSent, this, [this](int) {
        if (!m_cwxTxText.isEmpty() && m_cwxTxKeyed < m_cwxTxMap.size()) {
            ++m_cwxTxKeyed;
            emit cwxTxChanged();
        }
    });
    // Also emitted by the disconnect at shutdown, after the keyer is gone.
    connect(&rm.cwxModel(), &CwxModel::transmissionCancelled, this, [this] {
        cwxTxDone("stopped");
        if (m_cwxLocalKeyer) {
            m_cwxLocalKeyer->stop();
        }
        if (m_repeatKind == QLatin1String("cw")) {
            cancelMacroRepeat(QStringLiteral("CW text cleared"));
        }
    });
    // A repeating CW memory's text drained from the radio's keyer (queue=0
    // can also come by itself, so only after our send). The radio is still
    // keyed then: its last character and the break-in delay follow, so the
    // gap is timed from the unkey, as Ian Gilchrist VK1HF's own build did
    // (roadmap 176): a long memory had a gap shorter than set by that much.
    connect(&rm.cwxModel(), &CwxModel::queueEmpty, this, [this] {
        cwxTxDone("keyed");
        if (m_repeatSending && m_repeatKind == QLatin1String("cw")) {
            if (m_session.radioModel().isRadioTransmitting()) {
                m_repeatAwaitUnkey = true;
                m_repeatUnkeyFallback.start();
            } else {
                scheduleMacroRepeat();
            }
        }
    });
    connect(&rm, &RadioModel::radioTransmittingChanged, this, [this](bool transmitting) {
        if (!transmitting && m_repeatAwaitUnkey) {
            m_repeatAwaitUnkey = false;
            m_repeatUnkeyFallback.stop();
            qCInfo(lcMobile) << "macro repeat: the radio unkeyed after the macro; the gap starts";
            scheduleMacroRepeat();
        }
    });

    // The radio refusing CW (e.g. another client sending CW/CWX) must not
    // leave the key silently dead: say why, at most every few seconds.
    // A FLEX-6600 once refused every key-down this way with no client
    // transmitting, until the radio was restarted; say so then.
    connect(&rm, &RadioModel::cwKeyRefused, this, [this](const QString& message) {
        static QElapsedTimer shown;
        if (!shown.isValid() || shown.elapsed() > 5000) {
            shown.start();
            const quint32 tx = m_session.radioModel().txClientHandle();
            const bool nobodyTransmitting = tx == 0 || tx == m_session.radioModel().ourClientHandle();
            qCWarning(lcMobile).noquote() << "CW refused by the radio:" << message
                << (nobodyTransmitting ? "(no client transmitting)" : "(another client transmitting)");
            setLastError(nobodyTransmitting && message.contains(QLatin1String("another client"))
                ? tr("The radio did not key CW: %1. No client is transmitting, so restarting the radio "
                     "should clear this.").arg(message)
                : tr("The radio did not key CW: %1").arg(message));
        }
    });
    // The radio's transmit state in the log, and whose it is.
    connect(&rm, &RadioModel::radioTransmittingChanged, this, [this](bool on) {
        static int last = -1;   // the signal also repeats an unchanged state
        if (int(on) == last) {
            return;
        }
        last = int(on);
        RadioModel& model = m_session.radioModel();
        qCInfo(lcMobile).noquote() << "radio transmitting:" << (on ? "yes" : "no")
            << (on ? (model.txClientHandle() == model.ourClientHandle() ? "(this app)" : "(another client)") : "");
        // Armed, each transmission starts the five minutes again.
        if (m_txArmedUntilMs != 0) {
            m_txArmedUntilMs = QDateTime::currentMSecsSinceEpoch() + kTxArmMs;
            emit txLockChanged();
        }
        // With MON on, the speaker comes back once the receive audio from
        // before the radio keyed has played out, for the radio's monitor.
        if (on && m_rxDucked && monitor()) {
            QTimer::singleShot(250, this, [this] {
                if (m_pttHeld && m_rxDucked && monitor()) {
                    duckReceive(false, "MON on, the radio transmitting");
                }
            });
        }
    });

    // Paddles: the elements are timed here (worker thread, steady_clock),
    // as the desktop's local iambic keyer; each edge goes to the radio over
    // NetCW at its scheduled instant and to the sidetone in the same step.
    m_iambicKeyer = std::make_unique<IambicKeyer>();
    m_iambicKeyer->setOnKeyDownChange([this](bool down, std::chrono::steady_clock::time_point when) {
        if (m_audio) {
            m_audio->setCwKeyDown(down, when);
        }
        m_paddleKeyDown.store(down, std::memory_order_relaxed);
        if (down) {
            m_paddleElements.fetch_add(1, std::memory_order_relaxed);
        }
        QMetaObject::invokeMethod(this, &MobileEngine::cwKeyDownChanged, Qt::QueuedConnection);
    });
    m_iambicKeyer->setOnRoutedKeyDownChange([this](bool down, std::chrono::steady_clock::time_point when,
                                                   const TxCoordinator::Request& input) {
        m_session.radioModel().queueProducerCwKeyEdge(input, down, QStringLiteral("cw:paddles"), 0, 0, when);
    });
    connect(&rm.transmitModel(), &TransmitModel::phoneStateChanged, this, &MobileEngine::syncIambicKeyer);

    m_cwDecoder = std::make_unique<CwRxModel>();
    m_cwAudio = std::make_unique<DecoderAudioModel>(rm, DecoderAudioModel::Consumer::Cw);
    connect(m_cwAudio.get(), &DecoderAudioModel::nativePcmReady, m_cwDecoder.get(), &CwRxModel::feed);
    connect(m_cwAudio.get(), &DecoderAudioModel::pcmReady, m_cwDecoder.get(), &CwRxModel::feedFixed24);
    connect(m_cwAudio.get(), &DecoderAudioModel::sourceReset, m_cwDecoder.get(), &CwRxModel::reset);
    connect(m_cwDecoder.get(), &CwRxModel::textDecoded, this, [this](const QString& text, float cost) {
        m_cwCostBins[std::clamp(int(cost * 10.0f), 0, 9)] += int(text.size());
        // As the desktop's Sens slider: uncertain letters (noise) stay out.
        if (cost >= 1.0f - cwDecoderSensitivity() / 100.0f * 0.9f) {
            m_cwDropped += int(text.size());
            return;
        }
        m_cwShown += int(text.size());
        appendCwDecoded(text);
        emit cwDecoderChanged();
    });
    connect(m_cwDecoder.get(), &CwRxModel::statsUpdated, this, [this](float pitch, float speed) {
        m_cwDecoderStats = QStringLiteral("%1 WPM  %2 Hz").arg(qRound(speed)).arg(qRound(pitch));
        emit cwDecoderChanged();
    });
    connect(this, &MobileEngine::modeChanged, this, &MobileEngine::updateCwDecoder);

    // RTTY, wired as the CW decoder: the slice's receive audio (before the
    // speaker's gain and mute) to the desktop's RttyDecoder, while the slice
    // is in RTTY mode.
    m_rttyDecoder = std::make_unique<RttyDecoder>();
    m_rttyAudio = std::make_unique<DecoderAudioModel>(rm, DecoderAudioModel::Consumer::Rtty);
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_rttyDecoder.get(), &RttyDecoder::feedPcmBlock);
    connect(m_rttyAudio.get(), &DecoderAudioModel::sourceReset, m_rttyDecoder.get(), &RttyDecoder::resetInput);
    connect(m_rttyDecoder.get(), &RttyDecoder::textDecoded, this, [this](const QString& text, float conf) {
        appendRttyGated(text, conf);
    });
    connect(m_rttyDecoder.get(), &RttyDecoder::statsUpdated, this, [this](float, float, float snrDb, bool locked) {
        // Only a change worth showing (the decoder reports often).
        if (locked != m_rttyLocked || std::abs(snrDb - m_rttySnrDb) >= 1.0f) {
            m_rttyLocked = locked;
            m_rttySnrDb = snrDb;
            emit rttyDecoderChanged();
        }
    });
    connect(this, &MobileEngine::modeChanged, this, [this] {
        // RTTY chosen for DIGL / DIGU lasts while the slice stays there.
        if (m_slice && m_slice->mode() != QLatin1String("DIGL") && m_slice->mode() != QLatin1String("DIGU")
            && AppSettings::instance().value(QStringLiteral("MobileRttyDigital")).toString() == QLatin1String("True")) {
            AppSettings::instance().setValue(QStringLiteral("MobileRttyDigital"), QStringLiteral("False"));
            AppSettings::instance().save();
        }
        updateRttyDecoder();
    });
    connect(this, &MobileEngine::radeChanged, this, &MobileEngine::updateRttyDecoder);

    // PSK31 / PSK63 on the same receive audio, into the same text and
    // squelch (its characters carry a quality on RTTY's confidence scale).
    m_pskDecoder = std::make_unique<PskDecoder>();
    // SSTV on the same receive audio (roadmap 327).
    setupSstv();
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_pskDecoder.get(), &PskDecoder::feedPcmBlock);
    connect(m_rttyAudio.get(), &DecoderAudioModel::sourceReset, m_pskDecoder.get(), &PskDecoder::resetInput);
    connect(m_pskDecoder.get(), &PskDecoder::textDecoded, this, [this](const QString& text, float quality) {
        appendRttyGated(text, quality);
    });
    // Olivia (roadmap 453): its S/N as the gate's confidence (about 3, the
    // synchroniser's edge of printing, keeps; 4 opens), its offset found
    // from the centre tapped.
    m_oliviaDecoder = std::make_unique<OliviaDecoder>();
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_oliviaDecoder.get(), &OliviaDecoder::feedPcmBlock);
    // Roadmap 467: RSID listens on the same audio (light: an FFT every 46 ms).
    m_rsid = std::make_unique<RsidDetector>();
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_rsid.get(), &RsidDetector::feedPcmBlock);
    // Roadmap 468: JS8 on the same audio while it runs.
    m_js8 = std::make_unique<Js8Engine>();
    m_js8TxHz = std::clamp(AppSettings::instance().value(QStringLiteral("MobileJs8TxHz"), QStringLiteral("1500")).toInt(), 500, 2500);
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_js8.get(), &Js8Engine::feed);
    connect(m_js8.get(), &Js8Engine::decoded, this, &MobileEngine::onJs8Decoded);
    connect(m_js8.get(), &Js8Engine::decoded, this, [](const QVariantMap& f) {
        qCInfo(lcMobile).noquote() << QStringLiteral("JS8 %1 %2 %3 %4 type %5 '%6' -> %7")
                                          .arg(f.value(QStringLiteral("utc")).toInt(), 6, 10, QLatin1Char('0'))
                                          .arg(f.value(QStringLiteral("snr")).toInt())
                                          .arg(f.value(QStringLiteral("dt")).toDouble(), 0, 'f', 1)
                                          .arg(f.value(QStringLiteral("freq")).toInt())
                                          .arg(f.value(QStringLiteral("type")).toInt())
                                          .arg(f.value(QStringLiteral("frame")).toString(), f.value(QStringLiteral("text")).toString());
    });
    connect(m_js8.get(), &Js8Engine::periodDecoded, this, [](qint64 periodMs, int frames) {
        qCInfo(lcMobile).noquote() << "JS8: period" << QDateTime::fromMSecsSinceEpoch(periodMs, QTimeZone::UTC).toString(QStringLiteral("HH:mm:ss"))
                                   << "decoded," << frames << "frames";
    });
    connect(m_rttyAudio.get(), &DecoderAudioModel::sourceReset, m_rsid.get(), &RsidDetector::reset);
    connect(m_rsid.get(), &RsidDetector::detected, this, &MobileEngine::onRsidDetected);
    connect(m_rttyAudio.get(), &DecoderAudioModel::sourceReset, m_oliviaDecoder.get(), &OliviaDecoder::resetInput);
    connect(m_oliviaDecoder.get(), &OliviaDecoder::textDecoded, this, [this](const QString& text, float snr) {
        appendRttyGated(text, std::clamp(0.5f + (snr - 2.0f) * 0.1f, 0.5f, 1.0f));
    });
    connect(m_oliviaDecoder.get(), &OliviaDecoder::statsUpdated, this, [this](double offsetHz, float snr, bool locked) {
        const int percent = std::clamp(qRound((snr - 2.0f) * 20.0f), 0, 100);
        if (locked != m_pskLocked || std::abs(percent - m_pskQuality) >= 5 || std::abs(offsetHz - m_oliviaOffsetHz) >= 0.5) {
            m_pskLocked = locked;
            m_pskQuality = percent;
            m_oliviaOffsetHz = offsetHz;
            m_oliviaSnr = snr;
            emit rttyDecoderChanged();
        }
    });
    connect(m_pskDecoder.get(), &PskDecoder::statsUpdated, this, [this](double trackedHz, float quality, bool locked) {
        const int percent = qRound((quality - 0.5f) * 200.0f);
        // Only a change worth showing (twice a second).
        if (locked != m_pskLocked || std::abs(percent - m_pskQuality) >= 5 || std::abs(trackedHz - m_pskTrackedHz) >= 0.5) {
            m_pskLocked = locked;
            m_pskQuality = percent;
            m_pskTrackedHz = trackedHz;
            emit rttyDecoderChanged();
        }
    });
}

namespace {
const QString kRttyDecoderKey = QStringLiteral("MobileRttyDecoder");
const QString kRttyMarkKey = QStringLiteral("MobileRttyMark");
const QString kRttyShiftKey = QStringLiteral("MobileRttyShift");
const QString kRttyBaudKey = QStringLiteral("MobileRttyBaud");
const QString kRttyReverseKey = QStringLiteral("MobileRttyReverse");
const QString kRttySquelchKey = QStringLiteral("MobileRttySquelch");
const QString kRttyDigitalKey = QStringLiteral("MobileRttyDigital");
constexpr int kAfskMarkHz = 2125;   // the amateur AFSK tones: mark 2125 Hz,
constexpr int kAfskShiftHz = 170;   // space 2295 Hz (170 Hz shift)
}

bool MobileEngine::rttyMode() const
{
    return m_slice && m_slice->mode() == QLatin1String("RTTY");
}

// How RTTY is received, as the amateur conventions have it: the radio's RTTY
// mode (lower sideband, the shown frequency the mark: the standard), or AFSK
// in DIGL (lower sideband, the mark tone 2125 Hz and the space 2295 Hz: the
// mark, the higher radio frequency, is the lower tone) or DIGU (upper
// sideband: the same tones the other way round, the mark the higher one).
// DIGL / DIGU only when RTTY was chosen for them (the RTTY tab) and FT8 /
// FT4 are not decoding, which use the same modes and audio.
QString MobileEngine::rttyVia() const
{
    if (!m_slice) {
        return {};
    }
    const QString mode = m_slice->mode();
    if (mode == QLatin1String("RTTY")) {
        return mode;
    }
    if ((mode == QLatin1String("DIGL") || mode == QLatin1String("DIGU")) && !m_digiOn && !radeActive()
        && AppSettings::instance().value(kRttyDigitalKey, QStringLiteral("False")).toString() == QLatin1String("True")) {
        return mode;
    }
    return {};
}

bool MobileEngine::rttyActive() const
{
    return !rttyVia().isEmpty();
}

void MobileEngine::setRttyVia(const QString& via)
{
    if (!m_slice || (via != QLatin1String("RTTY") && via != QLatin1String("DIGL") && via != QLatin1String("DIGU"))) {
        return;
    }
    // The signal being received, if any, before the way changes.
    const double mark = rttyMarkMhz();
    const bool digital = via != QLatin1String("RTTY");
    AppSettings::instance().setValue(kRttyDigitalKey, digital ? QStringLiteral("True") : QStringLiteral("False"));
    // RTTY chosen this way is the Digi tab's text mode (it may have been PSK).
    AppSettings::instance().setValue(QStringLiteral("MobileDigiTextMode"), QStringLiteral("RTTY"));
    AppSettings::instance().save();
    // FT8 / FT4 decode every DIGU / DIGL slice: RTTY there needs them off.
    if (digital && m_digiOn) {
        qCInfo(lcMobile) << "RTTY in" << via << ": FT8 / FT4 decoding off";
        setDigiRunning(false);
    }
    qCInfo(lcMobile) << "RTTY via" << via << "on slice" << m_slice->letter();
    if (m_slice->mode() != via) {
        setMode(via);  // modeChanged brings the decoder
        // The station stays tuned in: the RTTY mode shows the mark, DIGL /
        // DIGU the carrier, so the same number on the display put the signal
        // 2 kHz off the tones (the user, build 145: RTTY decoded SV1EKI,
        // DIGU nothing until the signal was tapped again).
        if (mark > 0.0) {
            const double dial = rttyDialFor(via, mark);
            qCInfo(lcMobile).noquote() << QStringLiteral("RTTY via %1: slice %2 to %3 MHz, the mark staying at %4 MHz")
                                              .arg(via, m_slice->letter())
                                              .arg(dial, 0, 'f', 6)
                                              .arg(mark, 0, 'f', 6);
            tuneTo(dial);
        }
    } else {
        updateRttyDecoder();
    }
}

// On by default, as the desktop's RTTY pane: choosing RTTY is the wish to
// read it.
bool MobileEngine::rttyDecoderEnabled() const
{
    return AppSettings::instance().value(kRttyDecoderKey, QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setRttyDecoderEnabled(bool on)
{
    AppSettings::instance().setValue(kRttyDecoderKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    updateRttyDecoder();
    emit rttyDecoderChanged();
}

QVariantMap MobileEngine::rtty() const
{
    const QString via = rttyVia();
    const bool digital = via == QLatin1String("DIGL") || via == QLatin1String("DIGU");
    const int mark = AppSettings::instance().value(kRttyMarkKey, QStringLiteral("0")).toInt();
    const int shift = AppSettings::instance().value(kRttyShiftKey, QStringLiteral("0")).toInt();
    const bool reversed = AppSettings::instance().value(kRttyReverseKey, QStringLiteral("False")).toString() == QLatin1String("True");
    const int toneHz = mark > 0 ? mark : (digital ? kAfskMarkHz : (m_slice ? m_slice->rttyMark() : kAfskMarkHz));
    const int shiftHz = shift > 0 ? shift : (!digital && m_slice && m_slice->rttyShift() > 0 ? m_slice->rttyShift() : kAfskShiftHz);
    const bool markUpper = (via == QLatin1String("DIGU")) != reversed;
    return {{QStringLiteral("mark"), mark},
            {QStringLiteral("shift"), shift},
            {QStringLiteral("baud"), AppSettings::instance().value(kRttyBaudKey, QStringLiteral("45.45")).toDouble()},
            {QStringLiteral("reverse"), AppSettings::instance().value(kRttyReverseKey, QStringLiteral("False")).toString()
                                            == QLatin1String("True")},
            {QStringLiteral("squelch"), AppSettings::instance().value(kRttySquelchKey, QStringLiteral("True")).toString()
                                            == QLatin1String("True")},
            // Roadmap 465 (Ian Gilchrist VK1HF, the user's A): the decoded
            // text at the spectrum's top, off the waterfall's newest lines.
            {QStringLiteral("textAtTop"), AppSettings::instance().value(QStringLiteral("MobileTextAtTop"), QStringLiteral("False")).toString()
                                              == QLatin1String("True")},
            // Roadmap 467: fldigi's RSID heard and sent.
            {QStringLiteral("rsid"), rsidOn()},
            // Auto: the radio's mark and shift in its RTTY mode; the
            // standard AFSK tones in DIGL / DIGU.
            {QStringLiteral("markHz"), toneHz},
            {QStringLiteral("shiftHz"), shiftHz},
            {QStringLiteral("via"), via},
            {QStringLiteral("sideband"), via == QLatin1String("DIGU") ? QStringLiteral("USB") : via.isEmpty() ? QString() : QStringLiteral("LSB")},
            // The tones the mark and the space arrive on (as the decoder
            // listens: upper sideband or Reverse puts the mark on the upper).
            {QStringLiteral("markTone"), markUpper ? toneHz + shiftHz : toneHz},
            {QStringLiteral("spaceTone"), markUpper ? toneHz : toneHz + shiftHz},
            {QStringLiteral("snr"), qRound(m_rttySnrDb)},
            {QStringLiteral("locked"), m_rttyLocked}};
}

void MobileEngine::setRtty(const QString& key, const QVariant& value)
{
    if (key == QLatin1String("mark")) {
        AppSettings::instance().setValue(kRttyMarkKey, QString::number(std::clamp(value.toInt(), 0, 3000)));
    } else if (key == QLatin1String("shift")) {
        AppSettings::instance().setValue(kRttyShiftKey, QString::number(std::clamp(value.toInt(), 0, 1000)));
    } else if (key == QLatin1String("baud")) {
        AppSettings::instance().setValue(kRttyBaudKey, QString::number(std::clamp(value.toDouble(), 20.0, 300.0)));
    } else if (key == QLatin1String("reverse")) {
        AppSettings::instance().setValue(kRttyReverseKey, value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
    } else if (key == QLatin1String("squelch")) {
        AppSettings::instance().setValue(kRttySquelchKey, value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        resetRttyGate();
    } else if (key == QLatin1String("rsid")) {
        AppSettings::instance().setValue(QStringLiteral("MobileRsid"), value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        AppSettings::instance().save();
        qCInfo(lcMobile) << "RSID:" << value.toBool();
        updateRsid();
        emit rttyDecoderChanged();
        return;
    } else if (key == QLatin1String("textAtTop")) {
        AppSettings::instance().setValue(QStringLiteral("MobileTextAtTop"), value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        qCInfo(lcMobile) << "decoded text at the spectrum's top:" << value.toBool();
    } else {
        return;
    }
    AppSettings::instance().save();
    updateRttyDecoder();
    emit rttyDecoderChanged();
}

void MobileEngine::testRttyFeed(const QString& text)
{
    if (!m_rttyDecoder || !m_rttyDecoder->isRunning()) {
        qCWarning(lcMobile) << "RTTY test: the decoder is not running";
        return;
    }
    static const char kLtrs[] = "\0E\nA SIU\rDRJNFCKTZLWHYPQOBG\0MXV\0";
    static const char kFigs[] = "\0003\n- \a87\r$4',!:(5\")2#6019?&\0./;\0";
    const QVariantMap r = rtty();
    const double mark = r.value(QStringLiteral("markHz")).toDouble();
    const double shift = r.value(QStringLiteral("shiftHz")).toDouble();
    // A standard signal (the mark the higher radio frequency) as the
    // receiver hears it: on lower sideband (RTTY, DIGL) the mark the lower
    // tone and the space the shift above it, on upper sideband (DIGU) the
    // other way round; reverse sends a signal of the opposite polarity.
    // "lsb:" / "usb:" first sends it as heard on that sideband whatever the
    // slice is in (a decoder on the other sideband must print nothing).
    QString body = text;
    bool usb = r.value(QStringLiteral("sideband")).toString() == QLatin1String("USB");
    if (body.startsWith(QLatin1String("lsb:")) || body.startsWith(QLatin1String("usb:"))) {
        usb = body.startsWith(QLatin1String("usb:"));
        body = body.mid(4);
    }
    const bool flipped = usb != r.value(QStringLiteral("reverse")).toBool();
    const double markTone = flipped ? mark + shift : mark;
    const double space = flipped ? mark : mark + shift;
    const double baud = r.value(QStringLiteral("baud")).toDouble();
    constexpr double kRate = 24000.0;
    std::vector<float> mono;
    double phase = 0.0;
    double bitClock = 0.0;
    const auto tone = [&](bool isMark, double bits) {
        bitClock += bits * kRate / baud;
        while (double(mono.size()) < bitClock) {
            phase += 2.0 * M_PI * (isMark ? markTone : space) / kRate;
            mono.push_back(float(0.3 * std::sin(phase)));
        }
    };
    const auto sendCode = [&](int code) {
        tone(false, 1.0);  // start
        for (int b = 0; b < 5; ++b) {
            tone((code >> b) & 1, 1.0);
        }
        tone(true, 1.5);  // stop
    };
    tone(true, baud * 0.5);  // half a second of mark
    sendCode(0x1F);
    sendCode(0x1F);
    bool figs = false;
    for (const QChar qc : body.toUpper()) {
        const char c = qc.toLatin1();
        int code = -1;
        bool needFigs = false;
        for (int i = 1; i < 32; ++i) {
            if (kLtrs[i] == c) { code = i; needFigs = false; break; }
        }
        if (code < 0) {
            for (int i = 1; i < 32; ++i) {
                if (kFigs[i] == c) { code = i; needFigs = true; break; }
            }
        }
        if (code < 0) {
            continue;
        }
        if (c != ' ' && c != '\n' && c != '\r' && needFigs != figs) {
            sendCode(needFigs ? 0x1B : 0x1F);
            figs = needFigs;
        }
        sendCode(code);
    }
    tone(true, baud * 0.5);
    // A little noise, as off the air.
    quint32 seed = 12345;
    for (float& v : mono) {
        seed = seed * 1664525u + 1013904223u;
        v += float((seed >> 8) / double(1 << 24) - 0.5) * 0.06f;
    }
    qCInfo(lcMobile) << "RTTY test:" << body.size() << "characters," << (usb ? "USB" : "LSB") << mono.size() / kRate << "s, mark tone" << markTone
                     << "space tone" << space << "baud" << baud << "via" << r.value(QStringLiteral("via")).toString();
    // Fed in real time, 100 ms at a time (the decoder's buffer holds 4 s),
    // the radio's audio held off meanwhile (both in one buffer garbled it).
    m_rttyAudio->setEnabled(false);
    auto samples = std::make_shared<std::vector<float>>(std::move(mono));
    auto at = std::make_shared<size_t>(0);
    auto* timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this, samples, at, timer] {
        const size_t n = std::min<size_t>(2400, samples->size() - *at);
        if (n == 0 || !m_rttyDecoder || !m_rttyDecoder->isRunning()) {
            timer->deleteLater();
            updateRttyDecoder();  // the radio's audio back
            return;
        }
        QByteArray stereo(int(n * 2 * sizeof(float)), Qt::Uninitialized);
        auto* out = reinterpret_cast<float*>(stereo.data());
        for (size_t i = 0; i < n; ++i) {
            out[2 * i] = out[2 * i + 1] = (*samples)[*at + i];
        }
        *at += n;
        m_rttyDecoder->feedAudio(stereo);
    });
    timer->start();
}

void MobileEngine::clearRttyText()
{
    resetRttyGate();
    m_rttyDecodedText.clear();
    m_rttyStripStart += m_rttyStrip.size();
    m_rttyStrip.clear();
    emit rttyDecoderChanged();
}

// The squelch (on by default): band noise decodes into a steady stream of
// letters. Measured on 15 m contest stations (2026-11-01), a clean
// signal's characters come at a confidence (the decoder's mark / space
// ratio at the stop bit) of 0.70-0.74, noise's at 0.50-0.60. A character
// of 0.70 or more opens the gate, bringing in the three before it that
// reached 0.60 (a call's first letters); inside a run, one below 0.60 is
// held until the next decides, and two close the gate.
void MobileEngine::appendRttyGated(const QString& text, float conf)
{
    constexpr float kOpen = 0.70f;
    constexpr float kKeep = 0.60f;
    qCDebug(lcMobile).noquote() << QStringLiteral("rtty char '%1' conf %2").arg(text).arg(conf, 0, 'f', 3);
    if (!rtty().value(QStringLiteral("squelch")).toBool()) {
        appendRttyDecoded(text);
        emit rttyDecoderChanged();
        return;
    }
    if (!m_rttyGateOpen) {
        if (conf >= kOpen) {
            m_rttyGateOpen = true;
            appendRttyDecoded(m_rttyGatePending + text);
            m_rttyGatePending.clear();
            emit rttyDecoderChanged();
        } else if (conf >= kKeep) {
            m_rttyGatePending = (m_rttyGatePending + text).right(3);
        } else {
            m_rttyGatePending.clear();
        }
    } else if (conf < kKeep) {
        if (!m_rttyGateHeld.isEmpty()) {
            resetRttyGate();
        } else {
            m_rttyGateHeld = text;
        }
    } else {
        appendRttyDecoded(m_rttyGateHeld + text);
        m_rttyGateHeld.clear();
        emit rttyDecoderChanged();
    }
}

void MobileEngine::resetRttyGate()
{
    m_rttyGateOpen = false;
    m_rttyGatePending.clear();
    m_rttyGateHeld.clear();
}

void MobileEngine::tuneToRtty(double mhz, bool onSignal)
{
    if (!m_slice || mhz <= 0.0) {
        return;
    }
    if (!onSignal) {
        tuneToSnapped(mhz);
        return;
    }
    // mhz is the signal's mark (its higher radio frequency).
    const QString via = rttyVia();
    const double hz = rttyDialFor(via, mhz);
    qCInfo(lcMobile).noquote() << QStringLiteral("rtty tune: slice %1 (%2) to %3 MHz for the mark at %4 MHz")
                                      .arg(m_slice->letter(), via.isEmpty() ? m_slice->mode() : via)
                                      .arg(hz, 0, 'f', 6)
                                      .arg(mhz, 0, 'f', 6);
    tuneTo(hz);
}

// Where the slice goes for a signal whose mark is markMhz, received by via:
// the radio's RTTY mode shows the mark; DIGL and DIGU show the carrier,
// placed so the tones land on the mark and space tones (DIGL: the mark at
// the mark tone below the carrier; DIGU: the space at the mark tone above
// it). The tones as rtty() has them for that way (Auto: the radio's in the
// RTTY mode, the standard AFSK tones in DIGL / DIGU).
double MobileEngine::rttyDialFor(const QString& via, double markMhz) const
{
    const bool digital = via == QLatin1String("DIGL") || via == QLatin1String("DIGU");
    const int mark = AppSettings::instance().value(kRttyMarkKey, QStringLiteral("0")).toInt();
    const int shift = AppSettings::instance().value(kRttyShiftKey, QStringLiteral("0")).toInt();
    const int toneHz = mark > 0 ? mark : (digital ? kAfskMarkHz : (m_slice ? m_slice->rttyMark() : kAfskMarkHz));
    const int shiftHz = shift > 0 ? shift : (!digital && m_slice && m_slice->rttyShift() > 0 ? m_slice->rttyShift() : kAfskShiftHz);
    double dial = markMhz;
    if (via == QLatin1String("DIGL")) {
        dial = markMhz + toneHz / 1e6;
    } else if (via == QLatin1String("DIGU")) {
        dial = markMhz - (toneHz + shiftHz) / 1e6;
    }
    return static_cast<double>(std::llround(dial * 1e6)) / 1e6;
}

// The mark is the higher radio frequency whichever way it is received
// (Reverse only tells the decoder which tone is which): the shown frequency
// in the RTTY mode, the mark tone below the carrier in DIGL, the upper tone
// above it in DIGU. Loggers and spots give RTTY on this frequency.
double MobileEngine::rttyMarkMhz() const
{
    const QVariantMap r = rtty();
    const QString via = r.value(QStringLiteral("via")).toString();
    if (!m_slice || via.isEmpty()) {
        return 0.0;
    }
    const double tone = r.value(QStringLiteral("markHz")).toDouble();
    const double shift = r.value(QStringLiteral("shiftHz")).toDouble();
    double mhz = m_slice->frequency();
    if (via == QLatin1String("DIGL")) {
        mhz -= tone / 1e6;
    } else if (via == QLatin1String("DIGU")) {
        mhz += (tone + shift) / 1e6;
    }
    return static_cast<double>(std::llround(mhz * 1e6)) / 1e6;
}

void MobileEngine::rttyAutotune()
{
    if (!m_slice || !rttyActive()) {
        return;
    }
    // Where a signal tuned in would be centred (its mark on the shown
    // frequency in the RTTY mode, the space a shift below; in DIGL / DIGU
    // its tones on the mark and space tones), and the passband's reach.
    const QVariantMap r = rtty();
    const QString via = r.value(QStringLiteral("via")).toString();
    const double shift = r.value(QStringLiteral("shiftHz")).toDouble();
    const double tone = r.value(QStringLiteral("markHz")).toDouble();
    double centre = m_slice->frequency() - shift / 2e6;
    if (via == QLatin1String("DIGL")) {
        centre = m_slice->frequency() - (tone + shift / 2.0) / 1e6;
    } else if (via == QLatin1String("DIGU")) {
        centre = m_slice->frequency() + (tone + shift / 2.0) / 1e6;
    }
    const double width = static_cast<double>(m_slice->filterHigh() - m_slice->filterLow());
    emit rttyAutotuneRequested(centre, std::max(150.0, width / 2.0), true);
}

void MobileEngine::rttyAutotuneNow(double markMhz, bool notify)
{
    // A spot's (no notice) can come before the radio has confirmed RTTY.
    if (!m_slice || (notify && !rttyActive())) {
        return;
    }
    if (markMhz > 0.0) {
        m_rttySpotTries = 0;
        tuneToRtty(markMhz, true);
        return;
    }
    // A spot's station between its transmissions: again each second for a
    // few, while the slice stays on the spot.
    if (!notify && m_rttySpotTries > 0) {
        --m_rttySpotTries;
        QTimer::singleShot(1000, this, [this] {
            if (m_rttySpotTries > 0 && m_slice && std::abs(rttyMarkMhz() - m_rttySpotMhz) < 1e-6) {
                emit rttyAutotuneRequested(m_rttySpotMhz, 150.0, false);
            }
        });
        return;
    }
    if (notify) {
        setLastError(tr("No RTTY signal heard near the slice: tune close to one (or tap it on the display), "
                        "then Autotune."));
    }
}

// As appendCwDecoded: the text as received (its own line breaks kept), and
// the strip with each run of whitespace as one space.
void MobileEngine::appendRttyDecoded(const QString& text)
{
    m_rttyDecodedText += text;
    if (m_rttyDecodedText.size() > kCwDecodedMaxChars) {
        m_rttyDecodedText = m_rttyDecodedText.right(kCwDecodedMaxChars);
    }
    for (const QChar c : text) {
        if (c.isSpace()) {
            if (!m_rttyStrip.isEmpty() && !m_rttyStrip.endsWith(QLatin1Char(' '))) {
                m_rttyStrip += QLatin1Char(' ');
            }
        } else if (c.isPrint()) {
            m_rttyStrip += c;
        }
    }
    constexpr int kStripMaxChars = 600;
    if (m_rttyStrip.size() > kStripMaxChars) {
        const int drop = int(m_rttyStrip.size()) - kStripMaxChars;
        m_rttyStrip.remove(0, drop);
        m_rttyStripStart += drop;
    }
}

void MobileEngine::setJs8Running(bool on)
{
    if (on == m_js8Running) {
        return;
    }
    m_js8Running = on;
    updateRttyDecoder();
}

void MobileEngine::updateRttyDecoder()
{
    if (!m_rttyDecoder || !m_rttyAudio) {
        return;
    }
    const QString via = rttyVia();
    const bool run = m_connected && rttyDecoderEnabled() && !via.isEmpty();
    const bool pskRun = m_connected && rttyDecoderEnabled() && pskActive();
    const bool sstvRun = m_connected && rttyDecoderEnabled() && sstvActive();
    // The radio's mark and shift (the "Auto" choice) followed while it runs.
    disconnect(m_rttyMarkConnection);
    disconnect(m_rttyShiftConnection);
    if (run) {
        m_rttyMarkConnection = connect(m_slice.data(), &SliceModel::rttyMarkChanged, this, &MobileEngine::updateRttyDecoder);
        m_rttyShiftConnection = connect(m_slice.data(), &SliceModel::rttyShiftChanged, this, &MobileEngine::updateRttyDecoder);
    }
    const bool js8Run = m_connected && (m_js8Running || js8Active());
    m_rttyAudio->setSlice(run || pskRun || sstvRun || js8Run ? m_slice.data() : nullptr);
    m_rttyAudio->setEnabled(run || pskRun || sstvRun || js8Run);
    if (m_js8) {
        m_js8->setRunning(js8Run);
    }
    updatePskDecoder(pskRun);
    updateRsid();
    updateSstvDecoder(sstvRun);
    if (run) {
        const QVariantMap r = rtty();
        const int tone = r.value(QStringLiteral("markHz")).toInt();
        const int shift = r.value(QStringLiteral("shiftHz")).toInt();
        const bool reverse = r.value(QStringLiteral("reverse")).toBool();
        // The two tones are the mark tone and the shift above it. A standard
        // signal (the mark the higher radio frequency) arrives on lower
        // sideband (the RTTY mode, DIGL) with its mark on the lower tone, on
        // upper sideband (DIGU) on the upper one; Reverse is for a signal of
        // the opposite polarity. The decoder takes the tone the mark arrives
        // on and puts the space the shift below it, or above it when its
        // polarity is reversed (on lower sideband without Reverse: silent on
        // R8UT's CQ until it was).
        const bool usb = via == QLatin1String("DIGU");
        const bool markUpper = usb != reverse;
        const int markTone = markUpper ? tone + shift : tone;
        const int spaceTone = markUpper ? tone : tone + shift;
        m_rttyDecoder->setMarkFreqHz(markTone);
        m_rttyDecoder->setShiftHz(shift);
        m_rttyDecoder->setBaudRate(float(r.value(QStringLiteral("baud")).toDouble()));
        m_rttyDecoder->setReversePolarity(spaceTone > markTone);
        if (!m_rttyDecoder->isRunning() || via != m_rttyRunVia || markTone != m_rttyRunMarkTone) {
            qCInfo(lcMobile) << "RTTY decoder on:" << via << (usb ? "USB" : "LSB") << "mark tone" << markTone
                             << "space tone" << spaceTone << "baud" << r.value(QStringLiteral("baud")).toDouble()
                             << (reverse ? "reversed" : "");
            m_rttyRunMarkTone = markTone;
            m_rttyRunVia = via;
            if (!m_rttyDecoder->isRunning()) {
                m_rttyDecoder->start();
            }
        }
    } else if (m_rttyDecoder->isRunning()) {
        m_rttyDecoder->stop();
        m_rttyLocked = false;
        m_rttyRunVia.clear();
        qCInfo(lcMobile) << "RTTY decoder off";
    }
    emit rttyDecoderChanged();
}

int MobileEngine::cwDecoderSensitivity() const
{
    // 70 by default (the desktop's 30 let most band noise through here:
    // measured, noise letters sit at cost 0.5-0.8, a clean signal's below 0.1).
    return std::clamp(AppSettings::instance().value(QStringLiteral("MobileCwDecoderSensitivity"), QStringLiteral("70")).toInt(), 0, 100);
}

void MobileEngine::setCwDecoderSensitivity(int sens)
{
    sens = std::clamp(sens, 0, 100);
    if (sens != cwDecoderSensitivity()) {
        AppSettings::instance().setValue(QStringLiteral("MobileCwDecoderSensitivity"), QString::number(sens));
        AppSettings::instance().save();
        emit cwDecoderChanged();
    }
}

// The decoder keeps listening with the app in the background (a tester left
// it on CW decode): marks in its text show what came while away. Back with
// nothing new, the away mark goes again.
void MobileEngine::markCwDecodedAway(bool away)
{
    const QString now = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    if (away) {
        if (!m_cwDecoder || !m_cwDecoder->isRunning()) {
            m_cwAwayMark.clear();
            return;
        }
        m_cwAwayMark = QStringLiteral("\n[away %1]\n").arg(now);
        m_cwStripBeforeAway = m_cwStripStart + m_cwStrip.size();
        appendCwDecoded(m_cwAwayMark);
        m_cwStripAfterAway = m_cwStripStart + m_cwStrip.size();
    } else if (!m_cwAwayMark.isEmpty()) {
        if (m_cwDecodedText.endsWith(m_cwAwayMark)) {
            m_cwDecodedText.chop(m_cwAwayMark.size());
            // The strip takes the mark back too, when nothing came after it.
            if (m_cwStripStart + m_cwStrip.size() == m_cwStripAfterAway && m_cwStripBeforeAway >= m_cwStripStart) {
                m_cwStrip.truncate(int(m_cwStripBeforeAway - m_cwStripStart));
            }
        } else {
            appendCwDecoded(QStringLiteral("\n[back %1]\n").arg(now));
        }
        m_cwAwayMark.clear();
    } else {
        return;
    }
    emit cwDecoderChanged();
}

// Decoded (and sent) CW: the text as received, and the strip over the
// waterfall: whitespace runs as one space, each character at a fixed place
// in the whole stream (m_cwStripStart counts the ones dropped from its
// front), so the strip's lines fill left to right, top then bottom, as
// writing does, and do not shift when old text is dropped.
void MobileEngine::appendCwDecoded(const QString& text)
{
    m_cwDecodedText += text;
    if (m_cwDecodedText.size() > kCwDecodedMaxChars) {
        m_cwDecodedText = m_cwDecodedText.right(kCwDecodedMaxChars);
    }
    for (const QChar c : text) {
        if (c.isSpace()) {
            if (!m_cwStrip.isEmpty() && !m_cwStrip.endsWith(QLatin1Char(' '))) {
                m_cwStrip += QLatin1Char(' ');
            }
        } else {
            m_cwStrip += c;
        }
    }
    constexpr int kStripMaxChars = 600;
    if (m_cwStrip.size() > kStripMaxChars) {
        const int drop = int(m_cwStrip.size()) - kStripMaxChars;
        m_cwStrip.remove(0, drop);
        m_cwStripStart += drop;
    }
}

void MobileEngine::updateCwDecoder()
{
    updateCwTune();
    syncDigiAudio();
    if (!m_cwDecoder || !m_cwAudio) {
        return;
    }
    const bool run = m_connected && cwDecoderEnabled() && cwMode() && m_slice;
    m_cwAudio->setSlice(run ? m_slice.data() : nullptr);
    m_cwAudio->setEnabled(run);
    if (run && !m_cwDecoder->isRunning()) {
        // Hand-sent and keyer CW, not noise read as 60 WPM elements.
        m_cwDecoder->setSpeedRange(8, 45);
        m_cwDecoder->start();
    } else if (!run && m_cwDecoder->isRunning()) {
        m_cwDecoder->stop();
    }
}

bool MobileEngine::cwMode() const
{
    return m_slice && (m_slice->mode() == QLatin1String("CW") || m_slice->mode() == QLatin1String("CWL"));
}

bool MobileEngine::cwKeyAvailable() const
{
    return m_connected && m_caps.canTransmit;
}

bool MobileEngine::cwxAvailable() const
{
    return cwKeyAvailable() && m_session.radioModel().hasRadioSideCwKeyer();
}

int MobileEngine::cwSpeed() const { return m_session.radioModel().transmitModel().cwSpeed(); }
int MobileEngine::cwPitch() const { return m_session.radioModel().transmitModel().cwPitch(); }
bool MobileEngine::cwBreakIn() const { return m_session.radioModel().transmitModel().cwBreakIn(); }

void MobileEngine::setCwSpeed(int wpm)
{
    if (!m_connected) {
        return;
    }
    wpm = std::clamp(wpm, 5, 100);
    // Roadmap 419: a delay chosen on this device in an earlier session arms
    // the hold before the first speed change of this one.
    TransmitModel& tx = m_session.radioModel().transmitModel();
    const int keptDelay = AppSettings::instance().value(QStringLiteral("MobileCwBreakInDelay"), 0).toInt();
    if (keptDelay > 0 && !tx.holdBreakInDelayArmed() && wpm != tx.cwSpeed()) {
        tx.setCwDelay(std::clamp(keptDelay, 0, 1000));
    }
    tx.setCwSpeed(wpm);
    m_session.radioModel().cwxModel().setSpeed(wpm);
}

int MobileEngine::cwFarnsworthWpm() const
{
    return AppSettings::instance().value(QStringLiteral("MobileCwFarnsworthWpm"), 0).toInt();
}

void MobileEngine::setCwFarnsworthWpm(int wpm)
{
    wpm = wpm <= 0 ? 0 : std::clamp(wpm, 3, 60);
    if (wpm == cwFarnsworthWpm()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileCwFarnsworthWpm"), wpm);
    AppSettings::instance().save();
    qCInfo(lcMobile) << "CW Farnsworth:" << (wpm > 0 ? QStringLiteral("%1 WPM overall").arg(wpm) : QStringLiteral("off"));
    emit cwChanged();
}

bool MobileEngine::spotTapAnswers() const
{
    // A link never transmits (roadmap 559).
    if (m_linkTuning) {
        return false;
    }
    // Answer by default, as since build 224 (the user, 2026-12-02: "252 answer").
    return AppSettings::instance().value(QStringLiteral("MobileSpotTapAnswers"), QStringLiteral("True")).toString()
           == QLatin1String("True");
}

void MobileEngine::setSpotTapAnswers(bool answers)
{
    if (answers == spotTapAnswers()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileSpotTapAnswers"), answers ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "a tap on a CW, RTTY or PSK spot:" << (answers ? "tunes and answers" : "tunes");
    emit spotTapAnswersChanged();
}

namespace {
// Roadmap 256: Farnsworth spacing for a CWX text. The radio's keyer has one
// speed and keeps every space it is sent, each 4 dots on top of the 3-dot
// letter gap (measured on a FLEX-6600M: 1, 2 and 3 spaces gave 447, 722
// and 996 ms at 18 WPM). So the gaps the ARRL's Farnsworth timing asks for
// (letter gap 3 ta / 19, word gap 7 ta / 19, ta = (60 c - 37.2 s) / (s c))
// are made of spaces, their count per gap chosen so the average comes out
// right (in 4-dot steps): timed by the radio, steady over any link. A word
// with a +/- speed modifier goes as it is (spaced, the modifier would end
// after its first letter).
QString farnsworthSpaced(const QString& text, int charWpm, int overallWpm)
{
    if (overallWpm <= 0 || overallWpm >= charWpm) {
        return text;
    }
    const double c = charWpm;
    const double s = overallWpm;
    const double dot = 1.2 / c;
    const double ta = (60.0 * c - 37.2 * s) / (s * c);
    const double perLetterGap = (3.0 * ta / 19.0 / dot - 3.0) / 4.0;   // spaces wanted
    const double perWordGap = (7.0 * ta / 19.0 / dot - 3.0) / 4.0;
    double errLetter = 0.0;
    double errWord = 0.0;
    QString out;
    const QStringList words = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (int w = 0; w < words.size(); ++w) {
        if (w > 0) {
            errWord += perWordGap;
            const int n = std::max(1, int(std::floor(errWord + 0.5)));
            errWord -= n;
            out += QString(n, QLatin1Char(' '));
        }
        const QString& word = words.at(w);
        int start = 0;
        while (start < word.size() && (word.at(start) == QLatin1Char('+') || word.at(start) == QLatin1Char('-'))
               && start + 1 < word.size()) {
            ++start;   // a speed modifier stays in front of its first letter
        }
        if (start > 0) {
            out += word;   // its letters spaced would end the modifier's word after one letter
            continue;
        }
        for (int i = 0; i < word.size(); ++i) {
            if (i > 0) {
                errLetter += perLetterGap;
                const int n = std::max(0, int(std::floor(errLetter + 0.5)));
                errLetter -= n;
                out += QString(n, QLatin1Char(' '));
            }
            out += word.at(i);
        }
    }
    return out;
}
} // namespace

void MobileEngine::repairCwPitch(int hz)
{
    // A radio that reports a CW pitch under 100 Hz (0 seen on a FLEX-6600,
    // its stored pitch for this client) has CW at zero beat silent and the
    // decoder deaf: 600 Hz (SmartSDR's default), once a session, and a
    // notice.
    if (hz >= 100 || !m_connected || m_cwPitchRepaired || !m_session.radioModel().usesFlexCommandPlane()) {
        return;
    }
    m_cwPitchRepaired = true;
    qCWarning(lcMobile) << "the radio reports a CW pitch of" << hz << "Hz: set to 600 Hz";
    setCwPitch(600);
    setLastError(tr("The radio's CW pitch was %1 Hz, so CW at zero beat was silent; it is now 600 Hz "
                    "(Controls › CW › Pitch).").arg(hz));
}

void MobileEngine::setCwPitch(int hz)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setCwPitch(std::clamp(hz, 100, 6000));
    }
}

bool MobileEngine::cwSidetone() const { return m_session.radioModel().transmitModel().cwSidetone(); }
int MobileEngine::cwSidetoneGain() const { return m_session.radioModel().transmitModel().monGainCw(); }

void MobileEngine::setCwSidetone(bool on)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setCwSidetone(on);
    }
}

void MobileEngine::setCwSidetoneGain(int gain)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setMonGainCw(std::clamp(gain, 0, 100));
    }
}

void MobileEngine::setCwBreakIn(bool on)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setCwBreakIn(on);
    }
}

int MobileEngine::cwBreakInDelay() const { return m_session.radioModel().transmitModel().cwDelay(); }

void MobileEngine::setCwBreakInDelay(int ms)
{
    // Roadmap 419: the operator's delay goes to the radio and is kept on this
    // device; TransmitModel's hold (on for this app's sessions) sends it again
    // after each speed change, where the radio would put its floor back.
    ms = std::clamp(ms, 0, 1000);
    AppSettings::instance().setValue(QStringLiteral("MobileCwBreakInDelay"), ms);
    AppSettings::instance().save();
    if (m_connected) {
        m_session.radioModel().transmitModel().setCwDelay(ms);
    }
}

namespace {
// Twelve, as the radio's CWX macros (F1-F12 on a keyboard).
constexpr int kCwMemoryCount = 12;
QString cwMemoryKey(int index)
{
    return QStringLiteral("MobileCwMemory%1").arg(index + 1);
}
const char* const kCwMemoryDefaults[kCwMemoryCount] = {
    "CQ CQ CQ DE {CALL} {CALL} K", "{CALL}", "5NN TU", "TU 73", "QRZ?", "AGN?",
    "QRL?", "R R TU 73", "", "", "", "",
};
} // namespace

QStringList MobileEngine::cwMemories() const
{
    QStringList list;
    for (int i = 0; i < kCwMemoryCount; ++i) {
        list << AppSettings::instance().value(cwMemoryKey(i), QString::fromLatin1(kCwMemoryDefaults[i])).toString();
    }
    return list;
}

void MobileEngine::setCwMemory(int index, const QString& text)
{
    if (index < 0 || index >= kCwMemoryCount) {
        return;
    }
    AppSettings::instance().setValue(cwMemoryKey(index), text.trimmed().toUpper());
    AppSettings::instance().save();
    emit cwMemoriesChanged();
}

void MobileEngine::sendCwMemory(int index)
{
    const QStringList list = cwMemories();
    if (index < 0 || index >= list.size() || list.at(index).isEmpty()) {
        return;
    }
    QString text = list.at(index);
    const QString call = m_session.radioModel().callsign().trimmed().toUpper();
    if (text.contains(QLatin1String("{CALL}")) && call.isEmpty()) {
        setLastError(tr("The radio has no callsign for {CALL}. Set it in Radio Setup (Setup › Radio › Callsign)."));
        return;
    }
    text.replace(QLatin1String("{CALL}"), call);
    if (text.contains(QLatin1String("{HIS}")) && m_workedCall.isEmpty()) {
        setLastError(tr("No call for {HIS}: pick a heard call on the CW tab or type it in the Log tab's Call field."));
        return;
    }
    text.replace(QLatin1String("{HIS}"), m_workedCall);
    // Roadmap 8: {NR} is the serial number (001 ...), nothing while it is off.
    text.replace(QLatin1String("{NR}"), cwSerialText());
    text = text.simplified();
    m_macroKeying = true;
    const bool sent = sendCwx(text);
    m_macroKeying = false;
    if (sent) {
        armMacroRepeat(QStringLiteral("cw"), index);
    }
}

bool MobileEngine::cwSerialOn() const
{
    return AppSettings::instance().value(QStringLiteral("MobileCwSerialOn"), QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setCwSerialOn(bool on)
{
    if (on == cwSerialOn()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileCwSerialOn"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "CW serial numbers" << (on ? "on, next" : "off") << (on ? cwSerialNext() : 0);
    emit cwSerialChanged();
}

int MobileEngine::cwSerialNext() const
{
    return std::max(1, AppSettings::instance().value(QStringLiteral("MobileCwSerialNext"), QStringLiteral("1")).toInt());
}

void MobileEngine::setCwSerialNext(int next)
{
    next = std::clamp(next, 1, 99999);
    if (next == cwSerialNext()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileCwSerialNext"), QString::number(next));
    AppSettings::instance().save();
    emit cwSerialChanged();
}

// Three digits as contests send them (001), more when it grows past 999.
// ---- Roadmap 334 A: contest mode ----
bool MobileEngine::contestOn() const
{
    return AppSettings::instance().value(QStringLiteral("MobileContestOn"), QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setContestOn(bool on)
{
    if (on == contestOn()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileContestOn"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "contest mode" << (on ? "on:" : "off") << (on ? contestName() : QString());
    emit contestChanged();
}

QString MobileEngine::contestName() const
{
    return AppSettings::instance().value(QStringLiteral("MobileContestName")).toString();
}

void MobileEngine::setContestName(const QString& name)
{
    const QString v = name.trimmed().toUpper();
    if (v == contestName()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileContestName"), v);
    AppSettings::instance().save();
    emit contestChanged();
}

QString MobileEngine::contestExchange() const
{
    return AppSettings::instance().value(QStringLiteral("MobileContestExchange"), QStringLiteral("{NR}")).toString();
}

void MobileEngine::setContestExchange(const QString& exchange)
{
    const QString v = exchange.trimmed().toUpper();
    if (v == contestExchange()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileContestExchange"), v);
    AppSettings::instance().save();
    emit contestChanged();
}

// The exchange as it goes out now: {NR} the next serial number (001 up).
QString MobileEngine::contestExchangeText() const
{
    QString t = contestExchange();
    t.replace(QStringLiteral("{NR}"), QStringLiteral("%1").arg(cwSerialNext(), 3, 10, QLatin1Char('0')));
    return t;
}

bool MobileEngine::contestDupePerMode() const
{
    return AppSettings::instance().value(QStringLiteral("MobileContestDupePerMode"), QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setContestDupePerMode(bool perMode)
{
    if (perMode == contestDupePerMode()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileContestDupePerMode"), perMode ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit contestChanged();
}

// The render tool's "kiwi HOST:PORT | off": the receiver saved under its
// host name if new, then chosen as the slice's RX antenna, as a tap would.
void MobileEngine::updateDeviceFlags()
{
    const QVariantMap a = amp(), k = kpa(), k5 = kpa500(), k5t = kat500(), p = pgxl(), t = tgxl(), g = ag();
    DeviceFlags f;
    f.amp = a.value(QStringLiteral("set")).toBool();
    f.kpa = k.value(QStringLiteral("set")).toBool();
    f.kpa500 = k5.value(QStringLiteral("set")).toBool();
    f.kat500 = k5t.value(QStringLiteral("set")).toBool();
    f.pgxl = p.value(QStringLiteral("present")).toBool();
    f.tgxl = t.value(QStringLiteral("present")).toBool();
    f.ag = g.value(QStringLiteral("present")).toBool();
    f.agAddress = !g.value(QStringLiteral("ip")).toString().isEmpty();
    f.operating = (f.amp && a.value(QStringLiteral("operate")).toString() == QLatin1String("OPERATE"))
        || (f.kpa && k.value(QStringLiteral("operate")).toString() == QLatin1String("OPERATE"))
        || (f.kpa500 && k5.value(QStringLiteral("operate")).toString() == QLatin1String("OPERATE"))
        || (f.pgxl && p.value(QStringLiteral("operate")).toBool());
    f.pgxlAlert = f.pgxl ? p.value(QStringLiteral("alert")).toString() : QString();
    f.tgxlAlert = f.tgxl ? t.value(QStringLiteral("alert")).toString() : QString();
    const auto faultOf = [](const QVariantMap& m) {
        return QVariantMap{{QStringLiteral("fault"), m.value(QStringLiteral("fault")).toString()},
                           {QStringLiteral("ifaceError"), m.value(QStringLiteral("ifaceError")).toString()}};
    };
    f.faults = QVariantMap{{QStringLiteral("amp"), faultOf(a)}, {QStringLiteral("kpa"), faultOf(k)},
                           {QStringLiteral("kpa500"), faultOf(k5)}, {QStringLiteral("kat500"), faultOf(k5t)}};
    if (!(f == m_devFlags)) {
        m_devFlags = f;
        emit deviceFlagsChanged();
    }
}

void MobileEngine::kiwiTrial(const QString& endpoint)
{
    if (endpoint.isEmpty() || endpoint == QLatin1String("off")) {
        stopKiwi();
        emit antennaChanged();
        return;
    }
    const QString name = endpoint.section(QLatin1Char(':'), 0, 0).section(QLatin1Char('.'), 0, 0);
    bool known = false;
    for (const QVariant& v : kiwiReceivers()) {
        known = known || v.toMap().value(QStringLiteral("name")).toString() == name;
    }
    if (!known && !addKiwiReceiver(name, endpoint)) {
        return;
    }
    setRxAntenna(QStringLiteral("KIWI:") + name);
}

void MobileEngine::setKiwiStatus(const QString& status)
{
    if (status != m_kiwiStatus) {
        m_kiwiStatus = status;
        emit kiwiChanged();
    }
}

// Roadmap 50, model C, as upstream's virtual RX antenna: a KiwiSDR replaces
// one Flex slice's receive audio. The radio is told nothing; the slice's Flex
// audio is muted and its volume, mute and pan steer the Kiwi instead; the
// Kiwi follows the slice's frequency, mode and filter, is silent while the
// radio transmits, and draws the slice's waterfall when it sends one.
void MobileEngine::startKiwi(const QString& name)
{
    QString address;
    for (const QVariant& v : kiwiReceivers()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString() == name) {
            address = m.value(QStringLiteral("address")).toString();
        }
    }
    if (address.isEmpty() || !m_slice) {
        return;
    }
    if (!m_kiwiActive.isEmpty()) {
        stopKiwi();
    }
    SliceModel* slice = m_slice;
    m_kiwiSlice = slice;
    m_kiwiSliceId = slice->sliceId();
    m_kiwiActive = name;
    m_kiwiSource = QStringLiteral("kiwi:") + name;
    m_kiwiTrialFrames = 0;
    m_kiwiWfMs = 0;
    m_kiwiTxMuted = false;
    qCInfo(lcMobile).noquote() << "kiwi: slice" << slice->sliceId() << "listens through" << name << address
                               << "as" << KiwiSdrClient::clientName() << "(Flex audio muted, nothing sent to the radio)";
    slice->setExternalReceiveAudioReplacementMute(true);

    auto* kiwi = new KiwiSdrClient(this);
    m_kiwiTrial = kiwi;
    m_kiwiConns << connect(kiwi, &KiwiSdrClient::stateChanged, this,
                           [this, kiwi, name](KiwiSdrClient::State state, const QString& detail) {
        qCInfo(lcMobile).noquote() << "kiwi: state" << QVariant::fromValue(state).toString() << detail;
        if (m_kiwiStopping || m_kiwiTrial != kiwi) {
            return;
        }
        if (KiwiSdrClient::stateHasReceiveAudio(state)) {
            kiwi->setAudioActive(true);
            pushKiwiAudio();
            syncKiwiTracking();
            setKiwiStatus(state == KiwiSdrClient::State::Camping
                              ? tr("%1: all its receivers are busy; following another listener").arg(name)
                              : tr("Listening through %1").arg(name));
        } else if (state == KiwiSdrClient::State::Error) {
            // Refused (busy, an external client not allowed, a time limit):
            // said in words, and the slice back on the Flex.
            setLastError(detail.isEmpty() ? tr("%1 did not take the connection.").arg(name) : detail);
            stopKiwi();
            emit antennaChanged();
        } else {
            setKiwiStatus(detail.isEmpty() ? tr("Connecting to %1…").arg(name) : detail);
        }
    });
    m_kiwiConns << connect(kiwi, &KiwiSdrClient::pcmFrameReady, m_audio,
                           [a = m_audio, src = m_kiwiSource](const PcmFrame& frame) { a->feedKiwiPcmFrame(src, frame); },
                           Qt::QueuedConnection);
    m_kiwiConns << connect(kiwi, &KiwiSdrClient::pcmFrameReady, this, [this](const PcmFrame&) {
        if (++m_kiwiTrialFrames % 1000 == 1) {
            qCInfo(lcMobile) << "kiwi: audio frames" << m_kiwiTrialFrames;
        }
    });
    // The S meter reads the Kiwi while it is the slice's receiver.
    m_kiwiConns << connect(kiwi, &KiwiSdrClient::meterReadingReady, this,
                           [this](const KiwiSdrProtocol::MeterReading& r) {
        if (r.valid && r.hasDbm && m_slice && m_slice->sliceId() == m_kiwiSliceId) {
            m_sMeterDbm = r.dbm;
            m_sMeterPending = true;
            FramePacer::instance()->requestTick();
        }
    });
    // Its waterfall replaces the Flex's rows on the slice's pan.
    m_kiwiConns << connect(kiwi, &KiwiSdrClient::waterfallRowReady, this,
                           [this](const QString& panId, const QVector<float>& bins, double lowMhz, double highMhz, quint32) {
        if (m_pan && m_pan->panId() == panId && m_kiwiSlice && m_kiwiSlice->panId() == panId) {
            m_kiwiWfMs = QDateTime::currentMSecsSinceEpoch();
            if (m_displayActive) {
                emit waterfallRow(bins, lowMhz, highMhz);
            }
        }
    });
    followServedSlice(slice);

    kiwi->setOperatorCallsign(qsoDefaults().value(QStringLiteral("myCall")).toString());
    syncKiwiTracking();
    pushKiwiAudio();
    syncKiwiTransmitMute();
    setKiwiStatus(tr("Connecting to %1…").arg(name));
    emit kiwiChanged();
    emit antennaChanged();
    kiwi->connectToEndpoint(address);
}

// What the receiver follows: the slice, its panadapter, and this radio's
// transmitting.
void MobileEngine::followServedSlice(SliceModel* slice)
{
    m_kiwiConns << connect(slice, &SliceModel::frequencyChanged, this, [this] { syncKiwiTracking(); });
    m_kiwiConns << connect(slice, &SliceModel::modeChanged, this, [this] { syncKiwiTracking(); });
    m_kiwiConns << connect(slice, &SliceModel::filterChanged, this, [this] { syncKiwiTracking(); });
    m_kiwiConns << connect(slice, &SliceModel::panIdChanged, this, [this] { syncKiwiTracking(); });
    m_kiwiConns << connect(slice, &SliceModel::audioGainChanged, this, [this] { pushKiwiAudio(); });
    m_kiwiConns << connect(slice, &SliceModel::audioMuteChanged, this, [this] { pushKiwiAudio(); });
    m_kiwiConns << connect(slice, &SliceModel::audioPanChanged, this, [this] { pushKiwiAudio(); });
    m_servedLetter = slice->letter();
    m_kiwiConns << connect(slice, &QObject::destroyed, this, [this] {
        // Closed by the operator, or gone with a connection that is about to
        // be seen as lost.
        keepRxForReconnect();
        QTimer::singleShot(2000, this, [this] {
            if (m_connected) {
                m_rxAgain.clear();
            }
        });
        stopKiwi();
        emit antennaChanged();
    });
    if (m_pan) {
        m_kiwiConns << connect(m_pan.data(), &PanadapterModel::infoChanged, this, [this] { syncKiwiTracking(); });
    }
    RadioModel& rm = m_session.radioModel();
    m_kiwiConns << connect(&rm.transmitModel(), &TransmitModel::moxChanged, this, [this] { syncKiwiTransmitMute(); });
    m_kiwiConns << connect(&rm.transmitModel(), &TransmitModel::tuneChanged, this, [this] { syncKiwiTransmitMute(); });
    m_kiwiConns << connect(&rm, &RadioModel::radioTransmittingChanged, this, [this] { syncKiwiTransmitMute(); });
    m_kiwiConns << connect(this, &MobileEngine::connectionStateChanged, this, [this] {
        if (m_connectionState != QLatin1String("connected")) {
            keepRxForReconnect();
            stopKiwi();
            emit antennaChanged();
        }
    });
}

void MobileEngine::stopKiwi()
{
    if (m_kiwiActive.isEmpty() || m_kiwiStopping) {
        return;
    }
    m_kiwiStopping = true;
    for (const QMetaObject::Connection& c : std::as_const(m_kiwiConns)) {
        disconnect(c);
    }
    m_kiwiConns.clear();
    if (auto* kiwi = qobject_cast<KiwiSdrClient*>(m_kiwiTrial.data())) {
        kiwi->disconnectFromEndpoint();
        kiwi->deleteLater();
    }
    if (auto* flex = qobject_cast<FlexReceiver*>(m_kiwiTrial.data())) {
        flex->close();
        flex->deleteLater();
    }
    m_kiwiTrial.clear();
    m_kiwiFlex = false;
    m_kiwiFftMs = 0;
    const QString src = m_kiwiSource;
    QMetaObject::invokeMethod(m_audio, [a = m_audio, src] {
        a->setKiwiSdrAudioSourceEnabled(src, false);
        a->setKiwiSdrAudioTransmitMuted(false);
    }, Qt::QueuedConnection);
    if (m_kiwiSlice) {
        // The Flex audio back as it was before (upstream: the mute it had).
        m_kiwiSlice->setExternalReceiveAudioReplacementMute(false, false);
    }
    qCInfo(lcMobile).noquote() << "kiwi:" << m_kiwiActive << "off after" << m_kiwiTrialFrames << "audio frames";
    m_kiwiActive.clear();
    m_kiwiSource.clear();
    m_kiwiSlice.clear();
    m_kiwiSliceId = -1;
    m_kiwiWfMs = 0;
    m_kiwiStatus.clear();
    m_kiwiStopping = false;
    emit kiwiChanged();
}

void MobileEngine::pushKiwiAudio()
{
    if (m_kiwiSource.isEmpty() || !m_kiwiSlice) {
        return;
    }
    const float gain = m_kiwiSlice->audioGain();
    const bool muted = m_kiwiSlice->audioMute();
    const int pan = m_kiwiSlice->audioPan();
    QMetaObject::invokeMethod(m_audio, [a = m_audio, src = m_kiwiSource, gain, muted, pan] {
        a->setKiwiSdrAudioSourceEnabled(src, true);
        a->setKiwiSdrAudioSourceGain(src, gain);
        a->setKiwiSdrAudioSourceMuted(src, muted);
        a->setKiwiSdrAudioSourcePan(src, pan);
    }, Qt::QueuedConnection);
}

void MobileEngine::syncKiwiTracking()
{
    if (!m_kiwiSlice) {
        return;
    }
    SliceModel* s = m_kiwiSlice;
    if (auto* flex = qobject_cast<FlexReceiver*>(m_kiwiTrial.data())) {
        FlexReceiver::Follow now{s->frequency(), s->mode(), s->filterLow(), s->filterHigh(), 0.0, 0.0};
        if (m_pan && m_pan->panId() == s->panId()) {
            now.centerMhz = m_pan->centerMhz();
            now.bandwidthMhz = m_pan->bandwidthMhz();
        }
        flex->follow(now);
        return;
    }
    auto* kiwi = qobject_cast<KiwiSdrClient*>(m_kiwiTrial.data());
    if (!kiwi) {
        return;
    }
    kiwi->setTrackedSlice(s->sliceId(), s->frequency(), s->mode(), s->filterLow(), s->filterHigh(), s->panId(),
                          BandSettings::bandForFrequency(s->frequency()), cwPitch());
    if (m_pan && m_pan->panId() == s->panId()) {
        kiwi->setWaterfallView(s->panId(), m_pan->centerMhz(), m_pan->bandwidthMhz());
    }
}

// Silent while the radio transmits or tunes (half duplex), as upstream's
// kiwiSdrTransmitMuteRequired.
void MobileEngine::syncKiwiTransmitMute()
{
    RadioModel& rm = m_session.radioModel();
    const bool tx = !rm.fullDuplexEnabled()
        && (rm.transmitModel().isTransmitting() || rm.transmitModel().isTuning() || rm.isRadioTransmitting());
    if (tx == m_kiwiTxMuted) {
        return;
    }
    m_kiwiTxMuted = tx;
    QMetaObject::invokeMethod(m_audio, [a = m_audio, tx] { a->setKiwiSdrAudioTransmitMuted(tx); }, Qt::QueuedConnection);
}

bool MobileEngine::contestReport() const
{
    return AppSettings::instance().value(QStringLiteral("MobileContestReport"), QStringLiteral("True")).toString()
           == QLatin1String("True");
}

void MobileEngine::setContestReport(bool on)
{
    if (on == contestReport()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileContestReport"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit contestChanged();
}

// Roadmap 334 A: Cabrillo 3.0 (wwrof.org/cabrillo): the header from the
// station and the contest settings, a QSO: line per contact. HF frequencies
// in kHz, 50 MHz and up by band; CW / PH / FM / RY / DG; sent and received
// as RST (when the exchange holds one) and the exchange.
QString MobileEngine::cabrilloText(const QList<QVariantMap>& all) const
{
    const QVariantMap d = qsoDefaults();
    const QString contest = contestName();
    // Only this contest's QSOs when the log names contests; else all.
    QList<QVariantMap> records;
    for (const QVariantMap& r : all) {
        if (contest.isEmpty() || r.value(QStringLiteral("CONTEST_ID")).toString().compare(contest, Qt::CaseInsensitive) == 0) {
            records.append(r);
        }
    }
    if (records.isEmpty()) {
        records = all;
    }
    const auto cabMode = [](const QVariantMap& r) {
        const QString m = r.value(QStringLiteral("MODE")).toString().toUpper();
        if (m == QLatin1String("CW")) return QStringLiteral("CW");
        if (m == QLatin1String("SSB") || m == QLatin1String("AM")) return QStringLiteral("PH");
        if (m == QLatin1String("FM")) return QStringLiteral("FM");
        if (m == QLatin1String("RTTY")) return QStringLiteral("RY");
        return QStringLiteral("DG");
    };
    const auto cabFreq = [](const QVariantMap& r) {
        const double mhz = r.value(QStringLiteral("FREQ")).toDouble();
        if (mhz > 0.0 && mhz < 30.0) return QString::number(qRound(mhz * 1000.0));
        static const QHash<QString, QString> bands{{QStringLiteral("6m"), QStringLiteral("50")}, {QStringLiteral("4m"), QStringLiteral("70")},
            {QStringLiteral("2m"), QStringLiteral("144")}, {QStringLiteral("1.25m"), QStringLiteral("222")},
            {QStringLiteral("70cm"), QStringLiteral("432")}, {QStringLiteral("33cm"), QStringLiteral("902")},
            {QStringLiteral("23cm"), QStringLiteral("1.2G")}, {QStringLiteral("13cm"), QStringLiteral("2.3G")}};
        return bands.value(r.value(QStringLiteral("BAND")).toString().toLower(), QString::number(qRound(mhz * 1000.0)));
    };
    QSet<QString> modes;
    int maxPower = 0;
    for (const QVariantMap& r : std::as_const(records)) {
        modes.insert(cabMode(r));
        maxPower = std::max(maxPower, r.value(QStringLiteral("TX_PWR")).toInt());
    }
    const QString myCall = d.value(QStringLiteral("myCall")).toString().toUpper();
    const bool report = contestReport();
    QStringList out;
    out << QStringLiteral("START-OF-LOG: 3.0")
        << QStringLiteral("CREATED-BY: OksaSDR %1").arg(appVersion())
        << QStringLiteral("CALLSIGN: %1").arg(myCall)
        << QStringLiteral("CONTEST: %1").arg(contest)
        << QStringLiteral("CATEGORY-OPERATOR: SINGLE-OP")
        << QStringLiteral("CATEGORY-BAND: ALL")
        << QStringLiteral("CATEGORY-MODE: %1").arg(modes.size() == 1 ? (*modes.cbegin() == QLatin1String("PH") ? QStringLiteral("SSB")
                                                                       : *modes.cbegin() == QLatin1String("RY") ? QStringLiteral("RTTY")
                                                                       : *modes.cbegin() == QLatin1String("DG") ? QStringLiteral("DIGI")
                                                                       : *modes.cbegin())
                                                                    : QStringLiteral("MIXED"))
        << QStringLiteral("CATEGORY-POWER: %1").arg(maxPower <= 0 ? QStringLiteral("HIGH") : maxPower <= 5 ? QStringLiteral("QRP")
                                                     : maxPower <= 100 ? QStringLiteral("LOW") : QStringLiteral("HIGH"))
        << QStringLiteral("CATEGORY-TRANSMITTER: ONE");
    if (const QString grid = d.value(QStringLiteral("myGrid")).toString(); !grid.isEmpty()) {
        out << QStringLiteral("GRID-LOCATOR: %1").arg(grid);
    }
    for (const QVariantMap& r : std::as_const(records)) {
        const QString date = r.value(QStringLiteral("QSO_DATE")).toString();
        const QString when = date.size() == 8 ? date.left(4) + QLatin1Char('-') + date.mid(4, 2) + QLatin1Char('-') + date.mid(6, 2) : date;
        const QString mine = r.value(QStringLiteral("STATION_CALLSIGN")).toString().isEmpty()
                                 ? myCall : r.value(QStringLiteral("STATION_CALLSIGN")).toString().toUpper();
        QStringList q{QStringLiteral("QSO:"), cabFreq(r).rightJustified(5), cabMode(r), when,
                      r.value(QStringLiteral("TIME_ON")).toString().left(4), mine.leftJustified(13)};
        if (report) q << r.value(QStringLiteral("RST_SENT")).toString().leftJustified(3);
        q << r.value(QStringLiteral("STX_STRING")).toString().leftJustified(6)
          << r.value(QStringLiteral("CALL")).toString().toUpper().leftJustified(13);
        if (report) q << r.value(QStringLiteral("RST_RCVD")).toString().leftJustified(3);
        // No transmitter id: single-op (it is for multi-transmitter logs).
        q << r.value(QStringLiteral("SRX_STRING")).toString();
        out << q.join(QLatin1Char(' '));
    }
    out << QStringLiteral("END-OF-LOG:");
    return out.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

bool MobileEngine::shareCabrillo(const QString& file)
{
    QString src = file.isEmpty() ? m_qsoLog->path() : file;
    if (!file.isEmpty()) {
        const QFileInfo f(file);
        if (!f.exists() || QDir(f.absolutePath()).canonicalPath() != QDir(logsDir()).canonicalPath()) {
            setLastError(tr("That log is no longer there."));
            return false;
        }
    }
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly)) {
        setLastError(tr("No contacts in the log yet."));
        return false;
    }
    // A QSO: line needs the station's own call (Radio Setup's callsign).
    if (qsoDefaults().value(QStringLiteral("myCall")).toString().isEmpty()) {
        setLastError(tr("Set the radio's callsign first (Radio Setup)."));
        return false;
    }
    const QList<QVariantMap> records = QsoLog::parseAdif(QString::fromUtf8(in.readAll()));
    if (records.isEmpty()) {
        setLastError(tr("No contacts in the log yet."));
        return false;
    }
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    const QString name = (contestName().isEmpty() ? QStringLiteral("contest") : contestName())
                         + QLatin1Char('-') + qsoDefaults().value(QStringLiteral("myCall")).toString().toUpper()
                         + QLatin1Char('-') + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd"));
    const QString path = QDir(dir).filePath(name + QStringLiteral(".log"));
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setLastError(tr("The log could not be prepared for sharing."));
        return false;
    }
    const QString text = cabrilloText(records);
    out.write(text.toUtf8());
    out.close();
    qCInfo(lcMobile).noquote() << "share Cabrillo:" << name << text.count(QStringLiteral("\nQSO:")) << "contacts";
    return shareOut(tr("%1 (Cabrillo)").arg(name), path, QStringLiteral("text/plain"));
}

QString MobileEngine::cwSerialText() const
{
    return cwSerialOn() ? QStringLiteral("%1").arg(cwSerialNext(), 3, 10, QLatin1Char('0')) : QString();
}

int MobileEngine::txFilterLow() const
{
    return m_session.radioModel().transmitModel().txFilterLow();
}

int MobileEngine::txFilterHigh() const
{
    return m_session.radioModel().transmitModel().txFilterHigh();
}

void MobileEngine::setTxFilterLow(int hz)
{
    if (m_connected && hz != txFilterLow()) {
        m_session.radioModel().transmitModel().setTxFilterLow(hz);
    }
}

void MobileEngine::setTxFilterHigh(int hz)
{
    if (m_connected && hz != txFilterHigh()) {
        m_session.radioModel().transmitModel().setTxFilterHigh(hz);
    }
}

QStringList MobileEngine::eqBandLabels() const
{
    QStringList labels;
    for (int b = 0; b < EqualizerModel::BandCount; ++b) {
        labels << EqualizerModel::bandLabel(static_cast<EqualizerModel::Band>(b));
    }
    return labels;
}

bool MobileEngine::eqTxEnabled() const
{
    return m_session.radioModel().equalizerModel().txEnabled();
}

bool MobileEngine::eqRxEnabled() const
{
    return m_session.radioModel().equalizerModel().rxEnabled();
}

QVariantList MobileEngine::eqTxBands() const
{
    QVariantList list;
    const EqualizerModel& eq = m_session.radioModel().equalizerModel();
    for (int b = 0; b < EqualizerModel::BandCount; ++b) {
        list << eq.txBand(static_cast<EqualizerModel::Band>(b));
    }
    return list;
}

QVariantList MobileEngine::eqRxBands() const
{
    QVariantList list;
    const EqualizerModel& eq = m_session.radioModel().equalizerModel();
    for (int b = 0; b < EqualizerModel::BandCount; ++b) {
        list << eq.rxBand(static_cast<EqualizerModel::Band>(b));
    }
    return list;
}

void MobileEngine::setEqEnabled(bool tx, bool on)
{
    if (!m_connected) {
        return;
    }
    EqualizerModel& eq = m_session.radioModel().equalizerModel();
    tx ? eq.setTxEnabled(on) : eq.setRxEnabled(on);
}

void MobileEngine::setEqBand(bool tx, int band, int dB)
{
    if (!m_connected || band < 0 || band >= EqualizerModel::BandCount) {
        return;
    }
    const auto b = static_cast<EqualizerModel::Band>(band);
    dB = std::clamp(dB, -10, 10);
    EqualizerModel& eq = m_session.radioModel().equalizerModel();
    if ((tx ? eq.txBand(b) : eq.rxBand(b)) != dB) {
        tx ? eq.setTxBand(b, dB) : eq.setRxBand(b, dB);
    }
}

void MobileEngine::resetEq(bool tx)
{
    for (int b = 0; b < EqualizerModel::BandCount; ++b) {
        setEqBand(tx, b, 0);
    }
}

QStringList MobileEngine::globalProfiles() const { return m_session.radioModel().globalProfiles(); }
QString MobileEngine::activeGlobalProfile() const { return m_session.radioModel().activeGlobalProfile(); }
QStringList MobileEngine::txProfiles() const { return m_session.radioModel().transmitModel().profileList(); }
QString MobileEngine::activeTxProfile() const { return m_session.radioModel().transmitModel().activeProfile(); }
QStringList MobileEngine::micProfiles() const { return m_session.radioModel().transmitModel().micProfileList(); }
QString MobileEngine::activeMicProfile() const { return m_session.radioModel().transmitModel().activeMicProfile(); }

namespace {
QString quotedProfileName(const QString& name)
{
    QString n = name.trimmed();
    n.remove(QLatin1Char('"'));
    return QLatin1Char('"') + n + QLatin1Char('"');
}
} // namespace

void MobileEngine::loadProfile(const QString& type, const QString& name)
{
    if (!m_connected || name.trimmed().isEmpty()) {
        return;
    }
    // A profile changes transmit settings (or the whole radio layout); never
    // load one under an active transmission.
    stopTransmit(QStringLiteral("profile load"));
    RadioModel& rm = m_session.radioModel();
    qCInfo(lcMobile) << "load" << type << "profile" << name;
    if (type == QLatin1String("global")) {
        rm.loadGlobalProfile(name);
    } else if (type == QLatin1String("transmit")) {
        rm.transmitModel().loadProfile(name);
    } else if (type == QLatin1String("mic")) {
        rm.transmitModel().loadMicProfile(name);
    }
}

void MobileEngine::saveProfile(const QString& type, const QString& name)
{
    if (!m_connected || name.trimmed().isEmpty()) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    qCInfo(lcMobile) << "save" << type << "profile" << name;
    if (type == QLatin1String("global")) {
        rm.sendCommand(QStringLiteral("profile global save ") + quotedProfileName(name));
    } else if (type == QLatin1String("transmit") || type == QLatin1String("mic")) {
        // "create" on a name that exists writes the settings in use over
        // that profile and makes it the current one (tried on a FLEX-6600M
        // with SmartSDR 4.3.16, the radio's Auto Save on and off; roadmap
        // 162): the app refused it with "delete it first", after upstream's
        // #2712. The profile tab asks before a save over a name in use.
        rm.sendCommand(QStringLiteral("profile %1 create ").arg(type) + quotedProfileName(name));
    }
}

void MobileEngine::deleteProfile(const QString& type, const QString& name)
{
    if (!m_connected || name.trimmed().isEmpty()
        || (type != QLatin1String("global") && type != QLatin1String("transmit") && type != QLatin1String("mic"))) {
        return;
    }
    qCInfo(lcMobile) << "delete" << type << "profile" << name;
    m_session.radioModel().sendCommand(QStringLiteral("profile %1 delete ").arg(type) + quotedProfileName(name));
}

int MobileEngine::agcThreshold() const
{
    return m_slice ? m_slice->agcThreshold() : 0;
}

void MobileEngine::setAgcThreshold(int value)
{
    value = std::clamp(value, 0, 100);
    if (m_slice && m_slice->agcThreshold() != value) {
        // By hand: Auto's value for this band and mode group is let go, so
        // it is not set over the operator's choice the next time.
        const QString key = agcAutoKey();
        if (!m_agcMeasuring && !key.isEmpty() && AppSettings::instance().contains(key)) {
            AppSettings::instance().remove(key);
            // Following the noise lets go with it (roadmap 48).
            for (const char* part : {"_floor", "_slope", "_width"}) {
                AppSettings::instance().remove(key + QLatin1String(part));
            }
            AppSettings::instance().save();
            m_agcNote = tr("Set by hand: Auto's value for this band and mode is let go.");
            emit agcAutoChanged();
        }
        m_slice->setAgcThreshold(value);
    }
}

int MobileEngine::rfGain() const
{
    return m_pan ? m_pan->rfGain() : 0;
}

QString MobileEngine::panScaleInfo() const
{
    if (!m_pan) {
        return QStringLiteral("no pan");
    }
    return QStringLiteral("ypixels %1, scale %2..%3 dBm")
        .arg(m_pan->fftYPixels())
        .arg(m_pan->minDbm(), 0, 'f', 0)
        .arg(m_pan->maxDbm(), 0, 'f', 0);
}

int MobileEngine::rfGainLow() const
{
    return m_pan && m_pan->hasRfGainRange() ? m_pan->rfGainLow() : -8;
}

int MobileEngine::rfGainHigh() const
{
    return m_pan && m_pan->hasRfGainRange() ? m_pan->rfGainHigh() : 32;
}

int MobileEngine::rfGainStep() const
{
    return m_pan && m_pan->hasRfGainRange() && m_pan->rfGainStep() > 0 ? m_pan->rfGainStep() : 8;
}

void MobileEngine::setRfGain(int gain)
{
    if (!m_pan || !m_connected) {
        return;
    }
    gain = std::clamp(gain, rfGainLow(), rfGainHigh());
    if (gain != m_pan->rfGain()) {
        m_session.radioModel().setPanRfGainFor(m_pan->panId(), gain);
    }
}

QVariantList MobileEngine::recentQsos() const
{
    QVariantList out;
    const QList<QVariantMap>& records = m_qsoLog->recent();
    for (qsizetype i = records.size() - 1; i >= 0; --i) {
        out << records.at(i);
    }
    return out;
}

QVariantList MobileEngine::allQsos(const QString& search, int limit) const
{
    const QString want = search.trimmed().toUpper();
    QVariantList out;
    const QList<QsoEntry>& all = m_qsoLog->entries();
    for (qsizetype i = all.size() - 1; i >= 0 && out.size() < limit; --i) {
        const QsoEntry& e = all.at(i);
        if (!want.isEmpty() && !e.call.contains(want)) {
            continue;
        }
        out << QVariantMap{{QStringLiteral("CALL"), e.call},
                           {QStringLiteral("BAND"), e.band},
                           {QStringLiteral("MODE"), e.mode},
                           {QStringLiteral("SUBMODE"), e.submode},
                           {QStringLiteral("QSO_DATE"), QString::number(e.date)},
                           {QStringLiteral("TIME_ON"), QStringLiteral("%1").arg(e.time, 4, 10, QLatin1Char('0'))}};
    }
    return out;
}

// A row of allQsos as its whole record: from the newest kept in memory, else
// read from the file (the same call, date and time; the newest such).
QVariantMap MobileEngine::qsoFull(const QVariantMap& row) const
{
    const QString call = row.value(QStringLiteral("CALL")).toString();
    const QString date = row.value(QStringLiteral("QSO_DATE")).toString();
    const QString time = row.value(QStringLiteral("TIME_ON")).toString().left(4);
    const auto same = [&](const QVariantMap& r) {
        return r.value(QStringLiteral("CALL")).toString().compare(call, Qt::CaseInsensitive) == 0
               && r.value(QStringLiteral("QSO_DATE")).toString() == date
               && r.value(QStringLiteral("TIME_ON")).toString().left(4) == time;
    };
    const QList<QVariantMap>& recent = m_qsoLog->recent();
    for (qsizetype i = recent.size() - 1; i >= 0; --i) {
        if (same(recent.at(i))) {
            return recent.at(i);
        }
    }
    QFile file(m_qsoLog->path());
    QVariantMap found;
    if (file.open(QIODevice::ReadOnly)) {
        QsoLog::parseAdifEach(file.readAll(), [&](QVariantMap&& r) {
            if (same(r)) {
                found = std::move(r);
            }
        });
    }
    return found.isEmpty() ? row : found;
}

bool MobileEngine::resendQso(const QVariantMap& record)
{
    const bool to32 = !logger32().value(QStringLiteral("host")).toString().isEmpty();
    const bool toUdp = !loggerUdp().value(QStringLiteral("host")).toString().isEmpty();
    if (!to32 && !toUdp) {
        setLastError(tr("No logging program to send to: set one in Setup › Logging."));
        return false;
    }
    if (to32) {
        logger32Queue(QsoLog::adifRecord(record));
    }
    if (toUdp) {
        loggerUdpSend(record);
    }
    qCInfo(lcMobile) << "QSO with" << record.value(QStringLiteral("CALL")).toString() << "sent again to"
                     << (to32 && toUdp ? "Logger32 and the logging program" : to32 ? "Logger32" : "the logging program");
    return true;
}

int MobileEngine::qsoCount() const
{
    return static_cast<int>(m_qsoLog->count());
}

// The run being worked (roadmap 141, Christoph Steinert DM5HF after a POTA
// activation of 126 QSOs in 1.5 h: the number on a line, to see the rate):
// the newest contacts back to the first gap of an hour or more, while the
// newest is under an hour old; the count and the rate per hour over their
// span (at least ten minutes, so the first few do not read as hundreds).
QVariantMap MobileEngine::qsoRun() const
{
    const QList<QsoEntry>& entries = m_qsoLog->entries();
    const auto minuteOf = [](const QsoEntry& e) -> qint64 {
        const QDate date(int(e.date / 10000), int(e.date / 100 % 100), int(e.date % 100));
        const QTime time(e.time / 100, e.time % 100);
        if (!date.isValid() || !time.isValid()) {
            return -1;
        }
        return QDateTime(date, time, QTimeZone::UTC).toSecsSinceEpoch() / 60;
    };
    const qint64 now = QDateTime::currentSecsSinceEpoch() / 60;
    int count = 0;
    qint64 newest = 0;
    qint64 oldest = 0;
    for (qsizetype i = entries.size() - 1; i >= 0; --i) {
        const qint64 minute = minuteOf(entries.at(i));
        if (minute < 0) {
            break;
        }
        if (count == 0) {
            if (now - minute >= 60 || minute - now > 5) {
                break;  // nothing logged in the last hour: no run
            }
            newest = minute;
        } else if (minute > oldest || oldest - minute >= 60) {
            break;  // a gap of an hour, or an older contact added later (an import)
        }
        oldest = minute;
        ++count;
    }
    if (count == 0) {
        return {};
    }
    const qint64 span = std::max<qint64>(newest - oldest, 10);
    return {{QStringLiteral("count"), count},
            {QStringLiteral("perHour"), count >= 2 ? int(std::lround(count * 60.0 / double(span))) : 0}};
}

bool MobileEngine::logBackToCall() const
{
    return AppSettings::instance().value(QStringLiteral("MobileLogBackToCall"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setLogBackToCall(bool on)
{
    if (on == logBackToCall()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileLogBackToCall"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "log tab: after logging:" << (on ? "back to the call" : "the keyboard away");
    emit logBackToCallChanged();
}

QString MobileEngine::qrzUser() const
{
    return QrzLookupSettings::username();
}

QString MobileEngine::qrzStatus() const
{
    return m_qrzStatus;
}

QString MobileEngine::qrzStatusKind() const
{
    return m_qrzStatusKind;
}

QString MobileEngine::myGrid() const
{
    const QString gps = m_session.radioModel().gpsGrid();
    if (!gps.isEmpty()) {
        return gps;
    }
    return AppSettings::instance().value(QStringLiteral("MobileMyGrid")).toString();
}

void MobileEngine::setMyGrid(const QString& grid)
{
    AppSettings::instance().setValue(QStringLiteral("MobileMyGrid"), grid.trimmed().toUpper());
    AppSettings::instance().save();
    emit qrzChanged();
}

void MobileEngine::setQrzAccount(const QString& user, const QString& password)
{
    CallsignLookupService& lookup = CallsignLookupService::instance();
    QrzLookupSettings::setUsername(user.trimmed());
    if (user.trimmed().isEmpty()) {
        removeSecret(QStringLiteral("qrz_password"));
        lookup.savePassword(QString());
    } else {
        if (!password.isEmpty()) {
            saveSecret(QStringLiteral("qrz_password"), password);
        }
        lookup.savePassword(password.isEmpty() ? loadSecret(QStringLiteral("qrz_password")) : password);
    }
    lookup.reloadConfiguration();
    qCInfo(lcMobile) << "QRZ.com account" << (user.trimmed().isEmpty() ? "removed" : "set");
    m_qrzStatus.clear();
    m_qrzStatusKind.clear();
    const QString pass = password.isEmpty() ? loadSecret(QStringLiteral("qrz_password")) : password;
    if (!user.trimmed().isEmpty()) {
        if (pass.isEmpty()) {
            m_qrzStatusKind = QStringLiteral("failed");
            m_qrzStatus = tr("Type the QRZ.com password too.");
        } else {
            m_qrzStatusKind = QStringLiteral("checking");
            m_qrzStatus = tr("Signing in to QRZ.com…");
            lookup.testLogin(user.trimmed(), pass);
        }
    }
    emit qrzChanged();
    if (!m_lookupCall.isEmpty()) {
        lookup.lookup(m_lookupCall, true);
    }
}

void MobileEngine::lookupCallsign(const QString& call)
{
    const QString c = call.trimmed().toUpper();
    m_lookupCall = c;
    m_callLookup.clear();
    emit callLookupChanged();
    startLookup(c);
}

void MobileEngine::lookupStation(const QString& call)
{
    const QString c = call.trimmed().toUpper();
    m_stationCall = c;
    m_stationInfo.clear();
    emit stationInfoChanged();
    startLookup(c);
}

void MobileEngine::startLookup(const QString& call)
{
    if (call.size() < 3) {
        return;
    }
    CallsignLookupService& lookup = CallsignLookupService::instance();
    if (!m_session.radioModel().callsign().isEmpty()) {
        lookup.setOwnCallsign(m_session.radioModel().callsign());
    }
    lookup.lookup(call);
}

void MobileEngine::applyCallInfo(const CallsignInfo& info)
{
    const QVariantMap m = callInfoMap(info);
    completePendingQso(info.call, m);
    if (info.call.compare(m_stationCall, Qt::CaseInsensitive) == 0) {
        m_stationInfo = m;
        emit stationInfoChanged();
    }
    if (info.call.compare(m_lookupCall, Qt::CaseInsensitive) != 0) {
        return;
    }
    m_callLookup = m;
    emit callLookupChanged();
}

QVariantMap MobileEngine::callInfoMap(const CallsignInfo& info) const
{
    QVariantMap m{{QStringLiteral("call"), info.call}, {QStringLiteral("name"), info.prefixOnly ? QString() : info.displayName()},
                  {QStringLiteral("firstName"), info.prefixOnly ? QString() : info.firstName.trimmed()},
                  {QStringLiteral("qth"), info.prefixOnly ? QString() : info.displayLocation()},
                  {QStringLiteral("country"), info.country}, {QStringLiteral("grid"), info.grid},
                  {QStringLiteral("prefixOnly"), info.prefixOnly}, {QStringLiteral("lotw"), info.lotw},
                  {QStringLiteral("eqsl"), info.eqsl}, {QStringLiteral("mailQsl"), info.mailQsl},
                  {QStringLiteral("continent"), info.continent}, {QStringLiteral("cqZone"), info.cqZone}};
    if (info.distanceKm >= 0.0) {
        m.insert(QStringLiteral("distanceKm"), qRound(info.distanceKm));
        m.insert(QStringLiteral("bearing"), qRound(info.bearingDeg));
    }
    // Country, continent and CQ zone from cty.dat where the lookup left
    // them out (QRZ.com gives the country only).
    if (info.prefixOnly || info.country.isEmpty() || info.continent.isEmpty() || info.cqZone <= 0) {
        if (const DxccEntity* e = m_cty->entityForCallsign(info.call)) {
            if (info.country.isEmpty()) {
                m.insert(QStringLiteral("country"), e->name);
            }
            if (info.continent.isEmpty()) {
                m.insert(QStringLiteral("continent"), e->continent);
            }
            if (info.cqZone <= 0) {
                m.insert(QStringLiteral("cqZone"), e->cqZone);
            }
        }
    }
    return m;
}

void MobileEngine::update3DGuard()
{
    const int running = spectrum3DShown() && qApp->applicationState() == Qt::ApplicationActive ? 1 : 0;
    AppSettings& settings = AppSettings::instance();
    if (settings.value(QStringLiteral("Mobile3DRunning"), 0).toInt() != running) {
        settings.setValue(QStringLiteral("Mobile3DRunning"), running);
        settings.save();
    }
}

void MobileEngine::disable3DTooSlow()
{
    if (!spectrum3D()) {
        return;
    }
    // Every view reports the same slow frames: one step for them together.
    if (m_3DDropped.isValid() && m_3DDropped.elapsed() < 10000) {
        return;
    }
    m_3DDropped.start();
    // Several panadapters in view (roadmap 602): one of them to 2D at a
    // time, only as many as needed, the chosen one last. Kept over a start,
    // until 3D is turned on again in View.
    const int side3D = m_severalPanViews ? std::min<int>(sideViews3D(), int(m_panViewWidths.size())) : 0;
    if (side3D > 0) {
        qCInfo(lcMobile) << "3D view too slow in" << side3D + 1 << "panadapters: 3D in" << side3D;
        setDisplayInt("Mobile3DSideViews", side3D - 1);
        emit views3DChanged();
        setLastError(tr("The 3D view was too slow in %1 panadapters on this device: one of them shows 2D now. "
                        "Turn 3D on again in View to try it in all.").arg(side3D + 1));
        return;
    }
    setSpectrum3D(false);
    setLastError(tr("The 3D view was too slow on this device and was switched off; "
                    "the 2D waterfall is shown. It can be turned on again in View."));
}

QString MobileEngine::qsoLogLocation() const
{
#if defined(Q_OS_IOS)
    return tr("Files › On My iPhone / iPad › OksaSDR › oksasdr-log.adi");
#elif defined(Q_OS_ANDROID)
#ifdef OKSASDR_TRIAL
    return m_qsoLog->mirrorOk() ? QStringLiteral("Files › Documents › OksaSDR Trial › oksasdr-log.adi")
#else
    return m_qsoLog->mirrorOk() ? tr("Files › Documents › OksaSDR › oksasdr-log.adi")
#endif
                                : tr("In the app only; Share the log gives a copy.");
#else
    return QDir::toNativeSeparators(m_qsoLog->path());
#endif
}

// The file is read here (an Android content:// URL is read best on this
// thread); parsing, the duplicate check and the write run in a worker, so
// a logbook of tens of thousands of contacts does not hold the display
// (an import of 20 000 froze it, and iOS closed the app). Records are
// taken one at a time: only the new contacts' entries stay in memory.
// adifImported() brings the result.
void MobileEngine::importAdif(const QUrl& url)
{
    if (m_importing) {
        emit adifImported({{QStringLiteral("error"), tr("An import is already running.")}});
        return;
    }
    if (!m_qsoLog->isLoaded()) {
        emit adifImported({{QStringLiteral("error"), tr("The log is still being read; try again in a moment.")}});
        return;
    }
    // Android hands a content:// URL, which QFile reads as it is; iOS and
    // the desktop a file URL.
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcMobile) << "ADIF import: cannot open" << url << file.errorString();
        emit adifImported({{QStringLiteral("error"), tr("The file could not be opened.")}});
        return;
    }
    QByteArray data = file.readAll();
    QSet<QString> have;
    have.reserve(m_qsoLog->count());
    for (const QsoEntry& e : m_qsoLog->entries()) {
        have.insert(QsoLog::dedupeKey(e));
    }
    m_importing = true;
    const QString path = m_qsoLog->path();
    const QString mirror = m_qsoLog->mirrorPath();
    QThread* worker = QThread::create([this, data = std::move(data), have = std::move(have), path, mirror]() mutable {
        QElapsedTimer timer;
        timer.start();
        int found = 0;
        int duplicates = 0;
        QString adif;
        QList<QsoEntry> entries;
        QList<QVariantMap> newest;
        QsoLog::parseAdifEach(data, [&](QVariantMap&& r) {
            ++found;
            if (r.value(QStringLiteral("CALL")).toString().trimmed().isEmpty()) {
                return;
            }
            if (!r.contains(QStringLiteral("BAND")) && r.contains(QStringLiteral("FREQ"))) {
                r.insert(QStringLiteral("BAND"), QsoLog::bandOf(r.value(QStringLiteral("FREQ")).toDouble()));
            }
            const QsoEntry e = QsoLog::entryOf(r);
            const QString k = QsoLog::dedupeKey(e);
            if (have.contains(k)) {
                ++duplicates;
                return;
            }
            have.insert(k);
            adif += QsoLog::adifRecord(r) + QLatin1Char('\n');
            entries.append(e);
            newest.append(std::move(r));
            if (newest.size() > 2 * QsoLog::kRecent) {
                newest.remove(0, newest.size() - QsoLog::kRecent);
            }
        });
        data.clear();
        bool mirrorOk = false;
        const bool written = QsoLog::writeText(path, mirror, adif, &mirrorOk);
        const qint64 ms = timer.elapsed();
        QMetaObject::invokeMethod(this, [this, entries = std::move(entries), newest = std::move(newest), found, duplicates,
                                         written, mirrorOk, ms] {
            m_importing = false;
            if (found == 0) {
                emit adifImported({{QStringLiteral("error"), tr("No contacts found in the file (is it ADIF?).")}});
                return;
            }
            if (!written) {
                emit adifImported({{QStringLiteral("error"), tr("The log file could not be written.")},
                                   {QStringLiteral("imported"), 0},
                                   {QStringLiteral("duplicates"), duplicates}});
                return;
            }
            m_qsoLog->addWritten(entries, newest, mirrorOk);
            qCInfo(lcMobile) << "ADIF import:" << entries.size() << "imported," << duplicates << "already in the log, in"
                             << ms << "ms";
            emit qsoLogChanged();
            emit adifImported({{QStringLiteral("imported"), int(entries.size())}, {QStringLiteral("duplicates"), duplicates}});
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

const QString kAmpMakersKey = QStringLiteral("MobileAmpMakers");

QStringList MobileEngine::ampMakersShown() const
{
    return AppSettings::instance().value(kAmpMakersKey, QString()).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
}

void MobileEngine::toggleAmpMaker(const QString& maker)
{
    QStringList makers = ampMakersShown();
    if (makers.contains(maker)) {
        makers.removeAll(maker);
    } else {
        makers << maker;
    }
    AppSettings::instance().setValue(kAmpMakersKey, makers.join(QLatin1Char(',')));
    AppSettings::instance().save();
    emit ampMakersChanged();
}

const QString kHapticsKey = QStringLiteral("MobileHaptics");
const QString kUsageOnKey = QStringLiteral("MobileUsageOn");
const QString kUsageKey = QStringLiteral("MobileUsage");

bool MobileEngine::meterStateColourOnly() const
{
    return AppSettings::instance().value(QStringLiteral("MobileMeterStateColourOnly"), QStringLiteral("True")).toString()
        == QLatin1String("True");
}

void MobileEngine::setMeterStateColourOnly(bool on)
{
    if (on == meterStateColourOnly()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileMeterStateColourOnly"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "meter state words:" << (on ? "colour only" : "with OPER / STBY");
    emit meterStateColourOnlyChanged();
}

bool MobileEngine::mouseHints() const
{
    return AppSettings::instance().value(QStringLiteral("MobileMouseHints"), QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setMouseHints(bool on)
{
    if (on == mouseHints()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileMouseHints"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "explanations by a resting mouse:" << (on ? "on" : "off");
    emit mouseHintsChanged();
}

bool MobileEngine::hapticsOn() const
{
    return AppSettings::instance().value(kHapticsKey, QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setHapticsOn(bool on)
{
    if (on == hapticsOn()) {
        return;
    }
    AppSettings::instance().setValue(kHapticsKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "felt taps:" << (on ? "on" : "off");
    emit hapticsChanged();
}

// ---- Roadmap 368: the usage summary (Ian Gilchrist VK1HF) -----------------
// Counted on this device only while On, off by default; never sent by the
// app: Send opens the mail app with the summary, as the log's Send to the
// developer. What it holds: when it began, app starts, connections (home
// network / SmartLink / address), minutes connected and in each slice mode,
// minutes of FT8 / FT4 decoding and RADE, QSOs logged per mode, the radio's
// model. Not the call, frequencies, the radio's serial or any address.

bool MobileEngine::usageOn() const
{
    return AppSettings::instance().value(kUsageOnKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setUsageOn(bool on)
{
    if (on == usageOn()) {
        return;
    }
    AppSettings::instance().setValue(kUsageOnKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    if (on && usageCounts().value(QStringLiteral("since")).toString().isEmpty()) {
        addUsage(QStringLiteral("since"), 0);
    }
    AppSettings::instance().save();
    if (on) {
        m_usageTimer.start();
    } else {
        m_usageTimer.stop();
    }
    qCInfo(lcMobile) << "usage summary:" << (on ? "on" : "off");
    emit usageChanged();
}

QVariantMap MobileEngine::usageCounts() const
{
    return QJsonDocument::fromJson(AppSettings::instance().value(kUsageKey).toString().toUtf8()).object().toVariantMap();
}

void MobileEngine::addUsage(const QString& key, int n)
{
    if (!usageOn()) {
        return;
    }
    QVariantMap c = usageCounts();
    if (c.value(QStringLiteral("since")).toString().isEmpty()) {
        c.insert(QStringLiteral("since"), QDate::currentDate().toString(Qt::ISODate));
    }
    if (key != QLatin1String("since")) {
        c.insert(key, c.value(key).toInt() + n);
    }
    AppSettings::instance().setValue(kUsageKey, QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(c)).toJson(QJsonDocument::Compact)));
}

void MobileEngine::noteUsageMinute()
{
    if (!usageOn() || !m_connected) {
        return;
    }
    addUsage(QStringLiteral("min"));
    addUsage(m_wanActive ? QStringLiteral("min.smartlink") : QStringLiteral("min.network"));
    if (m_slice && !m_slice->mode().isEmpty()) {
        addUsage(QStringLiteral("mode.") + m_slice->mode().toUpper());
    }
    if (digiRunning()) {
        addUsage(QStringLiteral("min.ftx"));
    }
    if (radeActive()) {
        addUsage(QStringLiteral("min.rade"));
    }
    AppSettings::instance().save();
    emit usageChanged();
}

QString MobileEngine::usageText() const
{
    const QVariantMap c = usageCounts();
    auto hm = [](int min) {
        return min >= 60 ? QStringLiteral("%1 h %2 min").arg(min / 60).arg(min % 60) : QStringLiteral("%1 min").arg(min);
    };
    QStringList lines;
    lines << QStringLiteral("OksaSDR usage summary since %1").arg(c.value(QStringLiteral("since")).toString().isEmpty()
                                                                     ? QStringLiteral("today")
                                                                     : c.value(QStringLiteral("since")).toString());
    lines << QStringLiteral("OksaSDR %1 (%2), %3, %4")
                 .arg(QGuiApplication::applicationVersion(), QStringLiteral(AETHER_MOBILE_BUILD_NUMBER), deviceModel(),
                      QSysInfo::prettyProductName());
    QStringList radios;
    QStringList modes;
    QStringList qsos;
    for (auto it = c.cbegin(); it != c.cend(); ++it) {
        if (it.key().startsWith(QLatin1String("radio."))) {
            radios << QStringLiteral("%1 (%2)").arg(it.key().mid(6)).arg(it.value().toInt());
        } else if (it.key().startsWith(QLatin1String("mode."))) {
            modes << QStringLiteral("%1 %2").arg(it.key().mid(5), hm(it.value().toInt()));
        } else if (it.key().startsWith(QLatin1String("qso."))) {
            qsos << QStringLiteral("%1 %2").arg(it.key().mid(4)).arg(it.value().toInt());
        }
    }
    if (!radios.isEmpty()) {
        lines << QStringLiteral("Radio: %1").arg(radios.join(QStringLiteral(", ")));
    }
    lines << QStringLiteral("App starts %1, connections %2 (home network %3, SmartLink %4)")
                 .arg(c.value(QStringLiteral("starts")).toInt())
                 .arg(c.value(QStringLiteral("connects")).toInt())
                 .arg(c.value(QStringLiteral("connects.network")).toInt())
                 .arg(c.value(QStringLiteral("connects.smartlink")).toInt());
    lines << QStringLiteral("Connected %1 (home network %2, SmartLink %3)")
                 .arg(hm(c.value(QStringLiteral("min")).toInt()), hm(c.value(QStringLiteral("min.network")).toInt()),
                      hm(c.value(QStringLiteral("min.smartlink")).toInt()));
    if (!modes.isEmpty()) {
        lines << QStringLiteral("Modes: %1").arg(modes.join(QStringLiteral(", ")));
    }
    lines << QStringLiteral("FT8 / FT4 decoding %1, RADE %2")
                 .arg(hm(c.value(QStringLiteral("min.ftx")).toInt()), hm(c.value(QStringLiteral("min.rade")).toInt()));
    lines << QStringLiteral("QSOs logged: %1").arg(qsos.isEmpty() ? QStringLiteral("none") : qsos.join(QStringLiteral(", ")));
    return lines.join(QLatin1Char('\n'));
}

bool MobileEngine::shareUsage()
{
    const QString subject = QStringLiteral("OksaSDR %1 (%2) usage summary")
                                .arg(QGuiApplication::applicationVersion(), QStringLiteral(AETHER_MOBILE_BUILD_NUMBER));
    const bool shown = shareText(subject, usageText() + QStringLiteral("\n"));
    qCInfo(lcMobile) << "usage summary: shared" << (shown ? "(share sheet)" : "(copied)");
    return shown;
}

int MobileEngine::sendUsage()
{
    const QString text = usageText();
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    for (const QString& old : QDir(dir).entryList({QStringLiteral("OksaSDR-usage-*.txt")}, QDir::Files)) {
        QFile::remove(QDir(dir).filePath(old));
    }
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-usage-%1.txt")
                                                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm"))));
    QFile out(path);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        out.write(text.toUtf8());
        out.close();
    }
    const QString subject = QStringLiteral("OksaSDR %1 (%2) usage summary")
                                .arg(QGuiApplication::applicationVersion(), QStringLiteral(AETHER_MOBILE_BUILD_NUMBER));
    qCInfo(lcMobile) << "usage summary: sent to the developer through the mail app";
    switch (AetherSDR::mobile::sendToDeveloper(QStringLiteral("oh6oksa@gmail.com"), subject, text + QStringLiteral("\n"), path)) {
    case DeveloperMail::Mail:
        return 1;
    case DeveloperMail::ShareSheet:
        return 2;
    case DeveloperMail::SavedFile:
        return 3;
    case DeveloperMail::NotShown:
        break;
    }
    QGuiApplication::clipboard()->setText(text);
    return 0;
}

void MobileEngine::clearUsage()
{
    AppSettings::instance().setValue(kUsageKey, QString());
    if (usageOn()) {
        addUsage(QStringLiteral("since"), 0);
    }
    AppSettings::instance().save();
    qCInfo(lcMobile) << "usage summary: cleared";
    emit usageChanged();
}

void MobileEngine::haptic(const QString& kind)
{
    // The app's own switch (View › Felt taps) over the system's setting.
    if (!hapticsOn()) {
        return;
    }
    mobile::haptic(kind == QLatin1String("press")     ? mobile::Haptic::Press
                   : kind == QLatin1String("release") ? mobile::Haptic::Release
                                                      : mobile::Haptic::Step);
}

void MobileEngine::readQsoLog()
{
    const QString path = m_qsoLog->path();
    QsoLog* log = m_qsoLog.get();
    QThread* reader = QThread::create([this, path, log] {
        QElapsedTimer timer;
        timer.start();
        QsoLog::Loaded loaded = QsoLog::read(path);
        const qint64 ms = timer.elapsed();
        QMetaObject::invokeMethod(this, [this, loaded = std::move(loaded), ms, log]() mutable {
            // A log replaced meanwhile (roadmap 244) takes no read of another.
            if (m_qsoLog.get() != log) {
                return;
            }
            m_qsoLog->adopt(std::move(loaded));
            qCInfo(lcMobile) << "QSO log:" << m_qsoLog->count() << "contacts in" << m_qsoLog->path() << "read in"
                             << ms << "ms";
            m_wkDirty = true;
            emit qsoLogChanged();
        }, Qt::QueuedConnection);
    });
    connect(reader, &QThread::finished, reader, &QObject::deleteLater);
    reader->start();
}

QString MobileEngine::logsDir() const
{
    return QDir(QFileInfo(m_qsoLog->path()).absolutePath()).filePath(QStringLiteral("Logs"));
}

QString MobileEngine::qsoLogName() const
{
    return AppSettings::instance().value(QStringLiteral("MobileLogName")).toString();
}

// The logs filed away: each file's contacts (for worked before) and a row
// for the list, read in a worker (an old log can hold tens of thousands).
void MobileEngine::readPastLogs()
{
    const QString dir = logsDir();
    const int generation = ++m_pastGeneration;
    m_logReads.insert(QStringLiteral("past"));
    QThread* reader = QThread::create([this, dir, generation] {
        QList<QsoEntry> entries;
        QVariantList rows;
        const QFileInfoList files = QDir(dir).entryInfoList({QStringLiteral("*.adi")}, QDir::Files, QDir::Time);
        for (const QFileInfo& f : files) {
            const QsoLog::Loaded loaded = QsoLog::read(f.absoluteFilePath());
            rows.append(QVariantMap{{QStringLiteral("name"), f.completeBaseName()},
                                    {QStringLiteral("file"), f.absoluteFilePath()},
                                    {QStringLiteral("count"), int(loaded.entries.size())},
                                    {QStringLiteral("modified"), f.lastModified().toString(QStringLiteral("yyyy-MM-dd"))}});
            entries.append(loaded.entries);
        }
        QMetaObject::invokeMethod(this, [this, entries = std::move(entries), rows = std::move(rows), generation]() mutable {
            if (generation != m_pastGeneration) {
                return;
            }
            m_pastKnown = std::move(entries);
            m_pastLogs = std::move(rows);
            if (!m_pastLogs.isEmpty()) {
                qCInfo(lcMobile) << "QSO logs filed away:" << m_pastLogs.size() << "with" << m_pastKnown.size() << "contacts";
            }
            m_wkDirty = true;
            logReadDone(QStringLiteral("past"));
            emit qsoLogFilesChanged();
            emit qsoLogChanged();
        }, Qt::QueuedConnection);
    });
    connect(reader, &QThread::finished, reader, &QObject::deleteLater);
    reader->start();
}

QString MobileEngine::newLogName() const
{
    // The own park and the day (the user's pick for 244), the day alone
    // without a park.
    const QString day = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    const QString park = myRef().trimmed().toUpper();
    return park.isEmpty() ? day : park + QLatin1Char(' ') + day;
}

// A file name of the log's name: no path or reserved characters, and not
// one already filed ("K-4521 2026-11-29 (2).adi").
QString MobileEngine::archivePathFor(const QString& name) const
{
    QString base = name.trimmed();
    static const QRegularExpression bad(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    base.replace(bad, QStringLiteral("-"));
    while (base.startsWith(QLatin1Char('.'))) {
        base.remove(0, 1);
    }
    if (base.isEmpty()) {
        base = tr("Log until %1").arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    }
    base = base.left(80);
    const QDir dir(logsDir());
    QString path = dir.filePath(base + QStringLiteral(".adi"));
    for (int n = 2; QFile::exists(path) && n < 1000; ++n) {
        path = dir.filePath(QStringLiteral("%1 (%2).adi").arg(base).arg(n));
    }
    return path;
}

// Not while the log is read at the start, an import or an edit writes it.
bool MobileEngine::qsoLogSwitchable()
{
    if (!m_qsoLog->isLoaded() || m_importing || m_qsoChanges > 0) {
        setLastError(tr("The log is busy (being read or written); try again in a moment."));
        return false;
    }
    return true;
}

bool MobileEngine::startNewLog(const QString& name, const QUrl& importFrom)
{
    if (!qsoLogSwitchable()) {
        return false;
    }
    const QString newName = name.trimmed().isEmpty() ? newLogName() : name.trimmed();
    const QString path = m_qsoLog->path();
    const QString mirror = m_qsoLog->mirrorPath();
    const qsizetype count = m_qsoLog->count();
    // The log in use filed away under its own name (or "Log until <day>"),
    // an empty one simply renamed (its file stays as it is).
    const QString archive = count > 0 ? archivePathFor(qsoLogName()) : QString();
    const QList<QsoEntry> filed = m_qsoLog->entries();
    if (count > 0) {
        if (!QsoLog::startFile(path, mirror, archive)) {
            qCWarning(lcMobile) << "new log: the log file could not be moved to" << archive;
            setLastError(tr("A new log could not be started: the log file could not be moved."));
            return false;
        }
        m_qsoLog = std::make_shared<QsoLog>(path, true);
        m_qsoLog->setMirrorPath(mirror);
    }
    AppSettings::instance().setValue(QStringLiteral("MobileLogName"), newName);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "new log:" << newName << "- the log in use"
                               << (count > 0 ? QStringLiteral("(%1 contacts) filed as %2").arg(count).arg(QFileInfo(archive).fileName())
                                             : QStringLiteral("was empty"));
    if (count > 0) {
        m_pastKnown.append(filed);
        m_pastLogs.prepend(QVariantMap{{QStringLiteral("name"), QFileInfo(archive).completeBaseName()},
                                       {QStringLiteral("file"), archive},
                                       {QStringLiteral("count"), int(count)},
                                       {QStringLiteral("modified"), QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))}});
        ++m_pastGeneration;  // a list read under way is older than this
        if (m_logReads.contains(QStringLiteral("past"))) {
            readPastLogs();  // and its other logs are still to come: read anew
        }
        emit qsoLogFilesChanged();
    }
    m_wkDirty = true;
    emit qsoLogChanged();
    // A shared ADIF file chosen for the new log: its QSOs are the log's.
    if (importFrom.isValid() && !importFrom.isEmpty()) {
        importAdif(importFrom);
    }
    return true;
}

// Roadmap 422 (Eddie K3CU, mails 2026-12-14/15: he shares the log into his
// main logger and then empties it, "clear the log directly from within the
// app", as SmartSDR for iOS): every contact of the log in use deleted at
// once, the shared ADIF file following as it does for one deletion. A log
// with a contact is never removed without a copy (QsoLog::startFile), so the
// emptied one stays out of sight in logs/.deleted, the last one only, not
// listed under Setup › Logging.
bool MobileEngine::deleteAllQsos()
{
    if (!qsoLogSwitchable()) {
        return false;
    }
    const qsizetype count = m_qsoLog->count();
    if (count == 0) {
        return true;
    }
    const QString path = m_qsoLog->path();
    const QString mirror = m_qsoLog->mirrorPath();
    const QString trash = QDir(logsDir()).filePath(QStringLiteral(".deleted"));
    QDir(trash).removeRecursively();
    QDir().mkpath(trash);
    const QString archive = QDir(trash).filePath(QStringLiteral("deleted log.adi"));
    if (!QsoLog::startFile(path, mirror, archive)) {
        qCWarning(lcMobile) << "delete all: the log file could not be moved to" << archive;
        setLastError(tr("The log could not be emptied: its file could not be moved."));
        return false;
    }
    m_qsoLog = std::make_shared<QsoLog>(path, true);
    m_qsoLog->setMirrorPath(mirror);
    qCInfo(lcMobile).noquote() << QStringLiteral("log: all %1 contacts deleted (the last copy kept in logs/.deleted%2)")
                                      .arg(count)
                                      .arg(mirror.isEmpty() ? QString() : QStringLiteral(", the shared ADIF file emptied too"));
    m_wkDirty = true;
    emit qsoLogChanged();
    return true;
}

bool MobileEngine::openLogFile(const QString& file)
{
    const QFileInfo chosen(file);
    if (!chosen.exists() || QDir(chosen.absolutePath()).canonicalPath() != QDir(logsDir()).canonicalPath()) {
        setLastError(tr("That log is no longer there."));
        readPastLogs();
        return false;
    }
    if (!qsoLogSwitchable()) {
        return false;
    }
    const QString path = m_qsoLog->path();
    const QString mirror = m_qsoLog->mirrorPath();
    const qsizetype count = m_qsoLog->count();
    // The chosen log moved out first, so the name of the one in use can be
    // filed under a name the chosen one had.
    const QString held = QDir(QFileInfo(path).absolutePath()).filePath(QStringLiteral(".opening.adi"));
    QFile::remove(held);
    if (!QFile::rename(chosen.absoluteFilePath(), held)) {
        setLastError(tr("That log could not be opened."));
        return false;
    }
    const QString archive = count > 0 ? archivePathFor(qsoLogName()) : QString();
    if (!QsoLog::startFile(path, mirror, archive, held)) {
        QFile::rename(held, chosen.absoluteFilePath());
        qCWarning(lcMobile) << "open log: the log file could not be swapped for" << chosen.fileName();
        setLastError(tr("That log could not be opened."));
        return false;
    }
    m_qsoLog = std::make_shared<QsoLog>(path, false);
    m_qsoLog->setMirrorPath(mirror);
    readQsoLog();
    AppSettings::instance().setValue(QStringLiteral("MobileLogName"), chosen.completeBaseName());
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "open log:" << chosen.completeBaseName() << "- the log in use"
                               << (count > 0 ? QStringLiteral("(%1 contacts) filed as %2").arg(count).arg(QFileInfo(archive).fileName())
                                             : QStringLiteral("was empty"));
    readPastLogs();
    m_wkDirty = true;
    emit qsoLogChanged();
    return true;
}

// A file out of the app: the share sheet, or on a computer a copy in Downloads
// and a notice of where it is (roadmap 552). save: a Mac opens its save panel
// instead of the share sheet (roadmap 512).
bool MobileEngine::shareOut(const QString& subject, const QString& path, const QString& mimeType, bool save)
{
    const bool shown = save ? saveFile(subject, path, mimeType) : shareFile(subject, path, mimeType);
    const QString note = savedCopyNote();
    if (!note.isEmpty()) {
        setLastError(note);
    }
    return shown;
}

bool MobileEngine::shareLogFile(const QString& file)
{
    const QFileInfo f(file);
    if (!f.exists() || QDir(f.absolutePath()).canonicalPath() != QDir(logsDir()).canonicalPath()) {
        setLastError(tr("That log is no longer there."));
        readPastLogs();
        return false;
    }
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(f.fileName());
    QFile::remove(path);
    if (!QFile::copy(f.absoluteFilePath(), path)) {
        setLastError(tr("The log could not be prepared for sharing."));
        return false;
    }
    qCInfo(lcMobile).noquote() << "share filed log:" << f.completeBaseName();
    return shareOut(tr("OksaSDR log %1 (ADIF)").arg(f.completeBaseName()), path, QStringLiteral("text/plain"));
}

bool MobileEngine::shareQsoLog()
{
    if (m_qsoLog->count() == 0 || !QFile::exists(m_qsoLog->path())) {
        setLastError(tr("No contacts in the log yet."));
        return false;
    }
    // A dated copy in the app's files folder (Android shares only from there).
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-log-%1.adi")
                                                .arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmm"))));
    QFile::remove(path);
    if (!QFile::copy(m_qsoLog->path(), path)) {
        setLastError(tr("The log could not be prepared for sharing."));
        return false;
    }
    qCInfo(lcMobile) << "share QSO log:" << m_qsoLog->count() << "contacts";
    return shareOut(tr("OksaSDR log (ADIF)"), path, QStringLiteral("text/plain"));
}

QVariantMap MobileEngine::qsoDefaults() const
{
    double mhz = m_slice ? m_slice->frequency() : 0.0;
    QString mode = m_slice ? m_slice->mode() : QString();
    // RTTY received in DIGL / DIGU is an RTTY QSO on its mark, as the radio's
    // RTTY mode logs it (not DATA on the carrier, 2 kHz away).
    if (const QString via = rttyVia(); via == QLatin1String("DIGL") || via == QLatin1String("DIGU")) {
        mhz = rttyMarkMhz();
        mode = QStringLiteral("RTTY");
    }
    // PSK31 / PSK63 on the signal's own frequency (the carrier, as fldigi
    // logs it), ADIF PSK with the submode.
    if (pskActive()) {
        const QVariantMap k = psk();
        mhz = k.value(QStringLiteral("carrierMhz")).toDouble();
        mode = k.value(QStringLiteral("mode")).toString();
    }
    // An FT8 / FT4 QSO under way with the call in the Log tab: its mode and
    // the reports exchanged so far, not DIGU and 599.
    QString rstSent;
    QString rstRcvd;
    const bool viaData = mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL");
    if (!m_digiDx.isEmpty() && m_digiDx.compare(m_workedCall, Qt::CaseInsensitive) == 0) {
        mode = digiProtocol();
        rstSent = m_digiRptSent;
        rstRcvd = m_digiRptRcvd;
    } else if (viaData && digiJustLogged(m_workedCall, QsoLog::bandOf(mhz))) {
        // That QSO is over and logged, and its call still in the Log tab
        // (roadmap 542, Dean Landis II N7VBN: logged again from there it went
        // to QRZ.com as DATA): still its mode and its reports.
        mode = m_digiLastLoggedMode;
        rstSent = m_digiLastLoggedSent;
        rstRcvd = m_digiLastLoggedRcvd;
    } else if (viaData && m_slice && radeActive() && m_slice->sliceId() == m_radeSliceId) {
        mode = QStringLiteral("FREEDV");
    } else if (viaData && digiRunning()) {
        // The mode the app itself works on the slice, not the radio's.
        mode = digiProtocol();
    } else if (js8Active()) {
        mode = QStringLiteral("JS8");
    } else if (viaData && sstvActive()) {
        mode = QStringLiteral("SSTV");
    }
    const QString group = QsoLog::modeGroup(QsoLog::adifMode(mode).first);
    const bool inDb = mode == QLatin1String("FT8") || mode == QLatin1String("FT4") || mode == QLatin1String("JS8");
    return {{QStringLiteral("freq"), mhz}, {QStringLiteral("band"), QsoLog::bandOf(mhz)},
            {QStringLiteral("rstSent"), rstSent}, {QStringLiteral("rstRcvd"), rstRcvd},
            // No report until the slice's mode is known (59 voice, 599 CW and data).
            {QStringLiteral("mode"), mode},
            // FT8, FT4 and JS8 reports are in dB: none until one is known.
            {QStringLiteral("rst"), mode.isEmpty() || inDb ? QString() : group == QLatin1String("PHONE") ? QStringLiteral("59") : QStringLiteral("599")},
            {QStringLiteral("power"), loggedTxPowerW()},
            {QStringLiteral("utc"), QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"))},
            {QStringLiteral("myCall"), m_session.radioModel().callsign()}, {QStringLiteral("myGrid"), myGrid()}};
}

// An FT8 / FT4 QSO with the call the app logged by itself on the band, within
// the time a repeat of it is no new QSO.
bool MobileEngine::digiJustLogged(const QString& call, const QString& band) const
{
    return !m_digiLastLoggedCall.isEmpty() && call.trimmed().compare(m_digiLastLoggedCall, Qt::CaseInsensitive) == 0
        && band.compare(m_digiLastLoggedBand, Qt::CaseInsensitive) == 0
        && QDateTime::currentMSecsSinceEpoch() - m_digiLastLoggedMs < kDigiRepeatWindowMs;
}

QVariantMap MobileEngine::workedInfo(const QString& call) const
{
    const QVariantMap d = qsoDefaults();
    const QString band = d.value(QStringLiteral("band")).toString();
    const QString mode = QsoLog::adifMode(d.value(QStringLiteral("mode")).toString()).first;
    int worked = m_qsoLog->workedCount(call);
    bool dupe = m_qsoLog->isDupe(call, band, mode);
    // Roadmap 334 A: in contest mode a dupe is a contact in this log (the
    // contest's own) on the band, and the mode group when the rule says so;
    // the logbooks read back never make one (they made false dupes).
    const bool contest = contestOn();
    if (contest) {
        const QString cc = call.trimmed().toUpper();
        const QString grp = QsoLog::modeGroup(mode);
        const bool perMode = contestDupePerMode();
        dupe = false;
        for (const QsoEntry& e : m_qsoLog->entries()) {
            if (e.call == cc && e.band == band.toLower() && (!perMode || QsoLog::modeGroup(e.mode) == grp)) {
                dupe = true;
                break;
            }
        }
    }
    // The logbooks' QSOs read back (Wavelog, QRZ.com, the shared file),
    // each contact once: one this app sent there, or two of them hold, is
    // the same call, band and mode within 15 minutes.
    const QString c = call.trimmed().toUpper();
    if ((!m_knownQsos.isEmpty() || !m_qrzKnown.isEmpty() || !m_fileKnown.isEmpty() || !m_pastKnown.isEmpty()) && !c.isEmpty()) {
        QList<QsoEntry> counted;
        for (const QsoEntry& e : m_qsoLog->entries()) {
            if (e.call == c) {
                counted.append(e);
            }
        }
        const QString group = QsoLog::modeGroup(mode);
        // The logs filed away by New log (roadmap 244) count as worked
        // before, but not as dupes: a new log is a new activation.
        for (const QList<QsoEntry>* list : {&m_pastKnown, &m_knownQsos, &m_qrzKnown, &m_fileKnown}) {
            const bool past = list == &m_pastKnown;
            for (const QsoEntry& k : *list) {
                if (k.call != c
                    || std::any_of(counted.cbegin(), counted.cend(), [&k](const QsoEntry& e) { return KnownLog::sameContact(e, k); })) {
                    continue;
                }
                counted.append(k);
                ++worked;
                if (!past && !contest && k.band == band.toLower() && QsoLog::modeGroup(k.mode) == group) {
                    dupe = true;
                }
            }
        }
    }
    // This very contact, logged a moment ago (by FT8 / FT4 itself, or by a
    // press before): the Log tab says so with its mode and time (roadmap
    // 542). A contest's log keeps its own words.
    QString nowMode;
    QString nowTime;
    if (!contest && !c.isEmpty()) {
        const QDateTime utc = QDateTime::currentDateTimeUtc();
        const QString group = QsoLog::modeGroup(mode);
        const QList<QsoEntry>& entries = m_qsoLog->entries();
        for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
            if (it->call != c || it->band != band.toLower() || QsoLog::modeGroup(it->mode) != group) {
                continue;
            }
            const QDateTime on(QDate(int(it->date / 10000), int(it->date / 100 % 100), int(it->date % 100)),
                               QTime(it->time / 100, it->time % 100), QTimeZone::UTC);
            const qint64 ago = on.isValid() ? on.secsTo(utc) : -1;
            if (ago >= -60 && ago < kLoggedNowSecs) {
                nowMode = it->submode.isEmpty() || it->mode == QLatin1String("SSB") ? it->mode : it->submode;
                nowTime = on.toString(QStringLiteral("HH:mm"));
            }
            break;
        }
    }
    return {{QStringLiteral("worked"), worked}, {QStringLiteral("dupe"), dupe},
            {QStringLiteral("nowMode"), nowMode}, {QStringLiteral("nowTime"), nowTime}};
}

bool MobileEngine::logQso(const QVariantMap& fields)
{
    const QString call = fields.value(QStringLiteral("call")).toString().trimmed().toUpper();
    if (call.size() < 3) {
        return false;
    }
    QVariantMap d = qsoDefaults();
    if (m_first) {
        // One log: the first radio's engine writes it and sends it on, with
        // this radio's frequency, mode and power.
        QVariantMap mine = fields;
        mine.insert(QStringLiteral("radioDefaults"), d);
        return m_first->logQso(mine);
    }
    if (const QVariantMap other = fields.value(QStringLiteral("radioDefaults")).toMap(); !other.isEmpty()) {
        d = other;
    }
    // FT8 / FT4 log the frequency of the slice they ran on.
    if (fields.value(QStringLiteral("freqMhz")).toDouble() > 0.0) {
        const double mhz = fields.value(QStringLiteral("freqMhz")).toDouble();
        d.insert(QStringLiteral("freq"), mhz);
        d.insert(QStringLiteral("band"), QsoLog::bandOf(mhz));
    }
    // FT8 / FT4's time: the device clock, corrected by a time server when
    // FT8 / FT4 have run (Ft8Engine::nowMs).
    const QDateTime now = QDateTime::fromMSecsSinceEpoch(Ft8Engine::nowMs()).toUTC();
    QString timeOn = fields.value(QStringLiteral("timeOn")).toString().remove(QLatin1Char(':'));
    if (timeOn.size() != 4) {
        timeOn = now.toString(QStringLiteral("HHmm"));
    }
    auto mode = QsoLog::adifMode(d.value(QStringLiteral("mode")).toString());
    // FT8 / FT4 from the Digi tab name their ADIF mode themselves.
    if (fields.contains(QStringLiteral("adifMode"))) {
        mode = {fields.value(QStringLiteral("adifMode")).toString(), fields.value(QStringLiteral("adifSubmode")).toString()};
    }
    QVariantMap r{{QStringLiteral("CALL"), call},
                  {QStringLiteral("QSO_DATE"), now.toString(QStringLiteral("yyyyMMdd"))},
                  {QStringLiteral("TIME_ON"), timeOn},
                  {QStringLiteral("TIME_OFF"), now.toString(QStringLiteral("HHmm"))},
                  {QStringLiteral("FREQ"), QString::number(d.value(QStringLiteral("freq")).toDouble(), 'f', 6)},
                  {QStringLiteral("BAND"), d.value(QStringLiteral("band"))},
                  {QStringLiteral("MODE"), mode.first},
                  {QStringLiteral("SUBMODE"), mode.second},
                  {QStringLiteral("RST_SENT"), fields.value(QStringLiteral("rstSent"))},
                  {QStringLiteral("RST_RCVD"), fields.value(QStringLiteral("rstRcvd"))},
                  {QStringLiteral("TX_PWR"), d.value(QStringLiteral("power")).toInt() > 0 ? d.value(QStringLiteral("power")).toString() : QString()},
                  {QStringLiteral("COMMENT"), fields.value(QStringLiteral("comment"))},
                  {QStringLiteral("SIG"), fields.value(QStringLiteral("sig"))},
                  {QStringLiteral("SIG_INFO"), fields.value(QStringLiteral("sigInfo")).toString().toUpper()},
                  {QStringLiteral("MY_SIG"), fields.value(QStringLiteral("mySig"))},
                  {QStringLiteral("MY_SIG_INFO"), fields.value(QStringLiteral("mySigInfo")).toString().toUpper()},
                  {QStringLiteral("STATION_CALLSIGN"), d.value(QStringLiteral("myCall"))},
                  {QStringLiteral("MY_GRIDSQUARE"), d.value(QStringLiteral("myGrid"))}};
    // Roadmap 334 A: in contest mode every mode logs the contest and the
    // exchanges (ADIF CONTEST_ID, STX / STX_STRING, SRX / SRX_STRING; N1MM+
    // takes the strings over UDP); {NR} counts up with each logged QSO. A
    // contest without a report (CWT, Field Day) logs none.
    if (contestOn()) {
        QString sent = fields.value(QStringLiteral("exchSent")).toString().simplified().toUpper();
        if (sent.isEmpty()) {
            sent = contestExchangeText();
        }
        const QString rcvd = fields.value(QStringLiteral("exchRcvd")).toString().simplified().toUpper();
        r.insert(QStringLiteral("CONTEST_ID"), contestName());
        r.insert(QStringLiteral("STX_STRING"), sent);
        r.insert(QStringLiteral("SRX_STRING"), rcvd);
        bool ok = false;
        if (const int n = sent.toInt(&ok); ok) {
            r.insert(QStringLiteral("STX"), n);
        }
        if (const int n = rcvd.toInt(&ok); ok) {
            r.insert(QStringLiteral("SRX"), n);
        }
        if (!contestReport()) {
            r.remove(QStringLiteral("RST_SENT"));
            r.remove(QStringLiteral("RST_RCVD"));
        }
        qCInfo(lcMobile).noquote() << "contest QSO" << call << "sent" << sent << "rcvd" << rcvd;
        if (contestExchange().contains(QLatin1String("{NR}"))) {
            setCwSerialNext(cwSerialNext() + 1);
        }
    } else if (cwSerialOn() && (mode.first == QLatin1String("CW") || mode.first == QLatin1String("RTTY")
                         || mode.first == QLatin1String("PSK"))) {
    // Roadmap 8: a CW, RTTY or PSK QSO with serial numbers on keeps the
    // number sent, and {NR} goes on to the next one.
        r.insert(QStringLiteral("STX"), cwSerialNext());
        r.insert(QStringLiteral("STX_STRING"), cwSerialText());
        qCInfo(lcMobile) << "CW serial number" << cwSerialText() << "logged with" << call;
        setCwSerialNext(cwSerialNext() + 1);
    }
    if (fields.contains(QStringLiteral("grid"))) {
        r.insert(QStringLiteral("GRIDSQUARE"), fields.value(QStringLiteral("grid")));
    }
    // The Log tab's Name (roadmap 77): what the operator has there wins over
    // the lookup's display name.
    if (const QString name = fields.value(QStringLiteral("name")).toString().simplified(); !name.isEmpty()) {
        r.insert(QStringLiteral("NAME"), name);
    }
    // Name, QTH and the rest from the lookup, however the call got in (typed,
    // a heard CW call, a spot, FT8 / FT4 by itself): the Log tab's card when
    // it is for this call, the lookup cache, or a QRZ.com lookup the QSO
    // waits for (at most 8 s); without an account, cty.dat's country.
    if (m_callLookup.value(QStringLiteral("call")).toString().compare(call, Qt::CaseInsensitive) == 0
        && !m_callLookup.contains(QStringLiteral("error"))) {
        addLookupFields(r, m_callLookup);
        return writeQso(r);
    }
    CallsignLookupService& lookup = CallsignLookupService::instance();
    const CallsignInfo cached = lookup.cachedEntry(call);
    if (cached.isValid() && !cached.prefixOnly) {
        addLookupFields(r, callInfoMap(cached));
        return writeQso(r);
    }
    if (QrzLookupSettings::username().isEmpty()) {
        addLookupFields(r, ctyFields(call));
        return writeQso(r);
    }
    m_pendingQsos.insert(call, r);
    qCInfo(lcMobile) << "QSO with" << call << "waits for its lookup";
    lookup.lookup(call);
    QTimer::singleShot(8000, this, [this, call] { completePendingQso(call, {}); });
    return true;
}

QVariantMap MobileEngine::ctyFields(const QString& call) const
{
    QVariantMap m;
    if (const DxccEntity* e = m_cty->entityForCallsign(call)) {
        m.insert(QStringLiteral("country"), e->name);
        m.insert(QStringLiteral("continent"), e->continent);
        m.insert(QStringLiteral("cqZone"), e->cqZone);
    }
    return m;
}

// The lookup's fields into an ADIF record; an empty one leaves what the
// record has (an FT8 grid stays when QRZ.com has none).
void MobileEngine::addLookupFields(QVariantMap& r, const QVariantMap& info) const
{
    const auto put = [&r, &info](const char* adif, const char* key) {
        const QString v = info.value(QLatin1String(key)).toString();
        if (!v.isEmpty()) {
            r.insert(QLatin1String(adif), v);
        }
    };
    // A name the operator gave stays (roadmap 77).
    if (r.value(QStringLiteral("NAME")).toString().isEmpty()) {
        put("NAME", "name");
    }
    put("QTH", "qth");
    put("GRIDSQUARE", "grid");
    put("COUNTRY", "country");
    put("CONT", "continent");
    const int cqz = info.value(QStringLiteral("cqZone")).toInt();
    if (cqz > 0) {
        r.insert(QStringLiteral("CQZ"), cqz);
    }
}

// A QSO that waited for its lookup: written with what came (or cty.dat's
// country when the lookup failed or took too long).
void MobileEngine::completePendingQso(const QString& call, const QVariantMap& info)
{
    const QString key = call.trimmed().toUpper();
    if (!m_pendingQsos.contains(key)) {
        return;
    }
    QVariantMap r = m_pendingQsos.take(key);
    const bool found = !info.isEmpty() && !info.value(QStringLiteral("prefixOnly")).toBool();
    addLookupFields(r, found ? info : ctyFields(key));
    qCInfo(lcMobile) << "QSO with" << key << (found ? "completed from its lookup" : "written without a lookup");
    writeQso(r);
}

bool MobileEngine::writeQso(const QVariantMap& r)
{
    if (m_qsoLogDryRun) {  // a test: the record in the log, not in the logbook
        qCInfo(lcMobile).noquote() << "logged (dry run):" << QsoLog::adifRecord(r);
        return true;
    }
    if (!m_qsoLog->append(r)) {
        setLastError(tr("The QSO could not be written to the log file."));
        return false;
    }
    addUsage(QStringLiteral("qso.") + r.value(QStringLiteral("MODE")).toString().toUpper());  // roadmap 368
    qCInfo(lcMobile).noquote() << QStringLiteral("logged %1 %2 %3 %4 %5")
                                      .arg(r.value(QStringLiteral("CALL")).toString(), r.value(QStringLiteral("BAND")).toString(),
                                           r.value(QStringLiteral("MODE")).toString(), r.value(QStringLiteral("TIME_ON")).toString(),
                                           r.value(QStringLiteral("NAME")).toString().isEmpty() ? QStringLiteral("(no name)")
                                                                                                : QStringLiteral("with name and QTH"));
    onlineLogQueue(QsoLog::adifRecord(r));
    qrzLogQueue(QsoLog::adifRecord(r));
    sharedAdifQueue(QsoLog::adifRecord(r));
    logger32Queue(QsoLog::adifRecord(r));
    loggerUdpSend(r);
    emit qsoLogChanged();
    return true;
}

// A contact already logged, edited from the Log tab's list (roadmap 78,
// Christoph Steinert DM5HF): the app's own log only. changes uses the
// dialog's keys; a new call drops the old call's looked-up fields and takes
// cty.dat's country.
bool MobileEngine::editQso(const QVariantMap& original, const QVariantMap& changes)
{
    QVariantMap r = original;
    const QString call = changes.value(QStringLiteral("call")).toString().trimmed().toUpper();
    static const QRegularExpression callRe(QStringLiteral("^[A-Z0-9]+(/[A-Z0-9]+)*$"));
    if (call.size() < 3 || !callRe.match(call).hasMatch()) {
        setLastError(tr("Not saved: the callsign is not one."));
        return false;
    }
    const QString date = changes.value(QStringLiteral("date")).toString().remove(QLatin1Char('-')).trimmed();
    const QString time = changes.value(QStringLiteral("time")).toString().remove(QLatin1Char(':')).trimmed();
    if (!QDate::fromString(date, QStringLiteral("yyyyMMdd")).isValid() || !QTime::fromString(time, QStringLiteral("HHmm")).isValid()) {
        setLastError(tr("Not saved: the date is YYYY-MM-DD and the time HH:MM (UTC)."));
        return false;
    }
    const double mhz = changes.value(QStringLiteral("freq")).toString().toDouble();
    if (mhz <= 0.0) {
        setLastError(tr("Not saved: the frequency is in MHz."));
        return false;
    }
    if (call.compare(r.value(QStringLiteral("CALL")).toString(), Qt::CaseInsensitive) != 0) {
        for (const char* k : {"NAME", "QTH", "GRIDSQUARE", "COUNTRY", "CONT", "CQZ", "ITUZ", "DXCC", "STATE", "CNTY", "LAT", "LON"}) {
            r.remove(QLatin1String(k));
        }
        addLookupFields(r, ctyFields(call));
    }
    r.insert(QStringLiteral("CALL"), call);
    r.insert(QStringLiteral("QSO_DATE"), date);
    r.insert(QStringLiteral("TIME_ON"), time);
    if (std::abs(mhz - r.value(QStringLiteral("FREQ")).toDouble()) >= 0.0000005) {
        r.insert(QStringLiteral("FREQ"), QString::number(mhz, 'f', 6));
        r.insert(QStringLiteral("BAND"), QsoLog::bandOf(mhz));
    }
    const QString mode = changes.value(QStringLiteral("mode")).toString().trimmed().toUpper();
    if (!mode.isEmpty() && mode != r.value(QStringLiteral("MODE")).toString().toUpper()
        && mode != r.value(QStringLiteral("SUBMODE")).toString().toUpper()) {
        const auto adif = QsoLog::adifMode(mode);
        r.insert(QStringLiteral("MODE"), adif.first);
        if (adif.second.isEmpty()) {
            r.remove(QStringLiteral("SUBMODE"));
        } else {
            r.insert(QStringLiteral("SUBMODE"), adif.second);
        }
    }
    const auto text = [&r, &changes](const char* adif, const char* key, bool upper) {
        QString v = changes.value(QLatin1String(key)).toString().simplified();
        if (upper) {
            v = v.toUpper();
        }
        if (v.isEmpty()) {
            r.remove(QLatin1String(adif));
        } else {
            r.insert(QLatin1String(adif), v);
        }
    };
    text("RST_SENT", "rstSent", false);
    text("RST_RCVD", "rstRcvd", false);
    text("NAME", "name", false);
    text("COMMENT", "comment", false);
    text("SIG_INFO", "sigInfo", true);
    text("MY_SIG_INFO", "mySigInfo", true);
    // A park without its programme: WWFF's references read XXFF-NNNN, POTA's
    // XX-NNNN.
    for (const auto& [sig, info] : {std::pair{"SIG", "SIG_INFO"}, std::pair{"MY_SIG", "MY_SIG_INFO"}}) {
        const QString ref = r.value(QLatin1String(info)).toString();
        if (ref.isEmpty()) {
            r.remove(QLatin1String(sig));
        } else if (r.value(QLatin1String(sig)).toString().isEmpty()) {
            r.insert(QLatin1String(sig), ref.contains(QStringLiteral("FF-")) ? QStringLiteral("WWFF") : QStringLiteral("POTA"));
        }
    }
    if (m_qsoLogDryRun) {
        qCInfo(lcMobile).noquote() << "edited (dry run):" << QsoLog::adifRecord(r);
        return true;
    }
    changeQsoLog(original, r);
    return true;
}

bool MobileEngine::deleteQso(const QVariantMap& original)
{
    if (m_qsoLogDryRun) {
        qCInfo(lcMobile).noquote() << "deleted (dry run):" << QsoLog::adifRecord(original);
        return true;
    }
    changeQsoLog(original, {});
    return true;
}

// A contact's edit or deletion written on a worker (roadmap 130): the whole
// log is read and written again, and on the GUI thread that, with the read
// back after it, held the screen for 3.5 s in the user's 17937-contact log.
// The dialog closes at once; the log in memory, the list and the shared
// ADIF file follow when the file is written, and the Log tab opens no
// contact meanwhile (qsoLogBusy). A failure is said as before.
void MobileEngine::changeQsoLog(const QVariantMap& original, const QVariantMap& replacement)
{
    const QString path = m_qsoLog->path();
    const QString mirror = m_qsoLog->mirrorPath();
    ++m_qsoChanges;
    emit qsoLogBusyChanged();
    QThread* worker = QThread::create([this, path, mirror, original, replacement] {
        QElapsedTimer timer;
        timer.start();
        bool mirrorOk = false;
        const bool ok = QsoLog::replaceInFile(path, mirror, original, replacement, &mirrorOk);
        const qint64 ms = timer.elapsed();
        QMetaObject::invokeMethod(this, [this, ok, mirrorOk, original, replacement, ms] {
            --m_qsoChanges;
            const bool del = replacement.isEmpty();
            if (!ok) {
                setLastError(del ? tr("Not deleted: the contact was not found in the log file, or the file could not be written.")
                                 : tr("Not saved: the contact was not found in the log file, or the file could not be written."));
                qCWarning(lcMobile).noquote() << (del ? "QSO not deleted:" : "QSO not edited:")
                                              << original.value(QStringLiteral("CALL")).toString() << "(not found or not written)";
                emit qsoLogBusyChanged();
                return;
            }
            m_qsoLog->applyReplace(original, replacement, mirrorOk);
            const QString was = QStringLiteral("%1 %2 %3").arg(original.value(QStringLiteral("CALL")).toString(),
                                                               original.value(QStringLiteral("QSO_DATE")).toString(),
                                                               original.value(QStringLiteral("TIME_ON")).toString());
            if (del) {
                qCInfo(lcMobile).noquote() << QStringLiteral("QSO deleted: %1 (written in %2 ms)").arg(was).arg(ms);
            } else {
                qCInfo(lcMobile).noquote() << QStringLiteral("QSO edited: %1 %2 %3 (was %4; written in %5 ms)")
                                                  .arg(replacement.value(QStringLiteral("CALL")).toString(),
                                                       replacement.value(QStringLiteral("QSO_DATE")).toString(),
                                                       replacement.value(QStringLiteral("TIME_ON")).toString(), was)
                                                  .arg(ms);
            }
            // The shared ADIF file follows (roadmap 123).
            sharedAdifChange(original, replacement);
            emit qsoLogChanged();
            emit qsoLogBusyChanged();
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

bool MobileEngine::qsoLogBusy() const
{
    if (m_first) {   // one for both radios (413 a)
        return m_first->qsoLogBusy();
    }
    return m_qsoChanges > 0;
}

// Where a logged contact may also have gone: the logbooks set up here,
// which an edit in the app does not change.
QStringList MobileEngine::qsoLogbooks() const
{
    QStringList out;
    if (!m_onlineLogKey.isEmpty()) {
        out << tr("Wavelog / Cloudlog");
    }
    if (!m_qrzLogKey.isEmpty()) {
        out << tr("the QRZ.com logbook");
    }
    if (!logger32Host().isEmpty()) {
        out << tr("Logger32");
    }
    return out;
}

QVariantList MobileEngine::memories() const
{
    QList<MemoryEntry> list = m_session.radioModel().memories().values();
    std::sort(list.begin(), list.end(), [](const MemoryEntry& a, const MemoryEntry& b) {
        return a.freq < b.freq;
    });
    QVariantList out;
    for (const MemoryEntry& m : std::as_const(list)) {
        const QString dir = m.offsetDir.toLower();
        const bool ctcss = m.toneMode.toLower() == QLatin1String("ctcss_tx");
        out << QVariantMap{{QStringLiteral("index"), m.index}, {QStringLiteral("name"), m.name},
                           {QStringLiteral("freq"), m.freq}, {QStringLiteral("mode"), m.mode},
                           {QStringLiteral("group"), m.group},
                           // FM repeater: direction, shift (MHz) and CTCSS tone.
                           {QStringLiteral("dir"), dir == QLatin1String("up") || dir == QLatin1String("down")
                                                       ? dir : QStringLiteral("simplex")},
                           {QStringLiteral("offset"), std::abs(m.repeaterOffset)},
                           {QStringLiteral("ctcss"), ctcss},
                           {QStringLiteral("tone"), m.toneValue > 0.0 ? QString::number(m.toneValue, 'f', 1) : QString()}};
    }
    return out;
}

void MobileEngine::recallMemory(int index)
{
    if (!m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    if (const auto mem = rm.memories().constFind(index); m_slice && mem != rm.memories().constEnd()) {
        const QString band = BandSettings::bandForFrequency(mem.value().freq);
        if (band != BandSettings::bandForFrequency(m_slice->frequency())
            && moveSliceToOwnPan(band, [this, index] { recallMemory(index); })) {
            return;
        }
    }
    qCInfo(lcMobile) << "recall memory" << index;
    // The view centred on the memory's passband once the radio has set it.
    centreWhenSettled();
    if (rm.usesLocalMemoryBank()) {
        rm.recallCachedMemory(index);
        return;
    }
    // The radio applies a memory to its ACTIVE slice, while the retune below
    // names ours: where the two differ (the radio kept another slice active,
    // as after a profile load), both slices moved. Ours is made active first
    // (upstream #7502, 55f891971; roadmap 153).
    if (m_slice) {
        rm.sendCommand(QStringLiteral("slice set %1 active=1").arg(m_slice->sliceId()));
    }
    rm.sendCommand(QStringLiteral("memory apply %1").arg(index));
    // As the desktop: the radio's memory apply sets the repeater direction and
    // shift but not tx_offset_freq, which moves the transmitter, so a
    // repeater memory transmitted on the receive frequency.
    const auto it = rm.memories().constFind(index);
    if (m_slice && it != rm.memories().constEnd()) {
        const QString retune = buildMemoryRecallRetuneCommand(m_slice->sliceId(), it.value());
        if (!retune.isEmpty()) {
            rm.sendCommand(retune);
        }
        const QString fixup = buildMemoryRecallSliceFixupCommand(m_slice->sliceId(), it.value());
        if (!fixup.isEmpty()) {
            rm.sendCommand(fixup);
        }
    }
}

void MobileEngine::saveMemory(const QString& name)
{
    if (!m_connected || !m_slice) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    if (!rm.memoriesWritable()) {
        setLastError(tr("This radio's memories cannot be written."));
        return;
    }
    createMemoryFromSlice(&rm, m_slice, name.trimmed(), this, [this](int code, const QString& body, int index) {
        if (code != 0) {
            setLastError(tr("The radio did not save the memory: %1").arg(body));
        } else {
            qCInfo(lcMobile) << "memory saved as" << index;
        }
        emit memoriesChanged();
    });
}

void MobileEngine::removeMemory(int index)
{
    if (m_connected) {
        qCInfo(lcMobile) << "remove memory" << index;
        m_session.radioModel().sendCommand(QStringLiteral("memory remove %1").arg(index));
    }
}

void MobileEngine::editMemory(int index, const QString& name, double freqMhz, const QString& mode,
                              const QString& dir, double offsetMhz, int ctcss, const QString& tone)
{
    if (!m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const auto it = rm.memories().constFind(index);
    if (it == rm.memories().constEnd() || !rm.memoriesWritable() || freqMhz <= 0.0) {
        return;
    }
    MemoryEntry e = it.value();
    e.name = name.trimmed();
    e.freq = freqMhz;
    if (!mode.isEmpty()) {
        e.mode = mode;
    }
    if (dir == QLatin1String("simplex") || dir == QLatin1String("down") || dir == QLatin1String("up")) {
        e.offsetDir = dir;
    }
    if (offsetMhz >= 0.0 && offsetMhz <= 100.0) {
        e.repeaterOffset = offsetMhz;
    }
    if (ctcss >= 0) {
        e.toneMode = ctcss ? QStringLiteral("ctcss_tx") : QStringLiteral("off");
    }
    if (!tone.isEmpty() && ctcssTones().contains(tone)) {
        e.toneValue = tone.toDouble();
    }
    const MemoryUpdateData update = buildMemoryUpdateData(e);
    qCInfo(lcMobile) << "edit memory" << index << e.freq << e.mode;
    rm.sendCmdPublic(QStringLiteral("memory set %1 %2").arg(index).arg(update.commandSuffix),
                     [this, &rm, index, kvs = update.kvs](int code, const QString& body) {
                         if (code == 0) {
                             rm.handleMemoryStatus(index, kvs);
                         } else {
                             setLastError(tr("The radio did not change the memory: %1").arg(body));
                         }
                         emit memoriesChanged();
                     });
}

bool MobileEngine::memoriesWritable() const
{
    return m_connected && m_session.radioModel().memoriesWritable();
}

QVariantList MobileEngine::tnfs() const
{
    QVariantList out;
    if (!m_connected) {
        return out;
    }
    for (const TnfEntry& t : m_session.radioModel().tnfModel().tnfs()) {
        out << QVariantMap{{QStringLiteral("id"), t.id}, {QStringLiteral("freq"), t.freqMhz},
                           {QStringLiteral("width"), t.widthHz}, {QStringLiteral("depth"), t.depthDb},
                           {QStringLiteral("permanent"), t.permanent}};
    }
    return out;
}

bool MobileEngine::tnfEnabled() const
{
    return m_session.radioModel().tnfModel().globalEnabled();
}

void MobileEngine::setTnfEnabled(bool on)
{
    if (tnfAvailable() && on != tnfEnabled()) {
        m_session.radioModel().tnfModel().requestGlobalTnfEnabled(on);
    }
}

bool MobileEngine::tnfAvailable() const
{
    return m_connected && m_session.radioModel().backendCapabilities().maxNotchFilters > 0;
}

bool MobileEngine::canAddTnf() const
{
    return tnfAvailable()
        && m_session.radioModel().tnfModel().tnfs().size() < m_session.radioModel().backendCapabilities().maxNotchFilters;
}

bool MobileEngine::tnfHasDepth() const
{
    return tnfAvailable() && m_session.radioModel().backendCapabilities().notchHasDepth;
}

void MobileEngine::addTnf(double freqMhz)
{
    if (!canAddTnf() || !m_slice) {
        return;
    }
    if (freqMhz <= 0.0) {
        freqMhz = m_slice->frequency() + (m_slice->filterLow() + m_slice->filterHigh()) / 2.0 / 1e6;
    }
    qCInfo(lcMobile) << "add TNF at" << freqMhz;
    m_session.radioModel().tnfModel().createTnf(freqMhz);
}

void MobileEngine::addTnfWith(double freqMhz, int widthHz, int depth, bool permanent)
{
    if (!canAddTnf() || freqMhz <= 0.0) {
        return;
    }
    PendingTnf& p = m_pendingTnf;
    p = PendingTnf{};
    p.freqMhz = freqMhz;
    p.widthHz = widthHz;
    p.depth = depth;
    p.permanent = permanent;
    for (const TnfEntry& t : m_session.radioModel().tnfModel().tnfs()) {
        p.known.insert(t.id);
    }
    p.untilMs = QDateTime::currentMSecsSinceEpoch() + 8000;
    qCInfo(lcMobile) << "add TNF at" << freqMhz << "width" << widthHz << "depth" << depth << "permanent" << permanent;
    m_session.radioModel().tnfModel().createTnf(freqMhz);
}

void MobileEngine::applyPendingTnf(int id)
{
    PendingTnf& p = m_pendingTnf;
    if (p.untilMs == 0 || p.known.contains(id)) {
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() > p.untilMs) {
        p.untilMs = 0;
        return;
    }
    const TnfEntry* t = m_session.radioModel().tnfModel().tnf(id);
    if (!t || std::abs(t->freqMhz - p.freqMhz) > 0.0005) {
        return;
    }
    // Cleared first: each setTnf below reports the notch changed again.
    p.untilMs = 0;
    qCInfo(lcMobile) << "TNF" << id << "settings: width" << p.widthHz << "depth" << p.depth << "permanent" << p.permanent;
    if (t->widthHz != p.widthHz) {
        setTnf(id, QStringLiteral("width"), p.widthHz);
    }
    if (tnfHasDepth() && t->depthDb != p.depth) {
        setTnf(id, QStringLiteral("depth"), p.depth);
    }
    if (t->permanent != p.permanent) {
        setTnf(id, QStringLiteral("permanent"), p.permanent);
    }
}

void MobileEngine::requestTnfCreate()
{
    if (canAddTnf() && m_slice) {
        emit tnfCreateRequested(m_slice->frequency() + (m_slice->filterLow() + m_slice->filterHigh()) / 2.0 / 1e6);
    }
}

void MobileEngine::setTnf(int id, const QString& key, const QVariant& value)
{
    if (!tnfAvailable()) {
        return;
    }
    TnfModel& tm = m_session.radioModel().tnfModel();
    if (!tm.tnf(id)) {
        return;
    }
    const RadioCapabilities caps = m_session.radioModel().backendCapabilities();
    if (key == QLatin1String("freq")) {
        tm.setTnfFreq(id, value.toDouble());
    } else if (key == QLatin1String("width")) {
        const int lo = caps.notchMinWidthHz > 0 ? int(caps.notchMinWidthHz) : 10;
        const int hi = caps.notchMaxWidthHz > 0 ? int(caps.notchMaxWidthHz) : 6000;
        tm.setTnfWidth(id, std::clamp(value.toInt(), lo, hi));
    } else if (key == QLatin1String("depth") && caps.notchHasDepth) {
        tm.setTnfDepth(id, std::clamp(value.toInt(), 1, 3));
    } else if (key == QLatin1String("permanent")) {
        tm.setTnfPermanent(id, value.toBool());
    }
}

void MobileEngine::removeTnf(int id)
{
    if (tnfAvailable() && m_session.radioModel().tnfModel().tnf(id)) {
        qCInfo(lcMobile) << "remove TNF" << id;
        m_session.radioModel().tnfModel().requestRemoveTnf(id);
    }
}

void MobileEngine::setupDxCluster()
{
    m_dx = new DxClusterClient(this);
    m_dx->initialize();
    connect(this, &MobileEngine::dxClusterChanged, this, &MobileEngine::dxClusterStatusChanged);
    connect(m_dx, &DxClusterClient::connected, this, [this] {
        m_dxState = QStringLiteral("connected");
        m_dxConnectedAt.start();
        m_dxLastLine.clear();
        // Kept while the cluster keeps closing each login at once.
        if (m_dxShortSessions < 2) {
            m_dxError.clear();
        }
        qCInfo(lcMobile) << "DX cluster connected to" << m_dx->host() << m_dx->port();
        emit dxClusterChanged();
    });
    // What the cluster says, kept for the log when it closes a login (its
    // reason is often its last line: "already logged in" and the like).
    connect(m_dx, &DxClusterClient::rawLineReceived, this, [this](const QString& line) {
        const QString text = line.trimmed();
        if (!text.isEmpty() && !text.startsWith(QLatin1String("DX de"), Qt::CaseInsensitive)) {
            m_dxLastLine = text.left(160);
        }
    });
    connect(m_dx, &DxClusterClient::disconnected, this, [this] {
        // Closed within a minute of each login, twice: the same call is
        // most likely logged in from another device, which the cluster
        // lets on only once (the user's two phones, each knocking the other
        // off every minute, the app stalling at each new login's spots).
        // Within minutes of a network change it is this device's own login
        // from the network before, which the cluster keeps until it notices
        // that connection is gone (the developer's iPad, build 180).
        if (m_dxConnectedAt.isValid() && m_dxConnectedAt.elapsed() < 60000) {
            const qint64 secs = m_dxConnectedAt.elapsed() / 1000;
            // After a network change, and as long as the closes go on in a row
            // after one: the cluster kept the old login for over ten minutes,
            // each network change leaving another (the developer's iPad,
            // build 181, dxc.nc7j.com).
            const bool moved = m_dxClosedSinceMove
                || (m_dxNetworkMoved.isValid() && m_dxNetworkMoved.elapsed() < 5 * 60 * 1000);
            m_dxClosedSinceMove = moved;
            qCInfo(lcMobile).noquote() << QStringLiteral("DX cluster: closed %1 s after login%2; its last line: \"%3\"")
                                              .arg(secs)
                                              .arg(moved ? QStringLiteral(" (the network changed %1 s ago)")
                                                                .arg(m_dxNetworkMoved.elapsed() / 1000)
                                                         : QString())
                                              .arg(m_dxLastLine);
            // Roadmap 539: "... is not allowed to login for another 263 secs": each
            // try before that only made it longer (263, 317, 349 s). Wait it out.
            static const QRegularExpression refused(QStringLiteral("not allowed to login for another (\\d+) sec"),
                                                    QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch wait = refused.match(m_dxLastLine);
            if (wait.hasMatch() && m_dxState != QLatin1String("off")) {
                waitForDxLogin(wait.captured(1).toInt());
                return;
            }
            if (++m_dxShortSessions >= 2) {
                const QString call = dxCluster().value(QStringLiteral("callsign")).toString();
                m_dxError = moved
                    ? tr("The cluster still has this device's login from the network before, and lets the new "
                         "one on once it notices that one is gone, which can take many minutes. To get on now, "
                         "give this device its own SSID in the Callsign field, e.g. %1-2.").arg(call)
                    : tr("The cluster closes each login at once: is %1 logged in from another device? "
                         "Give each its own SSID in the Callsign field, e.g. %1-2.").arg(call);
                qCInfo(lcMobile) << "DX cluster: closed" << m_dxShortSessions << "times right after login"
                                 << (moved ? "(after a network change)" : "");
            }
        } else {
            m_dxShortSessions = 0;
            m_dxClosedSinceMove = false;
        }
        // It reconnects by itself until disconnect() is called.
        if (m_dxState != QLatin1String("off")) {
            m_dxState = QStringLiteral("connecting");
            emit dxClusterChanged();
        }
    });
    connect(m_dx, &DxClusterClient::connectionError, this, [this](const QString& error) {
        // The "logged in elsewhere" answer outlasts each closed socket's own.
        if (m_dxShortSessions < 2) {
            m_dxError = error;
        }
        qCInfo(lcMobile) << "DX cluster:" << error;
        emit dxClusterChanged();
    });
    connect(m_dx, &DxClusterClient::spotReceived, this, [this](const DxSpot& spot) {
        ++m_dxSpotCount;
        m_dxLastSpotUtc = QDateTime::currentDateTimeUtc();
        emit dxClusterStatusChanged();
        // Our own spot back from the cluster, under the login call (with or
        // without its SSID).
        if (!m_dxSpotCall.isEmpty() && spot.dxCall.compare(m_dxSpotCall, Qt::CaseInsensitive) == 0
            && spot.spotterCall.section(QLatin1Char('-'), 0, 0)
                       .compare(dxCallsign().section(QLatin1Char('-'), 0, 0), Qt::CaseInsensitive) == 0) {
            qCInfo(lcMobile).noquote() << "DX cluster: our spot of" << spot.dxCall << "is on the cluster";
            m_dxSpotCall.clear();
            m_dxSpotTimer.start(kDxSpotStatusMs);
            setDxSpotStatus(tr("Spotted on the cluster: %1 on %2 kHz.")
                                .arg(spot.dxCall).arg(spot.freqMhz * 1000.0, 0, 'f', 1));
        }
        AppSettings& settings = AppSettings::instance();
        int lifetime = spot.lifetimeSec > 0 ? spot.lifetimeSec
                                            : settings.value(QStringLiteral("DxClusterSpotLifetimeSec"), 0).toInt();
        if (lifetime <= 0) {
            lifetime = settings.value(QStringLiteral("DxClusterSpotLifetime"), 30).toInt() * 60;
        }
        // A skimmer's (spotter CALL-#): the Reverse Beacon Network's, through
        // the cluster (roadmap 136); this station's own call goes to Heard
        // me, not onto the radio.
        if (spot.spotterCall.trimmed().endsWith(QLatin1String("-#"))) {
            if (!noteRbnSpot(spot.dxCall, spot.freqMhz, spot.spotterCall, spot.comment)) {
                queueRadioSpot(spot.dxCall, spot.freqMhz, QStringLiteral("RBN"), spot.spotterCall, spot.comment,
                               std::min(lifetime, 600), QStringLiteral("#8FBCDB"));
            }
            return;
        }
        // Spotted from (View › From, roadmap 136): a spot given far away
        // (a VK spotter's, with From on Europe) does not go onto the radio
        // at all, not only off this display; this station's own spot does.
        if (!spotFromOk(spot.spotterCall)
            && stripCallSsid(spot.spotterCall) != stripCallSsid(dxCallsign())) {
            // An alert has its own Heard in (roadmap 563).
            considerAlert({.call = spot.dxCall, .mhz = spot.freqMhz, .spotter = spot.spotterCall,
                           .park = parkInComment(spot.comment), .summit = summitInComment(spot.comment)}, -1);
            ++m_dxSpotsFarAway;
            if (!m_spotsNotifyTimer.isActive()) {
                m_spotsNotifyTimer.start();   // the Spots tab says so (561)
            }
            return;
        }
        const QString color = spot.color.isEmpty()
            ? settings.value(QStringLiteral("DxClusterSpotColor"), QStringLiteral("#D2B48C")).toString()
            : spot.color;
        queueRadioSpot(spot.dxCall, spot.freqMhz, QStringLiteral("DXCluster"), spot.spotterCall, spot.comment,
                       lifetime, color);
    });
    // A spot the cluster refuses is answered with a line of its own (DX
    // Spider: "Error - ...", "Sorry, ...").
    connect(m_dx, &DxClusterClient::rawLineReceived, this, [this](const QString& line) {
        if (m_dxSpotCall.isEmpty() || !m_dxSpotTimer.isActive()) {
            return;
        }
        if (line.startsWith(QLatin1String("Error"), Qt::CaseInsensitive)
            || line.startsWith(QLatin1String("Sorry"), Qt::CaseInsensitive)) {
            qCInfo(lcMobile).noquote() << "DX cluster: spot refused:" << line;
            m_dxSpotCall.clear();
            m_dxSpotTimer.start(kDxSpotStatusMs);
            setDxSpotStatus(tr("The cluster did not take the spot: %1").arg(line));
            setLastError(tr("The cluster did not take the spot: %1").arg(line));
        }
    });
    // Waits for the echo, then keeps the outcome on show for a while.
    m_dxSpotTimer.setSingleShot(true);
    connect(&m_dxSpotTimer, &QTimer::timeout, this, [this] {
        if (m_dxSpotCall.isEmpty()) {
            setDxSpotStatus({});
            return;
        }
        qCInfo(lcMobile).noquote() << "DX cluster: our spot of" << m_dxSpotCall << "not seen back in"
                                   << kDxSpotEchoMs / 1000 << "s";
        m_dxSpotCall.clear();
        m_dxSpotTimer.start(kDxSpotStatusMs);
        setDxSpotStatus(tr("Spot sent: %1. Not seen back from the cluster yet (a filter there may hide it).")
                            .arg(m_dxSpotLine));
    });
    m_dxSendTimer.setInterval(1000);
    connect(&m_dxSendTimer, &QTimer::timeout, this, [this] {
        if (m_dxQueue.isEmpty() || !m_connected) {
            return;
        }
        const int n = std::min<int>(m_dxQueue.size(),
                                    std::max(1, AppSettings::instance().value(QStringLiteral("RbnRateLimit"), 10).toInt()));
        for (int i = 0; i < n; ++i) {
            m_session.radioModel().sendCommand(m_dxQueue.at(i));
        }
        m_dxQueue.remove(0, n);
    });
    m_dxSendTimer.start();

    m_spotsNotifyTimer.setSingleShot(true);
    m_spotsNotifyTimer.setInterval(500);
    connect(&m_spotsNotifyTimer, &QTimer::timeout, this, &MobileEngine::spotsChanged);
    // With an age limit, spots leave the display as they age.
    m_spotsAgeTimer.setInterval(30000);
    connect(&m_spotsAgeTimer, &QTimer::timeout, this, [this] {
        if (spotMaxAgeMin() > 0 && showSpots()) {
            emit spotsChanged();
        }
    });
    m_spotsAgeTimer.start();
    SpotModel& spots = m_session.radioModel().spotModel();
    auto spotsMoved = [this] {
        if (!m_spotsNotifyTimer.isActive()) {
            m_spotsNotifyTimer.start();
        }
    };
    connect(&spots, &SpotModel::spotAdded, this, spotsMoved);
    connect(&spots, &SpotModel::spotUpdated, this, spotsMoved);
    connect(&spots, &SpotModel::spotRemoved, this, spotsMoved);
    connect(&spots, &SpotModel::spotsCleared, this, spotsMoved);
    connect(&spots, &SpotModel::spotsRefreshed, this, spotsMoved);
    // The radio's callsign is the cluster login when none is set here.
    connect(&m_session.radioModel(), &RadioModel::infoChanged, this, &MobileEngine::dxClusterChanged);
}

void MobileEngine::spotTest(const QString& action)
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !m_slice) {
        return;
    }
    if (action == QLatin1String("add")) {
        const double f = m_slice->frequency();
        const struct { const char* call; double offsetKhz; const char* comment; } tests[] = {
            {"OH0TEST", 2.0, "test spot"}, {"OH0TST2", 2.3, "close by"}, {"OH0TST3", -3.0, "CW 599"}};
        for (const auto& t : tests) {
            const QString freq = QString::number(f + t.offsetKhz / 1000.0, 'f', 6);
            rm.sendCommand(QStringLiteral("spot add callsign=%1 rx_freq=%2 tx_freq=%2 source=OksaSDR-test "
                                          "trigger_action=none lifetime_seconds=300 color=#FF3FB6FF comment=%3")
                               .arg(QLatin1String(t.call), freq,
                                    QString::fromLatin1(t.comment).replace(QLatin1Char(' '), QChar(0x7f))));
        }
    } else if (action.startsWith(QLatin1String("rtty="))) {
        // An RTTY spot at a frequency (the render tool's spot tap in RTTY).
        rm.sendCommand(QStringLiteral("spot add callsign=OH0RTTY rx_freq=%1 tx_freq=%1 mode=RTTY source=OksaSDR-test "
                                      "trigger_action=none lifetime_seconds=120 color=#FF3FB6FF")
                           .arg(QString::number(action.mid(5).toDouble(), 'f', 6)));
    } else if (action.startsWith(QLatin1String("psk="))) {
        // A PSK31 spot at a frequency (the render tool's spot tap in PSK).
        rm.sendCommand(QStringLiteral("spot add callsign=OH0PSK rx_freq=%1 tx_freq=%1 mode=PSK31 source=OksaSDR-test "
                                      "trigger_action=none lifetime_seconds=120 color=#FF3FB6FF")
                           .arg(QString::number(action.mid(4).toDouble(), 'f', 6)));
    } else if (action.startsWith(QLatin1String("spot="))) {
        // spot=CALL,MHZ,SPOTTER,SOURCE[,MODE[,COMMENT[,#RRGGBB]]]: a spot as a cluster
        // or a program gives one (roadmap 132's alerts and spotter's place);
        // COMMENT's _ are its spaces (a mode named inside it, roadmap 137);
        // an empty MODE gives none. clear takes these off too.
        const QStringList f = action.mid(5).split(QLatin1Char(','));
        if (f.size() >= 4) {
            const QString call = f.at(0).trimmed().toUpper();
            m_spotTestCalls.insert(call);
            const QString mode = f.value(4).trimmed();
            const QString comment = f.size() >= 6 ? f.at(5).trimmed().replace(QLatin1Char('_'), QChar(0x7f)) : QStringLiteral("test");
            QString colour = f.value(6).trimmed().remove(QLatin1Char('#'));
            colour = colour.isEmpty() ? QStringLiteral("3FB6FF") : colour;
            rm.sendCommand(QStringLiteral("spot add callsign=%1 rx_freq=%2 tx_freq=%2 source=%3 spotter_callsign=%4 %5"
                                          "trigger_action=none lifetime_seconds=300 color=#FF%7 comment=%6")
                               .arg(call, QString::number(f.at(1).toDouble(), 'f', 6), f.at(3).trimmed(), f.at(2).trimmed(),
                                    mode.isEmpty() ? QString() : QStringLiteral("mode=%1 ").arg(mode), comment, colour));
            qCInfo(lcMobile).noquote() << "spot test: added" << call << f.at(1) << "spotted by" << f.at(2) << "source" << f.at(3);
        }
    } else if (action == QLatin1String("clear")) {
        for (const SpotData& s : rm.spotModel().spots()) {
            if (s.source == QLatin1String("OksaSDR-test") || s.callsign.startsWith(QLatin1String("OH0TEST"))
                || m_spotTestCalls.contains(s.callsign.toUpper()) || s.comment == QLatin1String("test")) {
                rm.sendCommand(QStringLiteral("spot remove %1").arg(s.index));
            }
        }
    } else if (action == QLatin1String("clearparks")) {
        // The park programs' spots a test put on the radio (roadmap 109).
        int n = 0;
        for (const SpotData& s : rm.spotModel().spots()) {
            if (s.source == QLatin1String("POTA") || s.source == QLatin1String("WWFF")) {
                rm.sendCommand(QStringLiteral("spot remove %1").arg(s.index));
                ++n;
            }
        }
        qCInfo(lcMobile) << "spot test: removed" << n << "POTA / WWFF spots";
    }
}

QString MobileEngine::cwxSidetoneStats() const
{
    return QStringLiteral("%1 key-downs, %2 ms keyed")
        .arg(m_cwxSidetoneDowns.load(std::memory_order_relaxed))
        .arg(m_cwxSidetoneKeyedMs.load(std::memory_order_relaxed));
}

void MobileEngine::devCommand(const QString& command)
{
    m_session.radioModel().sendCmdPublic(command, [command](int code, const QString& body) {
        qInfo().noquote() << QStringLiteral("radio-commands: \"%1\" -> 0x%2 %3").arg(command, QString::number(code, 16), body);
    });
}

QString MobileEngine::dxSpotLine(const QString& call, const QString& remark) const
{
    const QString dx = call.trimmed().toUpper();
    // A call: letters and digits (both), parts joined by "/".
    static const QRegularExpression callRe(QStringLiteral("^[A-Z0-9]+(/[A-Z0-9]+)*$"));
    static const QRegularExpression letter(QStringLiteral("[A-Z]"));
    static const QRegularExpression digit(QStringLiteral("[0-9]"));
    const double mhz = qsoDefaults().value(QStringLiteral("freq")).toDouble();
    if (dx.size() < 3 || !callRe.match(dx).hasMatch() || !dx.contains(letter) || !dx.contains(digit) || mhz <= 0.0) {
        return {};
    }
    // Never empty: DX Spider drops a spot without a remark (the desktop's
    // note), so the mode when none is typed.
    QString text = remark.simplified();
    if (text.isEmpty()) {
        text = QsoLog::shownMode(qsoDefaults().value(QStringLiteral("mode")).toString());
    }
    if (text.isEmpty()) {
        text = QStringLiteral("Spotted via OksaSDR");
    }
    return QStringLiteral("DX %1 %2 %3").arg(mhz * 1000.0, 0, 'f', 1).arg(dx, text);
}

bool MobileEngine::sendDxSpot(const QString& call, const QString& remark)
{
    const QString line = dxSpotLine(call, remark);
    if (line.isEmpty()) {
        return false;
    }
    // This radio's frequency, the one cluster connection (413 a).
    return m_first ? m_first->sendDxSpotLine(call, line) : sendDxSpotLine(call, line);
}

bool MobileEngine::sendDxSpotLine(const QString& call, const QString& line)
{
    if (!m_dx || !m_dx->isConnected()) {
        setLastError(tr("Not spotted: the DX cluster is not connected (Setup › Spots)."));
        return false;
    }
    m_dx->sendCommand(line);
    qCInfo(lcMobile).noquote() << "DX cluster: spot sent:" << line;
    m_dxSpotCall = call.trimmed().toUpper();
    m_dxSpotLine = line;
    m_dxSpotTimer.start(kDxSpotEchoMs);
    setDxSpotStatus(tr("Spot sent: %1").arg(line));
    return true;
}

void MobileEngine::setDxSpotStatus(const QString& status)
{
    if (status != m_dxSpotStatus) {
        m_dxSpotStatus = status;
        emit dxSpotStatusChanged();
    }
}

QString MobileEngine::stripCallSsid(const QString& call)
{
    return call.section(QLatin1Char('-'), 0, 0).trimmed().toUpper();
}

QString MobileEngine::dxCallsign() const
{
    const QString own = AppSettings::instance().value(QStringLiteral("DxClusterCallsign")).toString().trimmed();
    return own.isEmpty() ? m_session.radioModel().callsign().trimmed() : own;
}

QVariantList MobileEngine::spots() const
{
    QVariantList out;
    if (!m_connected || !showSpots()) {
        return out;
    }
    const QString modes = spotModes();
    const QStringList sources = spotSources();
    const qint64 maxAgeMs = qint64(spotMaxAgeMin()) * 60 * 1000;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // Roadmap 555: asked once, not for each spot.
    const QVariantMap dxcc = spotDxcc();
    const bool showNeed = dxcc.value(QStringLiteral("on")).toBool() && dxcc.value(QStringLiteral("wait")).toString().isEmpty();
    const std::shared_ptr<const LotwUsers> lotwUsers = showNeed ? lotwUsersForSpots() : nullptr;
    const int lotwDays = spotLotwDays();
    for (const SpotData& s : m_session.radioModel().spotModel().spots()) {
        if (maxAgeMs > 0 && s.addedMs > 0 && now - s.addedMs > maxAgeMs) {
            continue;
        }
        if (!sources.contains(spotSourceKind(s.source))) {
            continue;
        }
        // Spotted from (132): anywhere, this station's continent or country.
        if (!spotFromOk(s.spotterCallsign)) {
            continue;
        }
        if (modes != QLatin1String("all")) {
            // The spot's own mode, else its comment's, else as the spot alerts
            // tell a bare one: an FT8 / FT4 frequency, then the band's part.
            QString named = s.mode.trimmed().toUpper();
            if (named.isEmpty()) {
                named = SpotModeResolver::extractSpotModeFromComment(s.comment);
            }
            if (named.isEmpty()) {
                named = modeByDigitalFrequency(s.rxFreqMhz);
            }
            if (named.isEmpty()) {
                named = SpotModeResolver::inferSpotModeFromBand(s.rxFreqMhz);
            }
            QString mode = SpotModeResolver::mapSpotModeToRadioMode(named, s.rxFreqMhz);
            // The resolver's table has no entry for these two: the band guess
            // gives DIGU, and a spot can name either.
            if (named == QLatin1String("DIGU") || named == QLatin1String("DIGL")) {
                mode = named;
            }
            const bool cw = mode.startsWith(QLatin1String("CW"));
            const bool digital = mode.startsWith(QLatin1String("DIG")) || mode == QLatin1String("RTTY")
                || mode == QLatin1String("FDV");
            const bool phone = !mode.isEmpty() && !cw && !digital;
            if ((modes == QLatin1String("cw") && !cw) || (modes == QLatin1String("digital") && !digital)
                || (modes == QLatin1String("phone") && !phone)) {
                continue;
            }
        }
        // Roadmap 274: the activator's park, and whether this station has
        // not hunted it yet (the display fills such a spot's tag).
        const QString parkRef = activatorPark(s.callsign);
        const bool newPark = !parkRef.isEmpty() && !parkHunted(parkRef);
        // The tag's own background, when the program that made the spot gave
        // one: "#AARRGGBB" with its own opacity, as the desktop draws it with
        // its background override off. A missing, malformed or fully
        // transparent one is none.
        const QColor background = s.backgroundColor.startsWith(QLatin1Char('#')) ? QColor(s.backgroundColor) : QColor();
        const bool hasBackground = background.isValid() && background.alpha() > 0;
        const QString band = showNeed ? QsoLog::bandOf(s.rxFreqMhz) : QString();
        // Issue 43: the mode as a tap on the spot reads it, else by the
        // frequency as in the filter above. A named mode that is not known
        // stays so: the frequency is no better.
        const QString kind = spotSourceKind(s.source);
        QString named = showNeed ? spotNamedMode(s) : QString();
        // The feeds' own comments have modes the resolver does not know
        // (MSK144, DATA): PSK Reporter's begins with it, a park's ends with it.
        if (showNeed && named.isEmpty()) {
            if (kind == QLatin1String("psk")) {
                named = s.comment.section(QLatin1Char(' '), 0, 0);
            } else if (kind == QLatin1String("pota") || kind == QLatin1String("wwff")) {
                const QString last = s.comment.trimmed().section(QLatin1Char(' '), -1);
                named = knownModeGroup(last).isEmpty() ? QString() : last;
            }
        }
        const bool guessed = showNeed && named.isEmpty();
        if (guessed) {
            named = modeByDigitalFrequency(s.rxFreqMhz);
            if (named.isEmpty()) {
                named = SpotModeResolver::inferSpotModeFromBand(s.rxFreqMhz);
            }
        }
        const QString group = knownModeGroup(named);
        const int status = showNeed ? spotDxccNeed(s.callsign, band, group) : -1;
        const int need = std::max(0, status);
        const QString needColor = need == 0 ? QString()
            : dxcc.value(need == 2 ? QStringLiteral("dxcc") : need == 1 ? QStringLiteral("dxccBand") : QStringLiteral("dxccMode")).toString();
        // By my log: a spot not needed from the cluster, RBN or PSK Reporter
        // takes a neutral colour, a park's keeps its own, which also is the
        // outline of a needed one. A colour another program gave stays.
        const bool parkKind = kind == QLatin1String("pota") || kind == QLatin1String("wwff");
        const bool ofSource = showNeed && spotColourIsSources(kind, s.color);
        const bool sourceColour = status >= 0 && ofSource;
        QString plainColor = status == 0 && sourceColour && !parkKind && !hasBackground
            ? dxcc.value(QStringLiteral("other")).toString() : QString();
        // Issue 39: the parks' yellow and green are defaults too. A chosen one
        // goes on every spot of that program, also the own call's and one
        // whose DXCC is not certain, or the old colour stayed among the new.
        if (parkKind && ofSource && !hasBackground && dxcc.value(kind + QStringLiteral("Own")).toBool()) {
            plainColor = dxcc.value(kind).toString();
        }
        // The strip of a needed DXCC in a park not hunted yet: its program's
        // colour, also on a cluster spot. An activator on both lists has the
        // one read last there.
        QString parkColor;
        if (need > 0 && newPark) {
            const bool wwff = parkKind ? kind == QLatin1String("wwff") : activatorProgram(s.callsign) == QLatin1String("WWFF");
            parkColor = dxcc.value(wwff ? QStringLiteral("wwff") : QStringLiteral("pota")).toString();
        }
        // Worked (1) or confirmed (2) on this band, as the log has it. The mark
        // is not for a park's spot (the park counts there), one filled for a
        // new park, nor one another program coloured; a needed DXCC can always
        // have it: worked, but not confirmed yet.
        const int worked = showNeed ? spotWorked(s.callsign, band) : -1;
        const int mark = worked > 0 && (need > 0 || (ofSource && !hasBackground && !parkKind && !newPark)) ? worked : 0;
        // Issue 50: how likely LoTW is to confirm a contact, told of every
        // station but this one, marked only on a DXCC needed.
        QString lotw;
        LotwUsers::Answer upload;
        if (lotwUsers && !spotIsOwnCall(s.callsign)) {
            upload = lotwUsers->judge(s.callsign, lotwDays);
            lotw = upload.upload == LotwUsers::Upload::Recent ? QStringLiteral("recent")
                : upload.upload == LotwUsers::Upload::Old ? QStringLiteral("old")
                : upload.upload == LotwUsers::Upload::Home ? QStringLiteral("home") : QStringLiteral("none");
        }
        const bool lotwMark = need > 0 && (lotw == QLatin1String("old") || lotw == QLatin1String("none"));
        out << QVariantMap{{QStringLiteral("index"), s.index}, {QStringLiteral("call"), s.callsign},
                           {QStringLiteral("freq"), s.rxFreqMhz}, {QStringLiteral("mode"), s.mode},
                           {QStringLiteral("comment"), s.comment}, {QStringLiteral("spotter"), s.spotterCallsign},
                           {QStringLiteral("color"), s.color},
                           {QStringLiteral("background"), hasBackground ? background.name(QColor::HexArgb) : QString()},
                           {QStringLiteral("source"), s.source},
                           {QStringLiteral("park"), parkRef}, {QStringLiteral("newPark"), newPark},
                           // Room on a full band before the ordinary spots
                           // (569), only while some hunted parks are known:
                           // without them every park looks new.
                           {QStringLiteral("parkFirst"), newPark && !m_wkParks.isEmpty()},
                           {QStringLiteral("need"), need}, {QStringLiteral("needBand"), band},
                           {QStringLiteral("needMode"), need == 3 ? group : QString()},
                           {QStringLiteral("modeGuessed"), need == 3 && guessed},
                           {QStringLiteral("needColor"), needColor}, {QStringLiteral("plainColor"), plainColor},
                           {QStringLiteral("parkOutline"), need > 0 && sourceColour && parkKind},
                           {QStringLiteral("parkColor"), parkColor}, {QStringLiteral("mark"), mark},
                           {QStringLiteral("markColor"), mark > 0 ? dxcc.value(QStringLiteral("worked")).toString() : QString()},
                           // Fainter only when the DXCC is certain and not needed.
                           {QStringLiteral("faint"), mark > 0 && status == 0},
                           // In words: a park's spot tells it only with its mark.
                           {QStringLiteral("worked"), parkKind && mark == 0 ? -1 : worked},
                           {QStringLiteral("lotw"), lotw}, {QStringLiteral("lotwDate"), upload.last.toString(Qt::ISODate)},
                           {QStringLiteral("lotwHome"), upload.home}, {QStringLiteral("lotwMark"), lotwMark},
                           {QStringLiteral("lotwColor"), lotwMark ? dxcc.value(QStringLiteral("lotw")).toString() : QString()},
                           {QStringLiteral("kind"), kind}};
    }
    return out;
}

// The spots shown by source (roadmap 131: the View tab's Shown / Hidden
// did not say that it had to be on, and spots showed with this device's
// cluster and park spots off: they were the radio's, from the user's iPad).
// Every spot is the radio's; its source tells where it came from: this
// app's and the desktop's DX cluster send DXCluster, the park spots POTA
// and WWFF; anything else (SmartSDR's, another program's) is "other".
namespace {
const QStringList kSpotSources = {QStringLiteral("cluster"), QStringLiteral("rbn"), QStringLiteral("psk"),
                                  QStringLiteral("pota"), QStringLiteral("wwff"), QStringLiteral("other")};
const QString kSpotSourcesKey = QStringLiteral("MobileSpotSources");
} // namespace

QString MobileEngine::spotSourceKind(const QString& source)
{
    if (source.compare(QLatin1String("DXCluster"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("cluster");
    }
    // Roadmap 136: skimmer spots (this app's through the cluster, the
    // desktop's straight from RBN) and PSK Reporter's.
    if (source.compare(QLatin1String("RBN"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("rbn");
    }
    if (source.compare(QLatin1String("PSKReporter"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("psk");
    }
    if (source.compare(QLatin1String("POTA"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("pota");
    }
    if (source.compare(QLatin1String("WWFF"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("wwff");
    }
    return QStringLiteral("other");
}

QStringList MobileEngine::spotSources() const
{
    const QVariant saved = AppSettings::instance().value(kSpotSourcesKey);
    if (!saved.isValid() || saved.isNull()) {
        // Before 131: Shown showed all, Hidden none.
        const bool shown = AppSettings::instance().value(QStringLiteral("MobileShowSpots"), QStringLiteral("True")).toString()
            == QLatin1String("True");
        return shown ? kSpotSources : QStringList();
    }
    QStringList out;
    const QStringList chosen = saved.toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString& s : kSpotSources) {
        if (chosen.contains(s)) {
            out << s;
        }
    }
    return out;
}

void MobileEngine::setSpotSourceShown(const QString& source, bool shown)
{
    if (!kSpotSources.contains(source)) {
        return;
    }
    QStringList now = spotSources();
    if (shown == now.contains(source)) {
        return;
    }
    if (shown) {
        now << source;
    } else {
        now.removeAll(source);
    }
    // Saved even when empty ("none"), so the old Shown does not come back.
    AppSettings::instance().setValue(kSpotSourcesKey, now.isEmpty() ? QStringLiteral("none") : now.join(QLatin1Char(',')));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "spots shown from:" << (now.isEmpty() ? QStringLiteral("none") : now.join(QStringLiteral(", ")));
    emit spotsChanged();
}

QVariantMap MobileEngine::spotCounts() const
{
    QVariantMap counts{{QStringLiteral("cluster"), 0}, {QStringLiteral("rbn"), 0}, {QStringLiteral("psk"), 0},
                       {QStringLiteral("pota"), 0}, {QStringLiteral("wwff"), 0}, {QStringLiteral("other"), 0}};
    if (!m_connected) {
        return counts;
    }
    for (const SpotData& s : m_session.radioModel().spotModel().spots()) {
        const QString kind = spotSourceKind(s.source);
        counts[kind] = counts.value(kind).toInt() + 1;
    }
    return counts;
}

// Roadmap 561 (the user: "Miksi ios ei näy spotteja bandilla"): how many of
// the cluster's spots From leaves out while none of them passes; 0 when From
// is Anywhere, Cluster is not chosen or some do pass.
int MobileEngine::spotsLeftOutByFrom() const
{
    if (!m_connected || spotFrom() == QLatin1String("anywhere")
        || !spotSources().contains(QStringLiteral("cluster"))) {
        return 0;
    }
    int out = int(std::min<quint64>(m_dxSpotsFarAway, 99999));
    for (const SpotData& s : m_session.radioModel().spotModel().spots()) {
        if (spotSourceKind(s.source) != QLatin1String("cluster")) {
            continue;
        }
        if (spotFromOk(s.spotterCallsign)) {
            return 0;
        }
        ++out;   // another device's, given far away
    }
    return out;
}

bool MobileEngine::showSpots() const
{
    return !spotSources().isEmpty();
}

void MobileEngine::setShowSpots(bool on)
{
    if (on != showSpots()) {
        AppSettings::instance().setValue(kSpotSourcesKey, on ? kSpotSources.join(QLatin1Char(',')) : QStringLiteral("none"));
        AppSettings::instance().save();
        emit spotsChanged();
    }
}

QString MobileEngine::spotModes() const
{
    const QString m = AppSettings::instance().value(QStringLiteral("MobileSpotModes"), QStringLiteral("all")).toString();
    return (m == QLatin1String("cw") || m == QLatin1String("phone") || m == QLatin1String("digital")) ? m
                                                                                                      : QStringLiteral("all");
}

void MobileEngine::setSpotModes(const QString& modes)
{
    if (modes != spotModes()) {
        AppSettings::instance().setValue(QStringLiteral("MobileSpotModes"), modes);
        AppSettings::instance().save();
        emit spotsChanged();
    }
}

int MobileEngine::spotMaxAgeMin() const
{
    return std::clamp(AppSettings::instance().value(QStringLiteral("MobileSpotMaxAgeMin"), 0).toInt(), 0, 240);
}

void MobileEngine::setSpotMaxAgeMin(int minutes)
{
    minutes = std::clamp(minutes, 0, 240);
    if (minutes != spotMaxAgeMin()) {
        AppSettings::instance().setValue(QStringLiteral("MobileSpotMaxAgeMin"), minutes);
        AppSettings::instance().save();
        emit spotsChanged();
    }
}

QVariantMap MobileEngine::dxCluster() const
{
    if (m_first) {   // one for both radios (413 a)
        return m_first->dxCluster();
    }
    const AppSettings& settings = AppSettings::instance();
    const QString own = settings.value(QStringLiteral("DxClusterCallsign")).toString().trimmed();
    return {
        {QStringLiteral("host"), settings.value(QStringLiteral("DxClusterHost"), QStringLiteral("dxc.nc7j.com")).toString()},
        {QStringLiteral("port"), settings.value(QStringLiteral("DxClusterPort"), 7300).toInt()},
        {QStringLiteral("callsign"), dxCallsign()},
        {QStringLiteral("callsignFromRadio"), own.isEmpty()},
        {QStringLiteral("autoConnect"),
         settings.value(QStringLiteral("DxClusterAutoConnect"), QStringLiteral("False")).toString() == QLatin1String("True")},
        {QStringLiteral("state"), m_dxState},
        {QStringLiteral("error"), m_dxError},
    };
}

QString MobileEngine::dxClusterStatus() const
{
    const QVariantMap cfg = dxCluster();
    const QString server = QStringLiteral("%1:%2").arg(cfg.value(QStringLiteral("host")).toString())
                               .arg(cfg.value(QStringLiteral("port")).toInt());
    if (m_dxState == QLatin1String("connected")) {
        const QString spots = m_dxSpotCount > 0
            ? tr("%1 spots so far, the latest at %2 UTC").arg(m_dxSpotCount).arg(m_dxLastSpotUtc.toString(QStringLiteral("HH:mm")))
            : tr("no spots yet");
        const QString connected = tr("Connected to %1 as %2; %3.").arg(server, cfg.value(QStringLiteral("callsign")).toString(), spots);
        return m_dxShortSessions >= 2 ? connected + QLatin1Char(' ') + m_dxError : connected;
    }
    if (m_dxState == QLatin1String("connecting")) {
        return m_dxError.isEmpty() ? tr("Connecting to %1…").arg(server)
                                   : tr("Connecting to %1 again (%2)").arg(server, m_dxError);
    }
    return m_dxError.isEmpty() ? tr("Not connected.") : tr("Not connected: %1").arg(m_dxError);
}

QString MobileEngine::dxClusterStatusKind() const
{
    if (m_dxState == QLatin1String("connected")) {
        return QStringLiteral("ok");
    }
    return m_dxState == QLatin1String("off") && !m_dxError.isEmpty() ? QStringLiteral("failed") : QString();
}

void MobileEngine::setDxCluster(const QString& key, const QVariant& value)
{
    AppSettings& settings = AppSettings::instance();
    if (key == QLatin1String("host")) {
        settings.setValue(QStringLiteral("DxClusterHost"), value.toString().trimmed());
    } else if (key == QLatin1String("port")) {
        settings.setValue(QStringLiteral("DxClusterPort"), std::clamp(value.toInt(), 1, 65535));
    } else if (key == QLatin1String("callsign")) {
        settings.setValue(QStringLiteral("DxClusterCallsign"), value.toString().trimmed().toUpper());
    } else if (key == QLatin1String("autoConnect")) {
        settings.setValue(QStringLiteral("DxClusterAutoConnect"), value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
    } else {
        return;
    }
    settings.save();
    emit dxClusterChanged();
}

void MobileEngine::connectDxCluster()
{
    const QVariantMap cfg = dxCluster();
    const QString call = cfg.value(QStringLiteral("callsign")).toString();
    if (!m_connected || call.isEmpty()) {
        if (call.isEmpty()) {
            setLastError(tr("The DX cluster needs a callsign: set it in Radio Setup or under Spots."));
        }
        return;
    }
    m_dxWanted = true;
    m_dxLoginWait.stop();
    m_dxState = QStringLiteral("connecting");
    m_dxError.clear();
    m_dxShortSessions = 0;
    m_dxClosedSinceMove = false;
    m_dxSpotCount = 0;
    m_dxSpotsFarAway = 0;
    qCInfo(lcMobile) << "DX cluster connect" << cfg.value(QStringLiteral("host")).toString()
                     << cfg.value(QStringLiteral("port")).toInt();
    m_dx->connectToCluster(cfg.value(QStringLiteral("host")).toString(),
                           quint16(cfg.value(QStringLiteral("port")).toInt()), call);
    emit dxClusterChanged();
}

void MobileEngine::testDxConnect(const QString& host, quint16 port)
{
    m_dxWanted = true;
    m_dxLoginWait.stop();
    m_dxState = QStringLiteral("connecting");
    m_dxError.clear();
    m_dxShortSessions = 0;
    m_dxClosedSinceMove = false;
    qCInfo(lcMobile) << "DX cluster connect (test)" << host << port;
    m_dx->connectToCluster(host, port, dxCallsign());
    emit dxClusterChanged();
}

// The cluster said how long it takes no login from this callsign: the client's
// own tries stop, and the login is made once when that time is over.
void MobileEngine::waitForDxLogin(int secs)
{
    const int wait = std::clamp(secs, 1, 30 * 60) + 10;
    m_dx->disconnect();
    m_dxState = QStringLiteral("connecting");
    m_dxError = tr("the cluster takes no login from this callsign before %1, after many in a short time")
                    .arg(QTime::currentTime().addSecs(wait).toString(QStringLiteral("HH:mm")));
    qCInfo(lcMobile) << "DX cluster: no login for" << secs << "s, the next one in" << wait << "s";
    m_dxLoginWait.start(wait * 1000);
    emit dxClusterChanged();
}

// The cluster feeds the radio; without one it waits (and comes back with the
// radio when it was on).
void MobileEngine::parkDxCluster()
{
    if (!m_dx || m_dxState == QLatin1String("off")) {
        return;
    }
    m_dxLoginWait.stop();
    m_dx->disconnect();
    m_dxState = QStringLiteral("off");
    m_dxQueue.clear();
    emit dxClusterChanged();
}

void MobileEngine::disconnectDxCluster()
{
    m_dxWanted = false;
    m_dxLoginWait.stop();
    m_dxState = QStringLiteral("off");
    // The cluster's spots not yet sent; the park programs' stay queued.
    m_dxQueue.removeIf([](const QString& cmd) { return cmd.contains(QLatin1String(" source=DXCluster ")); });
    m_dx->disconnect();
    emit dxClusterChanged();
}

// A spot to the radio's list, as the desktop's queueSpotCmd: once a lifetime
// for a call on the same frequency (from any source, the desktop's
// isDuplicateSpot), sent a few a second (RbnRateLimit).
bool MobileEngine::queueRadioSpot(const QString& call, double freqMhz, const QString& source, const QString& spotter,
                                  const QString& comment, int lifetimeSec, QString color)
{
    if (!m_connected || call.trimmed().isEmpty() || freqMhz <= 0.0) {
        return false;
    }
    // Already on the radio from anywhere (this app's other source, the
    // user's other devices, SmartSDR, another program): the same call
    // within 1 kHz is not added again (roadmap 136, the user: "ettei
    // turhaan tuoda samoja spotteja monesta paikasta").
    for (const SpotData& s : m_session.radioModel().spotModel().spots()) {
        if (std::abs(s.rxFreqMhz - freqMhz) < 0.001 && s.callsign.compare(call.trimmed(), Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto seen = m_dxSeen.constFind(call);
    if (seen != m_dxSeen.constEnd() && std::abs(seen->first - freqMhz) < 0.001
        && now - seen->second <= qint64(lifetimeSec) * 1000) {
        return false;
    }
    m_dxSeen.insert(call, {freqMhz, now});
    if (color.length() == 7) {
        color = QStringLiteral("#FF") + color.mid(1);
    }
    const QString freq = QString::number(freqMhz, 'f', 6);
    // trigger_action=none: a tap on the spot never retunes or changes
    // the mode of another client's slice (the desktop's #1846).
    QString cmd = QStringLiteral("spot add callsign=%1 rx_freq=%2 tx_freq=%2 source=%3 "
                                 "spotter_callsign=%4 trigger_action=none lifetime_seconds=%5")
                      .arg(QString(call).replace(QLatin1Char(' '), QChar(0x7f)), freq, source,
                           QString(spotter).replace(QLatin1Char(' '), QChar(0x7f)))
                      .arg(lifetimeSec);
    if (!comment.isEmpty()) {
        cmd += QStringLiteral(" comment=") + QString(comment).replace(QLatin1Char(' '), QChar(0x7f));
    }
    cmd += QStringLiteral(" color=") + color;
    m_dxQueue.append(cmd);
    // One cluster and one set of feeds for both radios (413 a).
    if (!m_first && m_peer && m_peer->m_connected) {
        m_peer->m_dxQueue.append(cmd);
    }
    return true;
}

// The call tuned to, for the Log tab, with the activator's park when a park
// program has spotted them (roadmap 109): from the spot itself (a POTA or
// WWFF spot's comment starts with its reference), else from the programs'
// latest spots by call, so a cluster spot of a park activator gives it too.
namespace {
// One word of a spot as the digital mode this app runs, or "" (roadmap 137;
// the user, build 203's preview: "Tarkista myös rtty, pskxx"): BPSK31 and
// PSK alone are PSK31, BPSK63 PSK63, RTTY45 / RTTY50 / RTTY75 RTTY; PSK125,
// QPSK31 and the like keep their names (not decoded here).
QString digitalSpotMode(const QString& word)
{
    const QString w = word.trimmed().toUpper();
    if (w == QLatin1String("FT8") || w == QLatin1String("FT4") || w == QLatin1String("RTTY")) {
        return w;
    }
    static const QRegularExpression rttyRe(QStringLiteral("^RTTY\\d{2,3}$"));
    if (rttyRe.match(w).hasMatch()) {
        return QStringLiteral("RTTY");
    }
    static const QRegularExpression pskRe(QStringLiteral("^(B?PSK|QPSK)(\\d{2,4})?$"));
    if (const auto m = pskRe.match(w); m.hasMatch()) {
        const QString rate = m.captured(2);
        if (m.captured(1) == QLatin1String("QPSK")) {
            return QStringLiteral("QPSK") + (rate.isEmpty() ? QStringLiteral("31") : rate);
        }
        if (rate.isEmpty() || rate == QLatin1String("31")) {
            return QStringLiteral("PSK31");
        }
        return QStringLiteral("PSK") + rate;
    }
    return {};
}
} // namespace

// The mode a spot names: its mode field, else a digital mode named anywhere
// in its comment (the resolver reads only the first and last word, so "CQ
// RTTY test" or "TNX FT8 QSO" named none and the tune went by the band plan
// to a zero beat in DIGU), else the resolver's word (CW, SSB, ...).
QString MobileEngine::spotNamedMode(const SpotData& spot)
{
    if (const QString mode = digitalSpotMode(spot.mode); !mode.isEmpty()) {
        return mode;
    }
    if (!spot.mode.trimmed().isEmpty()) {
        return spot.mode.trimmed().toUpper();
    }
    static const QRegularExpression splitRe(QStringLiteral("[\\s,;:/()]+"));
    for (const QString& word : spot.comment.split(splitRe, Qt::SkipEmptyParts)) {
        if (const QString mode = digitalSpotMode(word); !mode.isEmpty()) {
            return mode;
        }
    }
    return SpotModeResolver::extractSpotModeFromComment(spot.comment);
}

void MobileEngine::noteSpotCall(const SpotData& spot)
{
    if (spotIsOwnCall(spot.callsign)) {
        return;   // issue 56: the Log tab keeps the station it has
    }
    static const QRegularExpression refRe(QStringLiteral("^[A-Z0-9]{1,6}-[0-9]{4,5}$"));
    QString sig;
    QString ref;
    const QString first = spot.comment.section(QLatin1Char(' '), 0, 0).toUpper();
    if ((spot.source == QLatin1String("POTA") || spot.source == QLatin1String("WWFF")) && refRe.match(first).hasMatch()) {
        sig = spot.source;
        ref = first;
    } else {
        const auto park = m_parkSpots.constFind(spot.callsign.trimmed().toUpper());
        if (park != m_parkSpots.constEnd() && park->untilMs > QDateTime::currentMSecsSinceEpoch()) {
            sig = park->sig;
            ref = park->ref;
        }
    }
    if (m_lastSpotCall != spot.callsign || m_lastSpotSig != sig || m_lastSpotRef != ref) {
        m_lastSpotCall = spot.callsign;
        m_lastSpotSig = sig;
        m_lastSpotRef = ref;
        if (!sig.isEmpty()) {
            qCInfo(lcMobile).noquote() << "spot:" << spot.callsign << "is at" << sig << ref;
        }
        emit lastSpotCallChanged();
    }
}

void MobileEngine::tuneToSpot(int index)
{
    RadioModel& rm = m_session.radioModel();
    const auto it = rm.spotModel().spots().constFind(index);
    if (!m_connected || !m_slice || it == rm.spotModel().spots().constEnd()) {
        return;
    }
    const SpotData spot = it.value();
    if (m_pan && index >= 0) {
        rm.sendCommand(QStringLiteral("spot trigger %1 pan=%2").arg(index).arg(m_pan->panId()));
    }
    tuneToSpotData(spot);
    offerRotator(spot.callsign);   // roadmap 184: only an offer
}

// HF and 6 m every FLEX has, 4 m and 2 m some models, the rest a transverter
// (Radio Setup › XVTR) through the radio's own range, moved by its offset.
bool MobileEngine::radioReaches(double mhz) const
{
    const RadioModel& rm = m_session.radioModel();
    if (mhz <= 54.0 || !m_connected || !rm.usesFlexCommandPlane()) {
        return true;
    }
    for (const XvtrPolicy::Transverter& x : transvertersOf(rm)) {
        const double offset = x.rfFreqMhz - x.ifFreqMhz;
        if (x.isValid && mhz >= offset && mhz <= offset + 54.0) {
            return true;
        }
    }
    const ModelCapabilities caps = rm.capabilities();
    return (caps.has4Meters && mhz <= 72.0) || (caps.has2Meters && mhz >= 135.0 && mhz <= 165.0);
}

// Roadmap 584 (found from Manoj Ramawarrier VU2CPL's issue 37): a spot tapped
// that the slice cannot go to. The slice stayed where it was and its answer
// (CW memory M2, the Answer macro) went out there.
bool MobileEngine::spotTuneRefused(const SpotData& spot, double mhz, double slackMhz)
{
    const QString call = spot.callsign.trimmed().toUpper();
    if (!radioReaches(mhz)) {
        setLastError(tr("%1 not tuned: this radio does not reach %2 MHz, and no transverter covers it.")
                         .arg(call, QString::number(spot.rxFreqMhz, 'f', 3)));
    } else if (m_slice->isLocked() && std::abs(m_slice->frequency() - mhz) > slackMhz) {
        setLastError(tr("%1 not tuned: slice %2 is locked.").arg(call, m_slice->letter()));
    } else {
        return false;
    }
    qCInfo(lcMobile).noquote() << "tune to spot" << call << spot.rxFreqMhz << "refused, nothing sent:" << lastError();
    return true;
}

// A spot of the radio's list, or the one a link names (roadmap 559).
void MobileEngine::tuneToSpotData(const SpotData& spot)
{
    if (!m_connected || !m_slice) {
        return;
    }
    // Issue 56: a spot of the own call only tunes, whatever a tap on a spot
    // does. Before the refusal below: a tap the slice cannot follow ends an
    // earlier tap's answer too.
    const bool own = spotIsOwnCall(spot.callsign);
    if (own) {
        cancelSpotAnswer();
    }
    QString mode = m_slice->mode();
    QString named = spotNamedMode(spot);
    // Roadmap 586 (TnxQSO, GitHub issue 38): a spot that names no mode on an
    // FT8 / FT4 frequency is one of theirs, as the alerts and the filter
    // tell it (by the band's part 7.074 went to LSB, 10.136 to CW). A guess
    // only tunes and marks: nothing is called on it.
    const bool guessed = named.isEmpty() && !modeByDigitalFrequency(spot.rxFreqMhz).isEmpty();
    if (guessed) {
        named = modeByDigitalFrequency(spot.rxFreqMhz);
    }
    // A PSK spot (its signal's own frequency, as RBN and the cluster give
    // it) to the Digi tab's PSK in DIGU, the slice so the signal sounds at
    // the carrier set (1000 Hz unless moved), the decoder then onto the
    // signal the display shows near it (a spot is often 50-100 Hz off).
    // A link that names a mode means it, whatever a tapped spot does.
    const bool autoMode = m_linkTuning
        || AppSettings::instance().value(QStringLiteral("SpotAutoSwitchMode"), QStringLiteral("True")).toString()
               == QLatin1String("True");
    const bool opensTab = m_spotTuneOpensTab;
    m_spotTuneOpensTab = false;
    // An FT8 / FT4 spot (roadmap 137) the FTx way: the slice on the band's
    // FT8 / FT4 frequency in DIGU, FTx in the spot's protocol and decoding,
    // the station's call marked, so its CQ shows in the FTx list to answer
    // with a tap (the TX Hz kept, as answering a decode keeps it). Its own
    // frequency (dial + audio) in DIGU heard nothing FTx could work.
    // And the station is called (roadmap 224): the tap tuned and marked it
    // only, and the user tapped VK9XY's spot twenty times waiting for a call
    // to start; a weak station seldom gives a row to tap.
    QString ftProto;
    const double ftDial = autoMode && m_ft8 ? ftxDialForSpot(spot.rxFreqMhz, named, &ftProto) : 0.0;
    // Where the slice goes for this spot, as below.
    const QString rttyBy = named == QLatin1String("RTTY") ? rttyVia() : QString();
    double dial = spot.rxFreqMhz;
    if (ftDial > 0.0) {
        dial = ftDial;
    } else if ((named == QLatin1String("PSK31") || named == QLatin1String("PSK63")) && (autoMode || pskActive())) {
        dial -= psk().value(QStringLiteral("carrierHz")).toDouble() / 1e6;
    } else if (autoMode && (named.startsWith(QLatin1String("PSK")) || named.startsWith(QLatin1String("QPSK")))) {
        dial -= 0.001;
    } else if (rttyBy == QLatin1String("DIGL") || rttyBy == QLatin1String("DIGU")) {
        dial = rttyDialFor(rttyBy, dial);
    }
    if (spotTuneRefused(spot, dial, named == QLatin1String("CW") || ftDial > 0.0 ? 0.0002 : 0.0005)) {
        return;
    }
    if (ftDial > 0.0) {
        noteSpotCall(spot);
        // digiTune hands the call on at its end, which comes later when the
        // slice first moves to a panadapter of its own on another band.
        // Roadmap 330 (Kent Winrich K9EZ): with Setup › Spots › A tap on a
        // spot on Tune, an FT8 / FT4 spot only tunes and marks the station
        // too, as a CW, RTTY or PSK one does; its CQ row is there to tap.
        if (spotTapAnswers() && !guessed && !own) {
            m_digiSpotCall = spot.callsign.trimmed().toUpper();
            m_digiSpotCallMs = QDateTime::currentMSecsSinceEpoch();
        } else {
            m_digiSpotCall.clear();
            qCInfo(lcMobile).noquote() << "tune to" << ftProto << "spot" << spot.callsign
                                       << (own ? ": the own call, only tuned"
                                           : guessed ? ": the mode by its frequency, the station not called"
                                                   : ": a tap tunes only (Setup › Spots), the station not called");
        }
        setDigiProtocol(ftProto);
        digiTune(ftDial);
        const int audioHz = qRound((spot.rxFreqMhz - ftDial) * 1e6);
        // The green RX mark on the station's audio frequency (WSJT-X's Rx
        // frequency, as a tap on its decode sets it): FT8's dial is the
        // bottom of the audio window, the station that far above it (the
        // user, build 203's preview, VK9XY on 30 m at 10.136 + 2417 Hz:
        // "kuuntelu ei virittynyt juuri sille rx kohdalle millä asema
        // lähetti"). Not while a QSO is on (its station keeps the mark).
        if (audioHz >= 100 && audioHz <= 3200 && m_digiDx.isEmpty()) {
            m_digiRxHz = audioHz;
            emit digiChanged();
        }
        qCInfo(lcMobile).noquote() << "tune to" << ftProto << "spot" << spot.callsign << spot.rxFreqMhz << "MHz: dial"
                                   << QString::number(ftDial, 'f', 4) << "audio" << audioHz << "Hz, RX mark"
                                   << (m_digiRxHz == audioHz ? "on it" : "kept on the QSO's station");
        emit controlsSectionRequested(QStringLiteral("Digi"), opensTab);
        return;
    }
    // A PSK this app does not decode (PSK125, QPSK31, ...): DIGU with the
    // signal at 1000 Hz, seen in the waterfall and heard, the Digi tab left
    // as it is.
    if (autoMode && (named.startsWith(QLatin1String("PSK")) || named.startsWith(QLatin1String("QPSK")))
        && named != QLatin1String("PSK31") && named != QLatin1String("PSK63")) {
        if (m_slice->mode() != QLatin1String("DIGU") && m_slice->modeList().contains(QStringLiteral("DIGU"))) {
            m_slice->setMode(QStringLiteral("DIGU"));
        }
        noteSpotCall(spot);
        tuneTo(spot.rxFreqMhz - 0.001);
        centreWhenSettled();
        qCInfo(lcMobile).noquote() << "tune to" << named << "spot" << spot.callsign << spot.rxFreqMhz
                                   << "MHz: DIGU, the signal at 1000 Hz (" + named + " is not decoded here)";
        return;
    }
    const bool pskSpot = named == QLatin1String("PSK31") || named == QLatin1String("PSK63");
    if (pskSpot && (pskActive() || autoMode)) {
        setTextMode(named == QLatin1String("PSK63") ? QStringLiteral("PSK63") : QStringLiteral("PSK31"));
        const double carrier = psk().value(QStringLiteral("carrierHz")).toDouble();
        setPsk(QStringLiteral("carrier"), carrier);
        qCInfo(lcMobile) << "tune to PSK spot" << spot.callsign << spot.rxFreqMhz << "carrier" << carrier << "Hz";
        noteSpotCall(spot);
        tuneTo(spot.rxFreqMhz - carrier / 1e6);
        centreWhenSettled();
        const double spotMhz = spot.rxFreqMhz;
        QTimer::singleShot(2500, this, [this, spotMhz] {
            if (pskActive()) {
                emit pskCentreRequested(spotMhz, 150.0);
            }
        });
        emit controlsSectionRequested(QStringLiteral("RTTY"), opensTab);
        answerSpot(spot.callsign, false, 3500, dial);
        return;
    }
    // RTTY received in DIGL / DIGU (chosen on the RTTY tab) stays there for an
    // RTTY spot: the slice tunes so the spot's mark lands on the mark tone.
    const QString via = rttyVia();
    const bool rttyOnDigital = named == QLatin1String("RTTY") && (via == QLatin1String("DIGL") || via == QLatin1String("DIGU"));
    if (!rttyOnDigital && autoMode) {
        QString spotMode = SpotModeResolver::resolveSpotRadioMode(spot.mode, spot.comment, spot.rxFreqMhz);
        // An RTTY spot to the radio's RTTY mode, which this app decodes (the
        // desktop's resolver gives DIGL, for an RTTY program beside it).
        if (named == QLatin1String("RTTY")) {
            spotMode = QStringLiteral("RTTY");
        }
        if (!spotMode.isEmpty() && spotMode != m_slice->mode() && m_slice->modeList().contains(spotMode)) {
            m_slice->setMode(spotMode);
            mode = spotMode;
        }
    }
    qCInfo(lcMobile) << "tune to spot" << spot.callsign << spot.rxFreqMhz;
    noteSpotCall(spot);
    if (rttyOnDigital) {
        tuneToRtty(spot.rxFreqMhz, true);
    } else {
        tuneTo(spot.rxFreqMhz);
    }
    centreWhenSettled();
    // In RTTY (or on the way to it), a spot gives the signal's mark or its
    // centre: onto the mark the display shows near it.
    if (mode == QLatin1String("RTTY") || rttyOnDigital) {
        m_rttySpotMhz = spot.rxFreqMhz;
        m_rttySpotTries = 8;
        emit rttyAutotuneRequested(spot.rxFreqMhz, 150.0, false);
        emit controlsSectionRequested(QStringLiteral("RTTY"), opensTab);
        answerSpot(spot.callsign, false, 2500, dial);
    } else if (mode == QLatin1String("CW")) {
        emit controlsSectionRequested(QStringLiteral("CW"), opensTab);
        answerSpot(spot.callsign, true, 1000, dial);
    }
}

// Roadmap 225 (the user: a tap on a spot or a call in the waterfall starts
// the macro, in CW, RTTY, PSK as FT8 calls since 224): the spot's call
// becomes the one worked ({HIS}, the Log tab's Call), and once the slice is
// on the station its answer goes out: CW memory M2 (by default your own
// call, the answer to a CQ), in RTTY and PSK the Digi tab's Answer macro
// (F2 unless renamed). The transmit lock (SB) holds it: then the tap only
// tunes and sets the call. A later tap, or another call picked meanwhile,
// takes its place. The own call is never answered (issue 56).
void MobileEngine::answerSpot(const QString& call, bool cw, int delayMs, double dialMhz)
{
    const QString c = call.trimmed().toUpper();
    if (c.isEmpty()) {
        return;
    }
    if (spotIsOwnCall(c)) {
        qCInfo(lcMobile).noquote() << "spot answer:" << c << "is the own call, only tuned";
        return;
    }
    setWorkedCall(c);
    const int seq = ++m_spotAnswerSeq;
    // Roadmap 252: the tap only tunes (and sets the call) unless Setup ›
    // Spots says it answers.
    if (!spotTapAnswers()) {
        qCInfo(lcMobile).noquote() << "spot answer:" << c << "is the call worked; a tap tunes only (Setup › Spots)";
        return;
    }
    if ((txLocked() && !m_txBlocked) || !txElsewhere().isEmpty()) {
        qCInfo(lcMobile).noquote() << "spot answer:" << c << "is the call worked; transmit locked (SB) or on the other radio, nothing sent";
        return;
    }
    QTimer::singleShot(delayMs, this, [this, seq, cw, c, dialMhz] {
        if (seq != m_spotAnswerSeq || !m_connected || m_workedCall != c || (txLocked() && !m_txBlocked)
            || !txElsewhere().isEmpty()) {
            return;
        }
        // Roadmap 584: only where the station is. The radio refuses a tune it
        // cannot make and gives the slice's own frequency back; a dial moved
        // off meanwhile is no answer either. (2 kHz: the RTTY and PSK tunes
        // go on to the signal the display shows near the spot.)
        if (!m_slice || std::abs(m_slice->frequency() - dialMhz) > 0.002) {
            qCInfo(lcMobile).noquote() << "spot answer:" << c << "not sent, the slice is on"
                                       << (m_slice ? QString::number(m_slice->frequency(), 'f', 6) : QString()) << "and not on"
                                       << QString::number(dialMhz, 'f', 6);
            setLastError(tr("%1 not answered: the slice is not on its frequency.").arg(c));
            return;
        }
        if (cw) {
            if (!cwMode()) {
                return;
            }
            qCInfo(lcMobile).noquote() << "spot answer:" << c << "- CW memory M2";
            sendCwMemory(1);
            return;
        }
        if (!textModeActive()) {
            return;
        }
        const QVariantList macros = textMacros();
        int index = 1;
        for (int i = 0; i < macros.size(); ++i) {
            if (macros.at(i).toMap().value(QStringLiteral("label")).toString().compare(QLatin1String("Answer"), Qt::CaseInsensitive) == 0) {
                index = i;
                break;
            }
        }
        qCInfo(lcMobile).noquote() << "spot answer:" << c << "- the" << macros.value(index).toMap().value(QStringLiteral("label")).toString()
                                   << "macro (F" + QString::number(index + 1) + ")";
        sendTextMacro(index);
    });
}

void MobileEngine::cancelSpotAnswer()
{
    ++m_spotAnswerSeq;
    m_digiSpotCall.clear();
}

// Roadmap 138: every session's end in the log with its cause. Asked for (the
// operator's Disconnect, the app's own reconnect after a network change, the
// app closing): who asked. Not asked: the link's last error if one came in
// the last seconds, else the radio (or the way to it) closed the link; that
// one is also shown on the connect page.
void MobileEngine::noteSessionEnd()
{
    QString cause;
    bool asked = false;
    if (!m_disconnectWhy.isEmpty()) {
        cause = m_disconnectWhy;
        asked = true;
    } else if (!m_lastLinkError.isEmpty() && m_lastLinkErrorAge.isValid() && m_lastLinkErrorAge.elapsed() < 20000) {
        cause = m_lastLinkError;
    } else {
        cause = m_session.radioModel().isWan() ? QStringLiteral("the radio or SmartLink closed the connection")
                                               : QStringLiteral("the radio closed the connection");
    }
    qCInfo(lcMobile).noquote() << "disconnect:" << cause << (asked ? "(asked)" : "(not asked)")
                               << (m_session.radioModel().isWan() ? "over SmartLink" : "on the network")
                               << "app state" << int(QGuiApplication::applicationState());
    m_disconnectWhy.clear();
    m_lastLinkError.clear();
    const QString shown = asked ? QString() : cause;
    if (shown != m_disconnectCause) {
        m_disconnectCause = shown;
        emit disconnectCauseChanged();
    }
}

QString MobileEngine::textSize() const
{
    const QString v = AppSettings::instance().value(QStringLiteral("MobileTextSize"), QStringLiteral("system")).toString();
    return (v == QLatin1String("100") || v == QLatin1String("115") || v == QLatin1String("130")) ? v : QStringLiteral("system");
}

void MobileEngine::setTextSize(const QString& size)
{
    if (size == textSize()) return;
    AppSettings::instance().setValue(QStringLiteral("MobileTextSize"), size);
    AppSettings::instance().save();
    qCInfo(lcMobile) << "text size" << size << "scale" << textScale();
    emit textScaleChanged();
}

double MobileEngine::textScale() const
{
    const QString size = textSize();
    const double v = size == QLatin1String("system") ? m_systemTextScale : size.toDouble() / 100.0;
    return std::clamp(v, 0.88, 1.35);
}

QString MobileEngine::buttonStyle() const
{
    const QString style = AppSettings::instance().value(QStringLiteral("MobileButtonStyle"), QStringLiteral("lit")).toString();
    return (style == QLatin1String("light") || style == QLatin1String("classic")) ? style : QStringLiteral("lit");
}

void MobileEngine::setButtonStyle(const QString& style)
{
    if (style != buttonStyle()) {
        AppSettings::instance().setValue(QStringLiteral("MobileButtonStyle"), style);
        AppSettings::instance().save();
        emit buttonStyleChanged();
    }
}

QString MobileEngine::theme() const
{
    const QString v = AppSettings::instance().value(QStringLiteral("MobileTheme")).toString();
    return v == QLatin1String("light") || v == QLatin1String("auto") ? v : QStringLiteral("dark");
}

void MobileEngine::setTestSystemScheme(int scheme)
{
    m_testSystemScheme = scheme;
    if (theme() == QLatin1String("auto")) {
        emit themeChanged();
    }
}

// The page light: Light, or Auto with the device in its light appearance
// (roadmap 125). In Auto the app asks for no scheme, so Qt reports the
// system's.
bool MobileEngine::lightTheme() const
{
    const QString t = theme();
    if (t == QLatin1String("auto")) {
        // The render tool's stand-in for the device's appearance (a desktop
        // without a platform theme reports none).
        if (m_testSystemScheme != 0) {
            return m_testSystemScheme == 1;
        }
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light;
    }
    return t == QLatin1String("light");
}

void MobileEngine::setTheme(const QString& theme)
{
    const QString value = theme == QLatin1String("light") || theme == QLatin1String("auto") ? theme : QStringLiteral("dark");
    if (value != this->theme()) {
        AppSettings::instance().setValue(QStringLiteral("MobileTheme"), value);
        AppSettings::instance().save();
        qCInfo(lcMobile).noquote() << "theme" << value;
        applyColorScheme();
        emit themeChanged();
    }
}

bool MobileEngine::realLook() const
{
    return AppSettings::instance().value(QStringLiteral("MobileRealLook"), QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setRealLook(bool on)
{
    if (on != realLook()) {
        AppSettings::instance().setValue(QStringLiteral("MobileRealLook"), on ? QStringLiteral("True") : QStringLiteral("False"));
        AppSettings::instance().save();
        qCInfo(lcMobile).noquote() << "look" << (on ? "real" : "simple");
        emit realLookChanged();
    }
}

// The system's own parts for the theme: the status bar's clock and battery
// and the controls' unset palette roles. Light asks for the light scheme
// (118), Dark for the dark one (124: before, Dark asked nothing, and with the
// device in its light appearance the status bar was dark on the dark page),
// Auto for none, so the device's own appearance rules (125).
void MobileEngine::applyColorScheme()
{
    const QString t = theme();
    QGuiApplication::styleHints()->setColorScheme(t == QLatin1String("light")  ? Qt::ColorScheme::Light
                                                  : t == QLatin1String("auto") ? Qt::ColorScheme::Unknown
                                                                               : Qt::ColorScheme::Dark);
}

namespace {
// Without a timeout of the radio's own (roadmap 601).
constexpr int kPttToggleLimitS = 180;
constexpr int kPttLimitWarnS = 30;
}

bool MobileEngine::pttToggle() const
{
    return AppSettings::instance().value(QStringLiteral("MobilePttToggle"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setPttToggle(bool on)
{
    if (on == pttToggle()) {
        return;
    }
    // Switching back to hold-to-talk never leaves a transmission latched.
    if (!on && m_pttLatched) {
        releasePtt(QStringLiteral("PTT mode changed to hold"));
    }
    AppSettings::instance().setValue(QStringLiteral("MobilePttToggle"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit pttToggleChanged();
}

void MobileEngine::togglePtt()
{
    if (!m_txHere && m_peer) {
        m_peer->togglePtt();
        return;
    }
    if (m_pttTail.isActive()) {
        if (!m_pttLatched) {
            // The last moment of an over that was not tapped on here (the
            // watch, a key): gone on with, it would have no time limit.
            releasePtt(m_pttTailReason);
            return;
        }
        m_pttTail.stop();
        qCInfo(lcMobile) << "PTT tapped again within the end of the over: on the air still";
        return;
    }
    if (m_pttHeld) {
        if (!startPttTail(QStringLiteral("toggled off"))) {
            releasePtt(QStringLiteral("toggled off"));
        }
        return;
    }
    // In standby a toggle press has no release to end a hold, so it would
    // arm by itself a second later: refused (the PTT button arms when held).
    if (txLockRefuses("PTT (tap on / off)")) {
        return;
    }
    setPtt(true);
    if (!m_pttHeld) {
        return;
    }
    m_pttLatched = true;
    // Member functions: Qt::UniqueConnection refuses a lambda, and the limit
    // was never connected (a tester's log warned at every tap).
    connect(&m_pttToggleLimit, &QTimer::timeout, this, &MobileEngine::pttToggleLimitReached, Qt::UniqueConnection);
    connect(&m_pttToggleWarning, &QTimer::timeout, this, &MobileEngine::pttToggleLimitNear, Qt::UniqueConnection);
    m_pttToggleLimit.setSingleShot(true);
    m_pttToggleWarning.setSingleShot(true);
    // The radio's own timeout ends the transmission itself; this timer comes
    // a little after it, should the radio's word of it be lost.
    const int limit = pttLimitS();
    m_pttToggleLimitRunsS = limit;
    m_pttToggleLimit.start((limit + (pttLimitFromRadio() ? 2 : 0)) * 1000);
    if (limit >= 2 * kPttLimitWarnS) {
        m_pttToggleWarning.start((limit - kPttLimitWarnS) * 1000);
    }
    emit pttToggleChanged();
}

int MobileEngine::pttLimitS() const
{
    const int radio = m_session.radioModel().transmitModel().interlockTimeout() / 1000;
    return radio > 0 ? radio : kPttToggleLimitS;
}

bool MobileEngine::pttLimitFromRadio() const
{
    return m_session.radioModel().transmitModel().interlockTimeout() >= 1000;
}

void MobileEngine::pttToggleLimitNear()
{
    if (m_pttLatched) {
        setLastError(tr("PTT stops in %1 seconds.").arg(kPttLimitWarnS));
    }
}

// The radio's own Transmit timeout ended a transmission of this app. Nothing
// told of it: the radio was back in receive, and PTT still looked pressed.
void MobileEngine::radioTimedOut()
{
    const int s = m_session.radioModel().transmitModel().interlockTimeout() / 1000;
    qCInfo(lcMobile) << "the radio's transmit timeout ended the transmission," << s << "s";
    if (m_pttHeld) {
        releasePtt(QStringLiteral("the radio's transmit timeout"));
    }
    setLastError(tr("The radio's Transmit timeout (%1 s, Setup › Transmit) ended the transmission.").arg(s));
}

void MobileEngine::pttToggleLimitReached()
{
    if (m_pttLatched) {
        const int s = m_pttToggleLimitRunsS;
        releasePtt(QStringLiteral("toggle time limit"));
        setLastError(s % 60 == 0 ? tr("Transmit stopped after %1 min (PTT in tap on/off mode).").arg(s / 60)
                                 : tr("Transmit stopped after %1 s (PTT in tap on/off mode).").arg(s));
    }
}

bool MobileEngine::txLock() const
{
    return AppSettings::instance().value(QStringLiteral("MobileTxLock"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setTxLock(bool on)
{
    if (on == txLock()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileTxLock"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    m_txArmedUntilMs = 0;
    m_txArmTick.stop();
    m_txArmHold.stop();
    qCInfo(lcMobile) << "transmit lock" << (on ? "on: standby until armed" : "off");
    emit txLockChanged();
}

bool MobileEngine::txLocked() const
{
    if (m_txBlocked) {
        return true;
    }
    if (!txLock()) {
        return txArmAtStart() && !m_txStartArmed;
    }
    return m_txArmedUntilMs == 0;
}

bool MobileEngine::txArmAtStart() const
{
    return AppSettings::instance().value(QStringLiteral("MobileTxArmAtStart"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setTxArmAtStart(bool on)
{
    if (on == txArmAtStart()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileTxArmAtStart"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    // Turned on now, it takes effect at the next start: the operator who
    // just chose it knows the app is ready to transmit.
    m_txStartArmed = on;
    qCInfo(lcMobile) << "transmit: arm once after start" << (on ? "on" : "off");
    emit txLockChanged();
}

int MobileEngine::txArmedSeconds() const
{
    if (!txLock() || m_txArmedUntilMs == 0) {
        return 0;
    }
    return int(std::max<qint64>(0, (m_txArmedUntilMs - QDateTime::currentMSecsSinceEpoch() + 999) / 1000));
}

void MobileEngine::armTransmit()
{
    m_txArmHold.stop();
    if (m_txBlocked) {
        // A developer-link test plan: its taps and holds arm nothing.
        qCInfo(lcMobile) << "transmit blocked: arming refused (developer link test)";
        return;
    }
    if (!txLock()) {
        // Arm once after start: armed for the rest of this run.
        if (txArmAtStart() && !m_txStartArmed) {
            m_txStartArmed = true;
            mobile::haptic(mobile::Haptic::Press);
            qCInfo(lcMobile) << "transmit: armed for this run";
            emit txLockChanged();
        }
        return;
    }
    const bool was = m_txArmedUntilMs != 0;
    m_txArmedUntilMs = QDateTime::currentMSecsSinceEpoch() + kTxArmMs;
    if (!m_txArmTick.isActive()) {
        m_txArmTick.setInterval(1000);
        // A member function: Qt::UniqueConnection refuses a lambda, and the
        // countdown was never connected, so OA stayed at 5:00 and never
        // went back to SB (Larry Averbeck, beta 62).
        connect(&m_txArmTick, &QTimer::timeout, this, &MobileEngine::txArmTick, Qt::UniqueConnection);
        m_txArmTick.start();
    }
    if (!was) {
        mobile::haptic(mobile::Haptic::Press);
        qCInfo(lcMobile) << "transmit lock: armed for five minutes after the last transmission";
    }
    emit txLockChanged();
}

// Each second while armed: the countdown, kept full while transmitting;
// at its end, standby again.
void MobileEngine::txArmTick()
{
    if (m_txArmedUntilMs == 0) {
        m_txArmTick.stop();
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (transmitting() || tuning() || m_cwKeyHeld || m_cwPaddleHeld || m_pttHeld) {
        m_txArmedUntilMs = now + kTxArmMs;
    } else if (now >= m_txArmedUntilMs) {
        m_txArmedUntilMs = 0;
        m_txArmTick.stop();
        qCInfo(lcMobile) << "transmit lock: standby again, five minutes without transmitting";
    }
    emit txLockChanged();
}

void MobileEngine::armHold(bool down)
{
    if (!down) {
        m_txArmHold.stop();
        return;
    }
    if (!txLocked() || m_txArmHold.isActive() || m_txBlocked) {
        return;
    }
    m_txArmHold.setSingleShot(true);
    m_txArmHold.setInterval(kTxArmHoldMs);
    connect(&m_txArmHold, &QTimer::timeout, this, &MobileEngine::armTransmit, Qt::UniqueConnection);
    m_txArmHold.start();
    setLastError(tr("Transmit is locked (SB): keep holding for a second to unlock it."));
}

void MobileEngine::standbyTransmit()
{
    if (m_txArmedUntilMs == 0) {
        return;
    }
    m_txArmedUntilMs = 0;
    m_txArmTick.stop();
    qCInfo(lcMobile) << "transmit lock: standby (by hand)";
    emit txLockChanged();
}

void MobileEngine::setTransmitBlocked(bool on)
{
    if (on == m_txBlocked) {
        return;
    }
    if (on) {
        // Whatever was keyed ends first.
        stopTransmit(QStringLiteral("transmit blocked (developer link test)"));
    }
    m_txBlocked = on;
    qCInfo(lcMobile) << "transmit" << (on ? "blocked (developer link test)" : "block lifted");
    emit txLockChanged();
}

// A transmission refused in standby, with the way to arm in the notice.
bool MobileEngine::txLockRefuses(const char* what)
{
    if (m_txBlocked) {
        qCInfo(lcMobile) << "transmit blocked: refused" << what << "(developer link test)";
        return true;
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        qCInfo(lcMobile) << "two radios: refused" << what << "(TX is on the other radio)";
        setLastError(other);
        return true;
    }
    if (!txLocked()) {
        return false;
    }
    qCInfo(lcMobile) << "transmit lock: refused" << what << "in standby";
    setLastError(tr("Transmit is locked (SB): hold PTT, KEY, TUNE or CQ for a second to unlock it."));
    return true;
}

bool MobileEngine::locked() const
{
    return m_slice && m_slice->isLocked();
}

void MobileEngine::setLocked(bool on)
{
    if (m_slice && m_slice->isLocked() != on) {
        m_slice->setLocked(on);
    }
}

bool MobileEngine::recordOn() const
{
    return m_slice && m_slice->recordOn();
}

bool MobileEngine::playOn() const
{
    return m_slice && m_slice->playOn();
}

bool MobileEngine::playAvailable() const
{
    return m_slice && m_slice->playEnabled();
}

// The radio records the slice's receive audio and plays it back; played
// while the slice transmits, the recording goes on the air (SmartSDR's
// quick record). One or the other: recording stops playback and the other
// way round, as the radio does.
void MobileEngine::toggleRecord()
{
    if (!m_slice) {
        return;
    }
    const bool on = !m_slice->recordOn();
    if (on && m_slice->playOn()) {
        m_slice->setPlayOn(false);
    }
    m_slice->setRecordOn(on);
    qCInfo(lcMobile) << "slice record" << (on ? "on" : "off");
    // Roadmap 509: a copy on this device while the radio records.
    if (on) {
        rxRecStart();
    } else {
        rxRecStop(QStringLiteral("the dot"));
    }
}

void MobileEngine::togglePlay()
{
    // A tap on PLAY ends TX Playback (AetherSDR's PLAY stops it too).
    if (m_txPlaybackOn) {
        stopTxPlayback(QStringLiteral("PLAY"));
        return;
    }
    if (!m_slice || (!m_slice->playEnabled() && !m_slice->playOn())) {
        return;
    }
    const bool on = !m_slice->playOn();
    if (on && m_slice->recordOn()) {
        m_slice->setRecordOn(false);
    }
    m_slice->setPlayOn(on);
    qCInfo(lcMobile) << "slice play" << (on ? "on" : "off");
}

// Roadmap 454: TX Playback, as AetherSDR's (the user, 2026-12-20: "Kuinka se
// toimii smartsdr ja aether, noudatetaan samaa"). SmartSDR sends the radio's
// quick recording when PLAY runs while MOX is on (measured: PTT and PLAY,
// either order, 0.9-1.2 W at 2 W with a recording of the band); AetherSDR's
// TX Playback keys for the playback, keeps the microphone off the air and
// releases at the end or when chosen again. Here: the slice made TX, PTT,
// the microphone silent, PLAY; the radio's play=0 at the recording's end
// unkeys, as PLAY, PTT or a limit of two minutes and a half do.
void MobileEngine::toggleTxPlayback()
{
    if (m_txPlaybackOn) {
        stopTxPlayback(QStringLiteral("chosen again"));
        return;
    }
    const auto refuse = [this](const QString& why) {
        qCInfo(lcMobile).noquote() << "TX Playback refused:" << why;
        setLastError(why);
    };
    if (!m_connected || !m_slice) {
        return refuse(tr("Not connected to a radio."));
    }
    if (!m_slice->playEnabled()) {
        return refuse(tr("TX Playback: nothing recorded yet (the dot beside PLAY records)."));
    }
    if (!transmitAvailable()) {
        return refuse(transmitUnavailableReason());
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return refuse(other);
    }
    if (txLocked()) {
        return refuse(tr("Transmit is locked (SB): hold PTT for a second to unlock it."));
    }
    if (m_pttHeld || m_textTransmitting || m_digiTransmitting || m_voiceState != QLatin1String("idle")) {
        return refuse(tr("TX Playback waits until the transmission going on ends."));
    }
    if (m_slice->recordOn()) {
        m_slice->setRecordOn(false);
    }
    if (m_slice->playOn()) {
        m_slice->setPlayOn(false);
    }
    if (!m_slice->isTxSlice()) {
        m_slice->setTxSlice(true);
    }
    essbStopAll(QStringLiteral("TX Playback"));
    m_audio->setTxMicSilenced(true);
    m_macroKeying = true;  // its own PTT ends no repeat and no playback
    m_txPlaybackOn = true;
    setPtt(true, QStringLiteral("TX Playback"));
    m_macroKeying = false;
    if (!m_pttHeld) {
        m_txPlaybackOn = false;
        m_audio->setTxMicSilenced(false);
        emit recordPlayChanged();
        return refuse(tr("Transmit refused."));
    }
    m_slice->setPlayOn(true);
    if (!m_txPlaybackLimit.isActive()) {
        m_txPlaybackLimit.setSingleShot(true);
        connect(&m_txPlaybackLimit, &QTimer::timeout, this, [this] { stopTxPlayback(QStringLiteral("the limit")); },
                Qt::UniqueConnection);
    }
    m_txPlaybackLimit.start(150000);
    qCInfo(lcMobile) << "TX Playback: slice" << m_slice->letter() << "keyed, the radio's recording playing";
    emit recordPlayChanged();
}

void MobileEngine::stopTxPlayback(const QString& why)
{
    if (!m_txPlaybackOn) {
        return;
    }
    // releasePtt ends it all (the playback, the silence, the limit).
    releasePtt(QStringLiteral("TX Playback (%1)").arg(why));
    if (m_txPlaybackOn) {  // not keyed after all
        m_txPlaybackOn = false;
        m_txPlaybackLimit.stop();
        m_audio->setTxMicSilenced(false);
        emit recordPlayChanged();
    }
}

QStringList MobileEngine::pinnedSections() const
{
    return AppSettings::instance().value(QStringLiteral("MobilePinnedSections"), QStringLiteral("DSP"))
        .toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
}

void MobileEngine::setPinnedSections(const QStringList& sections)
{
    if (sections == pinnedSections()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobilePinnedSections"), sections.join(QLatin1Char(',')));
    AppSettings::instance().save();
    emit displayLevelsChanged();
}

int MobileEngine::displayInt(const char* key, int fallback) const
{
    bool ok = false;
    const int v = AppSettings::instance().value(QLatin1String(key), QString::number(fallback)).toString().toInt(&ok);
    return ok ? v : fallback;
}

bool MobileEngine::distanceMiles() const
{
    // The region's own unit until chosen (QLocale's ImperialUS / UK systems).
    return displayInt("MobileDistanceMiles", QLocale::system().measurementSystem() == QLocale::MetricSystem ? 0 : 1) != 0;
}

void MobileEngine::setDisplayInt(const char* key, int value)
{
    if (displayInt(key, value + 1) == value) {
        return;
    }
    AppSettings::instance().setValue(QLatin1String(key), QString::number(value));
    AppSettings::instance().save();
    emit displayLevelsChanged();
}

bool MobileEngine::cwDecoderEnabled() const
{
    return AppSettings::instance().value(kCwDecoderKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setCwDecoderEnabled(bool on)
{
    AppSettings::instance().setValue(kCwDecoderKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    updateCwDecoder();
    emit cwDecoderChanged();
}

// Roadmap 328: the heard calls of CW and RTTY / PSK, from the last 800
// characters (a call counts once seen twice or after DE, and the newest three
// are shown), at most twice a second, signalled only when they change.
void MobileEngine::queueCallsRefresh()
{
    if (m_callsRefreshQueued) {
        return;
    }
    m_callsRefreshQueued = true;
    QTimer::singleShot(500, this, [this] {
        m_callsRefreshQueued = false;
        const QStringList cw = heardCallsIn(m_cwDecodedText.right(800));
        if (cw != m_cwCallsCache) {
            m_cwCallsCache = cw;
            emit cwCallsChanged();
        }
        const QStringList text = heardCallsIn(m_rttyDecodedText.right(800));
        if (text != m_textCallsCache) {
            m_textCallsCache = text;
            emit textCallsChanged();
        }
    });
}

// The calls a decoder's text holds (CW, RTTY), the newest first.
QStringList MobileEngine::heardCallsIn(const QString& text) const
{
    // What was received, not sent ([TX] lines are this station's own).
    QStringList words;
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        if (!line.startsWith(QLatin1String("[TX]"))) {
            words += line.toUpper().split(QRegularExpression(QStringLiteral("[^A-Z0-9/]+")), Qt::SkipEmptyParts);
        }
    }
    // A prefix, a digit, a suffix ending in a letter, a portable part either
    // side; 5NN, 599, TU and the like do not match. A decoding error rarely
    // makes the same call twice, and a call after DE is meant as one. The
    // suffix up to six: special-event calls (OE100OEVSV, calling CQ in RTTY
    // on 2026-11-02, was not offered with up to four).
    static const QRegularExpression call(
        QStringLiteral("^([A-Z0-9]{1,3}/)?[A-Z0-9]{1,3}[0-9][A-Z0-9]{0,5}[A-Z](/[A-Z0-9]{1,4})?$"));
    const QString my = m_session.radioModel().callsign().trimmed().toUpper();
    QHash<QString, int> seen;
    QHash<QString, int> last;
    QSet<QString> afterDe;
    for (int i = 0; i < words.size(); ++i) {
        const QString& w = words.at(i);
        if (w.size() < 3 || w.size() > 12 || w == my || !call.match(w).hasMatch()
            || (m_cty && !m_cty->entityForCallsign(w))) {
            continue;
        }
        ++seen[w];
        last[w] = i;
        if (i > 0 && words.at(i - 1) == QLatin1String("DE")) {
            afterDe.insert(w);
        }
    }
    QStringList out;
    for (auto it = last.cbegin(); it != last.cend(); ++it) {
        if (seen.value(it.key()) >= 2 || afterDe.contains(it.key())) {
            out << it.key();
        }
    }
    std::sort(out.begin(), out.end(), [&last](const QString& a, const QString& b) { return last.value(a) > last.value(b); });
    return out.mid(0, 3);
}

void MobileEngine::clearCwDecoded()
{
    m_cwDecodedText.clear();
    m_cwStrip.clear();
    m_cwStripStart = 0;
    emit cwDecoderChanged();
}

void MobileEngine::setCwKey(bool down, const QString& reason)
{
    if (down && !m_txHere && m_peer) {   // the key keys the radio with TX (413 a)
        m_peer->setCwKey(true, reason);
        return;
    }
    if (!down && !m_cwKeyHeld && !m_txHere && m_peer) {
        m_peer->setCwKey(false, reason);
        return;
    }
    if (!down) {
        armHold(false);
        if (m_cwKeyHeld) {
            m_cwKeyHeld = false;
            m_cwKeyInput.stop();
            qCInfo(lcMobile).noquote() << "CW key up:" << (reason.isEmpty() ? QStringLiteral("released") : reason);
            emit cwChanged();
            emit cwKeyDownChanged();
        }
        return;
    }
    cancelMacroRepeat(QStringLiteral("KEY"));
    if (m_cwKeyHeld || !cwKeyAvailable()) {
        return;
    }
    if (txLocked()) {
        armHold(true);
        return;
    }
    m_cwKeyInput = m_session.radioModel().localTxController()->capture(TxController::Activity::CwKey);
    m_cwKeyHeld = true;
    qCInfo(lcMobile) << "CW key down";
    if (!m_cwKeyInput.start()) {
        m_cwKeyHeld = false;
        m_cwKeyInput.stop();
        setLastError(tr("The radio did not accept the CW key."));
        return;
    }
    noteBreakInOff();
    emit cwChanged();
    emit cwKeyDownChanged();
}

void MobileEngine::tuneToCw(double mhz, bool onSignal)
{
    if (!m_slice || mhz <= 0.0) {
        return;
    }
    const double hz = static_cast<double>(std::llround(mhz * 1e6)) / 1e6;
    qCInfo(lcMobile).noquote() << QStringLiteral("cw autotune: slice %1 to %2 MHz (%3)")
                                      .arg(m_slice->letter())
                                      .arg(hz, 0, 'f', 6)
                                      .arg(onSignal ? QStringLiteral("the signal near the tap")
                                                    : QStringLiteral("no signal near, the tapped point"));
    tuneTo(hz);
}

void MobileEngine::cwAutotuneNow(double peakMhz)
{
    if (!m_slice || !cwMode()) {
        return;
    }
    if (peakMhz > 0.0) {
        qCInfo(lcMobile).noquote() << QStringLiteral("cw autotune now: the display's peak at %1 MHz")
                                          .arg(peakMhz, 0, 'f', 6);
        tuneToCw(peakMhz, true);
        return;
    }
    setLastError(tr("No CW signal heard near the slice: tune close to one (or tap beside it on the display), "
                    "then Autotune."));
}

bool MobileEngine::cwPaddles() const
{
    return AppSettings::instance().value(QStringLiteral("MobileCwPaddles"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setCwPaddles(bool on)
{
    if (on == cwPaddles()) {
        return;
    }
    releasePaddles();
    setCwKey(false, QStringLiteral("keying changed"));
    AppSettings::instance().setValue(QStringLiteral("MobileCwPaddles"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit cwChanged();
}

QString MobileEngine::cwKeyboardPaddles() const
{
    // Ctrl by default: what USB paddle adapters send, on any layout ([ and ]
    // need AltGr or Option on Finnish and German ones).
    const QString keys = AppSettings::instance().value(QStringLiteral("MobileCwKeyboardPaddles"), QStringLiteral("ctrl")).toString();
    return (keys == QLatin1String("brackets") || keys == QLatin1String("alt") || keys == QLatin1String("off"))
        ? keys : QStringLiteral("ctrl");
}

void MobileEngine::setCwKeyboardPaddles(const QString& keys)
{
    if (keys != cwKeyboardPaddles()) {
        releasePaddles();
        AppSettings::instance().setValue(QStringLiteral("MobileCwKeyboardPaddles"), keys);
        AppSettings::instance().save();
        emit cwChanged();
    }
}

int MobileEngine::cwIambicMode() const { return m_session.radioModel().transmitModel().cwIambicMode(); }

void MobileEngine::setCwIambicMode(int mode)
{
    if (m_connected) {
        m_session.radioModel().transmitModel().setCwIambicMode(mode ? 1 : 0);
    }
}

bool MobileEngine::cwSwapPaddles() const { return m_session.radioModel().transmitModel().cwSwapPaddles(); }

void MobileEngine::setCwSwapPaddles(bool on)
{
    if (m_connected) {
        releasePaddles();
        m_session.radioModel().transmitModel().setCwSwapPaddles(on);
    }
}

bool MobileEngine::nativeKeyboardSides() const
{
    return sideKeysAvailable();
}

bool MobileEngine::nativePaddleSides() const
{
    return paddleSideKeysAvailable();
}

void MobileEngine::setKeyboardOnPage(bool on)
{
    if (on == m_keyboardOnPage) {
        return;
    }
    m_keyboardOnPage = on;
    endSpaceElsewhere();
    emit keyboardOnPageChanged();
}

void MobileEngine::setKeyboardInDrawer(bool on)
{
    if (on == m_keyboardInDrawer) {
        return;
    }
    m_keyboardInDrawer = on;
    endSpaceElsewhere();
    emit keyboardOnPageChanged();
}

// The keyboard is neither on the page nor in the Controls drawer: a Space held
// to talk lets go. Looked at after the change is whole: on its way from one to
// the other it is a moment in neither.
void MobileEngine::endSpaceElsewhere()
{
    if (!m_spacePtt || m_keyboardOnPage || m_keyboardInDrawer) {
        return;
    }
    QMetaObject::invokeMethod(this, [this] {
        if (m_spacePtt && !m_keyboardOnPage && !m_keyboardInDrawer) {
            m_spacePtt = false;
            setPtt(false, QStringLiteral("page lost keyboard focus"));
        }
    }, Qt::QueuedConnection);
}

void MobileEngine::onSideKey(int keyValue, bool pressed)
{
    const auto key = static_cast<SideKey>(keyValue);
    noteOperator();
    if (key == SideKey::SpaceHeldBack) {
        // Space pressed with Control and Option together or with Command
        // (SideKeys.mm looks at the keys' own state): a screen reader's or
        // the system's key, never PTT (roadmap 209).
        noteSpaceNotPtt(false);
        return;
    }
    if (key == SideKey::Space) {
        // Hold-to-talk, as OperatePage does elsewhere: only while the page
        // has the keyboard (no dialog or text entry) and the app is in front.
        if (m_spaceLogged < 6) {
            ++m_spaceLogged;
            qCInfo(lcMobile) << "Space" << (pressed ? "down" : "up") << "(GameController)"
                             << (m_keyboardOnPage ? "" : "- page has no keyboard focus");
        }
        if (pressed) {
            if (m_spacePtt || !m_keyboardOnPage || QGuiApplication::applicationState() != Qt::ApplicationActive) {
                return;
            }
            // Switched off in Setup › Transmit (roadmap 209).
            if (!m_spaceIsPtt) {
                noteSpaceNotPtt(true);
                return;
            }
            if (pttToggle() && !cwMode()) {
                togglePtt();
                return;
            }
            m_spacePtt = true;
            setPtt(true);
        } else if (m_spacePtt) {
            m_spacePtt = false;
            setPtt(false, QStringLiteral("space released"));
        }
        return;
    }
    const bool control = key == SideKey::LeftControl || key == SideKey::RightControl;
    // With the Ulanzi Dial on, Control is its side keys' (roadmap 83).
    if (control && ulanziOn()) {
        return;
    }
    if (cwKeyboardPaddles() != (control ? QLatin1String("ctrl") : QLatin1String("alt"))) {
        return;
    }
    const bool left = key == SideKey::LeftControl || key == SideKey::LeftOption;
    bool& held = left ? m_sideDit : m_sideDah;
    if (held == pressed) {
        return;
    }
    if (pressed) {
        if (!cwMode() || !cwPaddles() || QGuiApplication::applicationState() != Qt::ApplicationActive) {
            return;
        }
        // Typing in a text field (Option gives special characters) keys
        // nothing.
        if (QObject* focus = QGuiApplication::focusObject()) {
            QInputMethodQueryEvent query(Qt::ImEnabled);
            QCoreApplication::sendEvent(focus, &query);
            if (query.value(Qt::ImEnabled).toBool()) {
                return;
            }
        }
    }
    held = pressed;
    if (pressed && m_sideKeysLogged < 6) {
        ++m_sideKeysLogged;
        qCInfo(lcMobile).noquote() << "CW keyboard paddles:" << (left ? "dit from left" : "dah from right")
                                   << (control ? "Control" : "Option")
#ifdef Q_OS_ANDROID
                                   << "(Android key codes)";
#else
                                   << "(GameController)";
#endif
    }
    setCwPaddleState(m_sideDit, m_sideDah);
}

void MobileEngine::logKeyboardPaddles(const QString& what)
{
    qCInfo(lcMobile).noquote() << "CW keyboard paddles:" << what.left(200);
}

void MobileEngine::logUi(const QString& what)
{
    qCInfo(lcMobile).noquote() << what.left(300);
}

void MobileEngine::noteBreakInOff()
{
    if (m_session.radioModel().transmitModel().cwBreakIn()) {
        return;
    }
    static QElapsedTimer shown;
    if (!shown.isValid() || shown.elapsed() > 10000) {
        shown.start();
        qCInfo(lcMobile) << "CW keyed with break-in off";
        setLastError(tr("Break-in is off, so the key does not put the radio on air. Turn on Break-in in the CW tab."));
    }
}

void MobileEngine::syncIambicKeyer()
{
    if (!m_iambicKeyer) {
        return;
    }
    const TransmitModel& tm = m_session.radioModel().transmitModel();
    m_iambicKeyer->setMode(tm.cwIambicMode() == 0 ? IambicKeyer::Mode::IambicA : IambicKeyer::Mode::IambicB);
    m_iambicKeyer->setWpm(tm.cwSpeed());
    m_iambicKeyer->setSwapPaddles(tm.cwSwapPaddles());
}

void MobileEngine::setCwPaddleState(bool dit, bool dah)
{
    if (!m_txHere && m_peer && !m_cwPaddleHeld) {   // as the key
        m_peer->setCwPaddleState(dit, dah);
        return;
    }
    if (!m_iambicKeyer) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    const bool held = dit || dah;
    if (held) {
        cancelMacroRepeat(QStringLiteral("paddles"));
    }
    // A new press needs a radio that can key and no TUNE carrier; a release
    // always goes through, so nothing is left keyed.
    if (held && !m_cwPaddleHeld
        && (!cwKeyAvailable() || !rm.transmitModel().admitsCwKeyEdge(true) || txLockRefuses("the paddles"))) {
        return;
    }
    if (held && !m_cwPaddleHeld) {
        m_cwPaddleInput = rm.localTxController()->capture(TxController::Activity::CwKey).request();
        noteBreakInOff();
    }
    m_cwPaddleHeld = held;
    rm.setCwPaddleHeld(held);
    if (!m_iambicKeyer->isRunning()) {
        syncIambicKeyer();
        m_iambicKeyer->start();
    }
    m_iambicKeyer->setPaddleState(dit, dah, m_cwPaddleInput);
}

void MobileEngine::releasePaddles()
{
    if (m_iambicKeyer && m_cwPaddleHeld) {
        m_cwPaddleHeld = false;
        m_session.radioModel().setCwPaddleHeld(false);
        m_iambicKeyer->setPaddleState(false, false, m_cwPaddleInput);
    }
}

bool MobileEngine::sendCwx(const QString& text)
{
    if (!m_macroKeying) {
        cancelMacroRepeat(QStringLiteral("CW text"));
    }
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || !cwxAvailable() || txLockRefuses("CW text")) {
        return false;
    }
    RadioModel& rm = m_session.radioModel();
    if (!rm.cwxModel().canSend()) {
        setLastError(tr("CW text cannot be sent right now."));
        return false;
    }
    m_cwxInput = rm.localTxController()->capture(TxController::Activity::Cwx);
    // The keyer's CWX speed is what the letters go at (it follows Speed).
    const int letterWpm = rm.cwxModel().speed() > 0 ? rm.cwxModel().speed() : cwSpeed();
    const QString spaced = farnsworthSpaced(trimmed, letterWpm, cwFarnsworthWpm());
    if (spaced != trimmed) {
        qCInfo(lcMobile).noquote() << "CWX Farnsworth" << letterWpm << "/" << cwFarnsworthWpm() << "WPM:"
                                   << trimmed.size() << "->" << spaced.size() << "characters";
    }
    if (!m_cwxInput.send(spaced)) {
        setLastError(tr("The radio did not accept the CW text."));
        return false;
    }
    qCInfo(lcMobile) << "CWX sent" << trimmed.size() << "characters";
    cwxTxAdd(trimmed.toUpper(), spaced);
    m_cwxLiveInDecoder = false;
    // What we send shows in the decoder's text too, marked, so the exchange
    // reads both ways (the receiver hears nothing of it while transmitting).
    appendCwDecoded(QStringLiteral("\n[TX] %1\n").arg(trimmed.toUpper()));
    emit cwDecoderChanged();
    return true;
}

void MobileEngine::cwxTxAdd(const QString& typed, const QString& sent)
{
    // Each character the radio keys (sent, with Farnsworth's extra spaces)
    // belongs to a typed one: the extra spaces to the character before.
    const int base = m_cwxTxText.size();
    int j = 0;
    for (int i = 0; i < sent.size(); ++i) {
        if (j < typed.size() && sent.at(i) == typed.at(j)) {
            m_cwxTxMap.append(base + j);
            ++j;
        } else {
            m_cwxTxMap.append(base + std::max(0, j - 1));
        }
    }
    m_cwxTxText += typed;
    emit cwxTxChanged();
}

void MobileEngine::cwxTxDone(const char* why)
{
    if (m_cwxTxText.isEmpty()) {
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("CWX text %1: %2 of %3 characters keyed")
                                      .arg(QLatin1String(why)).arg(cwxTxSent()).arg(m_cwxTxText.size());
    m_cwxTxText.clear();
    m_cwxTxMap.clear();
    m_cwxTxKeyed = 0;
    emit cwxTxChanged();
}

int MobileEngine::cwxTxSent() const
{
    return m_cwxTxKeyed <= 0 || m_cwxTxMap.isEmpty() ? 0 : m_cwxTxMap.at(std::min(m_cwxTxKeyed, int(m_cwxTxMap.size())) - 1) + 1;
}

namespace {
const QString kCwxQueuedColourKey = QStringLiteral("MobileCwxQueuedColour");
const QString kCwxSentColourKey = QStringLiteral("MobileCwxSentColour");
} // namespace

QString MobileEngine::cwxQueuedColour() const
{
    return AppSettings::instance().value(kCwxQueuedColourKey, QStringLiteral("#4d9fff")).toString();
}

void MobileEngine::setCwxQueuedColour(const QString& colour)
{
    if (colour == cwxQueuedColour()) {
        return;
    }
    AppSettings::instance().setValue(kCwxQueuedColourKey, colour);
    AppSettings::instance().save();
    emit cwxColoursChanged();
}

QString MobileEngine::cwxSentColour() const
{
    return AppSettings::instance().value(kCwxSentColourKey, QStringLiteral("#ff6666")).toString();
}

void MobileEngine::setCwxSentColour(const QString& colour)
{
    if (colour == cwxSentColour()) {
        return;
    }
    AppSettings::instance().setValue(kCwxSentColourKey, colour);
    AppSettings::instance().save();
    emit cwxColoursChanged();
}

void MobileEngine::sendCwxChar(const QString& ch)
{
    // Live mode (the desktop's CWX live typing): each character to the
    // radio's keyer as it is typed.
    cancelMacroRepeat(QStringLiteral("CW typing"));
    if (ch.isEmpty() || !cwxAvailable() || txLockRefuses("CW typing")) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    if (!m_cwxInput.valid() || !m_cwxInput.active()) {
        if (!rm.cwxModel().canSend()) {
            setLastError(tr("CW text cannot be sent right now."));
            return;
        }
        m_cwxInput = rm.localTxController()->capture(TxController::Activity::Cwx);
    }
    if (!m_cwxInput.sendChar(ch.toUpper())) {
        return;
    }
    cwxTxAdd(ch.toUpper(), ch.toUpper());
    // Typed text joins the decoder's text under one [TX] mark per burst.
    if (!m_cwxLiveInDecoder) {
        appendCwDecoded(QStringLiteral("\n[TX] "));
        m_cwxLiveInDecoder = true;
    }
    appendCwDecoded(ch.toUpper());
    emit cwDecoderChanged();
}

void MobileEngine::stopCwx()
{
    cancelMacroRepeat(QStringLiteral("Stop"));
    m_cwxLiveInDecoder = false;
    if (m_cwxInput.valid()) {
        m_cwxInput.stop();
        m_cwxInput = {};
    }
    m_session.radioModel().cwxModel().clearBuffer();
}

int MobileEngine::stepHz() const
{
    return m_slice && m_slice->stepHz() > 0 ? m_slice->stepHz() : 100;
}

QVariantList MobileEngine::stations() const
{
    const RadioModel& rm = m_session.radioModel();
    const quint32 ours = rm.ourClientHandle();
    QVariantList list;
    const auto& infos = rm.clientInfoMap();
    for (auto it = infos.cbegin(); it != infos.cend(); ++it) {
        list.append(QVariantMap{
            {QStringLiteral("handle"), static_cast<int>(it.key())},
            {QStringLiteral("station"), it->station.isEmpty() ? QStringLiteral("(unnamed)") : it->station},
            {QStringLiteral("program"), it->program},
            {QStringLiteral("ours"), it.key() == ours},
            // The radio's local_ptt: this station holds the PTT right.
            {QStringLiteral("localPtt"), it->localPtt},
        });
    }
    return list;
}

void MobileEngine::disconnectStation(int handle)
{
    RadioModel& rm = m_session.radioModel();
    const quint32 h = static_cast<quint32>(handle);
    if (h == 0 || h == rm.ourClientHandle()) {
        return;
    }
    const QString name = rm.clientInfoMap().value(h).station;
    qCInfo(lcMobile).noquote() << QStringLiteral("disconnecting station %1 (0x%2)").arg(name).arg(h, 0, 16);
    if (!rm.disconnectClient(h)) {
        setLastError(tr("The radio did not take the disconnect for %1.").arg(name));
    }
}

QList<int> MobileEngine::stepList() const
{
    // The radio's list for the slice's mode; the desktop's ladder until it
    // has sent one.
    if (m_slice && !m_slice->stepList().isEmpty()) {
        const QVector<int> list = m_slice->stepList();
        return QList<int>(list.cbegin(), list.cend());
    }
    return {1, 10, 50, 100, 500, 1000, 2000, 3000};
}

void MobileEngine::setStepHz(int hz)
{
    if (!m_slice || hz <= 0 || hz == m_slice->stepHz()) {
        return;
    }
    // As MainWindow::applyOperatorTuningStep: the radio owns the slice's
    // step; backends without a command plane keep it on the client.
    RadioModel& rm = m_session.radioModel();
    if (!rm.applyClientOwnedSliceStep(m_slice->sliceId(), hz)) {
        // The radio's answer goes to the log: a step that does not take shows why.
        const QString cmd = QStringLiteral("slice set %1 step=%2").arg(m_slice->sliceId()).arg(hz);
        rm.sendCmdPublic(cmd, [this, self = QPointer<MobileEngine>(this), cmd, hz](int code, const QString& body) {
            if (code != 0) {
                qCWarning(lcMobile).noquote() << QStringLiteral("tuning step refused: %1 -> 0x%2 %3")
                                                     .arg(cmd).arg(code, 8, 16, QLatin1Char('0')).arg(body);
                // Roadmap 349: the operator's own refused action shows.
                QMetaObject::invokeMethod(this, [self, hz, code] {
                    if (self) {
                        self->setLastError(self->tr("The radio did not take the %1 Hz step (0x%2).")
                                               .arg(hz).arg(code, 8, 16, QLatin1Char('0')));
                    }
                }, Qt::QueuedConnection);
            }
        });
    }
    // The radio takes the step (answer 0) but sends no slice status for it,
    // so the app shows it at once, as the desktop's STEP control does.
    m_slice->applyRecalledStepHz(hz);
    qCInfo(lcMobile) << "tuning step" << hz << "Hz";
}

bool MobileEngine::nr() const
{
    return m_slice && m_slice->nrOn();
}

void MobileEngine::setNr(bool on)
{
    if (m_slice) {
        m_slice->setNr(on);
    }
}

bool MobileEngine::nb() const
{
    return m_slice && m_slice->nbOn();
}

void MobileEngine::setNb(bool on)
{
    if (m_slice) {
        m_slice->setNb(on);
    }
}

bool MobileEngine::anf() const
{
    return m_slice && m_slice->anfOn();
}

void MobileEngine::setAnf(bool on)
{
    if (m_slice) {
        m_slice->setAnf(on);
    }
}

QString MobileEngine::agcMode() const
{
    return m_slice ? m_slice->agcMode() : QString();
}

void MobileEngine::setAgcMode(const QString& mode)
{
    if (m_slice && mode != m_slice->agcMode()) {
        m_slice->setAgcMode(mode);
        AppSettings::instance().setValue(QStringLiteral("MobileAgc_") + agcModeClass(m_slice->mode()), mode);
        AppSettings::instance().save();
    }
}

QString MobileEngine::agcModeClass(const QString& mode)
{
    static const QStringList data{QStringLiteral("DIGU"), QStringLiteral("DIGL"), QStringLiteral("RTTY"),
                                  QStringLiteral("DFM"), QStringLiteral("FDVU"), QStringLiteral("FDVL")};
    if (mode.startsWith(QLatin1String("CW"))) {
        return QStringLiteral("cw");
    }
    // FM has no AGC (roadmap 48): a group of its own, for Auto AGC-T's sake.
    if (mode == QLatin1String("FM") || mode == QLatin1String("NFM") || mode == QLatin1String("DFM")) {
        return QStringLiteral("fm");
    }
    return data.contains(mode) ? QStringLiteral("data") : QStringLiteral("voice");
}

void MobileEngine::applyModeAgc()
{
    if (!m_slice || QDateTime::currentMSecsSinceEpoch() > m_modeAgcUntilMs) {
        return;
    }
    const QString kind = agcModeClass(m_slice->mode());
    if (kind == QLatin1String("fm")) {
        return;  // no AGC in FM
    }
    const QString agc = AppSettings::instance()
                            .value(QStringLiteral("MobileAgc_") + kind,
                                   kind == QLatin1String("voice") ? QStringLiteral("slow") : QStringLiteral("fast"))
                            .toString();
    if (agcModes().contains(agc) && agc != m_slice->agcMode()) {
        qCInfo(lcMobile) << "AGC" << agc << "for" << m_slice->mode();
        m_slice->setAgcMode(agc);
    }
}

QStringList MobileEngine::agcModes() const
{
    // SmartSDR slice agc_mode values.
    return {QStringLiteral("off"), QStringLiteral("slow"), QStringLiteral("med"), QStringLiteral("fast")};
}

int MobileEngine::filterLow() const
{
    return m_slice ? m_slice->filterLow() : 0;
}

int MobileEngine::filterHigh() const
{
    return m_slice ? m_slice->filterHigh() : 0;
}

namespace {
bool voiceMode(const QString& m)
{
    return m == QLatin1String("USB") || m == QLatin1String("LSB") || m == QLatin1String("AM")
        || m == QLatin1String("SAM") || m == QLatin1String("DSB") || ModeFilters::isFmMode(m)
        || m == QLatin1String("DFM");
}
} // namespace

bool MobileEngine::beatCancelMode() const
{
    // Voice only, never CW or data: BC would notch the signal itself. The
    // receive audio mixes every audible slice, so every one that is not
    // muted must be in a voice mode, not just the active one.
    if (!m_slice || !voiceMode(m_slice->mode())) {
        return false;
    }
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (!s->audioMute() && !voiceMode(s->mode())) {
            return false;
        }
    }
    return true;
}

bool MobileEngine::beatCancelSetting() const
{
    return AppSettings::instance().value(QStringLiteral("MobileBeatCancel"), QStringLiteral("0")).toString()
        == QLatin1String("1");
}

void MobileEngine::applyBeatCancel()
{
    if (m_audio) {
        m_audio->setBeatCancelEnabled(beatCancelSetting() && beatCancelMode());
    }
    // The same moments (a mode, a mute, the slice) decide this device's
    // noise reduction (381).
    applyClientNrPolicy();
}

namespace {
// DFNR (DeepFilterNet3) where the build found its library (HAVE_DFNR).
const QStringList kClientNrKeys{QStringLiteral("NR2"), QStringLiteral("NR4"), QStringLiteral("RN2"), QStringLiteral("NNR")
#ifdef HAVE_DFNR
                                , QStringLiteral("DFNR")
#endif
};
const QString kClientNrKey = QStringLiteral("MobileClientNr");
}

QString MobileEngine::clientNrChoice() const
{
    const QString key = AppSettings::instance().value(kClientNrKey).toString();
    return kClientNrKeys.contains(key) ? key : QString();
}

// Roadmap 381: the level a key keeps (NR4's reduction in dB, RN2's noise
// floor in % of the original, NNR's strength), the desktop's ranges and
// defaults.
int MobileEngine::clientNrLevel(const QString& key) const
{
    if (key == QLatin1String("NR4")) {
        return AppSettings::instance().value(QStringLiteral("MobileNr4Level"), QStringLiteral("10")).toInt();
    }
    if (key == QLatin1String("RN2")) {
        return AppSettings::instance().value(QStringLiteral("MobileRn2Level"), QStringLiteral("0")).toInt();
    }
    if (key == QLatin1String("NNR")) {
        return m_audio ? m_audio->nnrStrength() : 38;
    }
    if (key == QLatin1String("DFNR")) {
        return AppSettings::instance().value(QStringLiteral("MobileDfnrLevel"), QStringLiteral("100")).toInt();
    }
    return 0;
}

void MobileEngine::testClientNr(const QString& key)
{
    if (kClientNrKeys.contains(key)) {
        setClientNr(key, true);
    } else if (!clientNrChoice().isEmpty()) {
        setClientNr(clientNrChoice(), false);
    }
}

// 384: the developer link's set clientNr ("" or an unknown key: none).
void MobileEngine::setClientNrKey(const QString& key)
{
    const QString k = key.toUpper();
    if (kClientNrKeys.contains(k)) {
        setClientNr(k, true);
    } else if (!clientNrChoice().isEmpty()) {
        setClientNr(clientNrChoice(), false);
    }
}

bool MobileEngine::audioPriority() const
{
    return AppSettings::instance().value(QStringLiteral("MobileAudioPriority"), QStringLiteral("0")).toString()
        == QLatin1String("1");
}

void MobileEngine::setAudioPriority(bool on)
{
    if (on == audioPriority()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileAudioPriority"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    applyAudioPriority();
    emit audioPriorityChanged();
}

// Roadmap 384: the audio engine's thread at Android's audio priority (nice
// -16, THREAD_PRIORITY_AUDIO; an app may lower its threads' nice that far),
// or back to normal. Whether the scheduler then keeps it off the small
// cores is what the performance line's core and clock show.
void MobileEngine::applyAudioPriority()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID)
    if (!m_audio) {
        return;
    }
    const int nice = audioPriority() ? -16 : 0;
    QMetaObject::invokeMethod(m_audio, [nice] {
        const pid_t tid = pid_t(syscall(SYS_gettid));
        const int rc = setpriority(PRIO_PROCESS, id_t(tid), nice);
        const int err = rc == 0 ? 0 : errno;
        qCInfo(lcMobile).noquote() << QStringLiteral("audio thread priority: nice %1 %2")
                                          .arg(nice)
                                          .arg(rc == 0 ? QStringLiteral("set") : QStringLiteral("refused: ") + QString::fromUtf8(strerror(err)));
    }, Qt::QueuedConnection);
#endif
}

void MobileEngine::setClientNr(const QString& key, bool on)
{
    if (!kClientNrKeys.contains(key)) {
        return;
    }
    const QString chosen = on ? key : QString();
    AppSettings::instance().setValue(kClientNrKey, chosen);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "client NR:" << (chosen.isEmpty() ? QStringLiteral("off") : chosen) << "chosen";
    applyClientNrPolicy();
    emit dspChanged();
}

bool MobileEngine::clientNrAvailable() const
{
    // Off while a slice heard is in CW or data (FT8 and RTTY decode the raw
    // audio; NNR digs a hole where a carrier is), as the desktop's policy.
    QList<AetherDspSliceAudioState> heard;
    for (SliceModel* s : m_session.radioModel().slices()) {
        heard.append({s->mode(), s->audioMute(), s->audioMute() ? 0.0f : 1.0f});
    }
    return !((m_slice && aetherDspModeRequiresDisable(m_slice->mode())) || aetherDspMixRequiresDisable(heard));
}

void MobileEngine::applyClientNrPolicy()
{
    if (!m_audio) {
        return;
    }
    const bool restricted = !clientNrAvailable();
    if (restricted != m_clientNrRestricted) {
        m_clientNrRestricted = restricted;
        emit dspChanged();  // the buttons dim or wake
    }
    const QString want = restricted ? QString() : clientNrChoice();
    const QString now = m_audio->nr2Enabled() ? QStringLiteral("NR2") : m_audio->nr4Enabled() ? QStringLiteral("NR4")
                      : m_audio->rn2Enabled() ? QStringLiteral("RN2") : m_audio->nnrEnabled() ? QStringLiteral("NNR")
                      : m_audio->dfnrEnabled() ? QStringLiteral("DFNR") : QString();
    if (want == now) {
        return;
    }
    m_audio->setNr2Enabled(want == QLatin1String("NR2"));
    m_audio->setNr4Enabled(want == QLatin1String("NR4"));
    m_audio->setRn2Enabled(want == QLatin1String("RN2"));
    m_audio->setNnrEnabled(want == QLatin1String("NNR"));
    if (want == QLatin1String("DFNR")) {
        // DeepFilterNet loads its model for a second or two (2 s on the Linux
        // test machine): on the audio engine's own thread, so the display
        // never stands still; the button lights when it is ready
        // (dfnrEnabledChanged -> dspChanged).
        const float limit = float(clientNrLevel(want));
        QMetaObject::invokeMethod(m_audio, [audio = m_audio, limit] {
            audio->setDfnrEnabled(true);
            audio->setDfnrAttenLimit(limit);
        }, Qt::QueuedConnection);
    } else if (m_audio->dfnrEnabled()) {
        m_audio->setDfnrEnabled(false);
    }
    if (want == QLatin1String("NR4")) {
        m_audio->setNr4ReductionAmount(float(clientNrLevel(want)));
    } else if (want == QLatin1String("RN2")) {
        m_audio->setRn2DryMix(clientNrLevel(want) / 100.0f);
    }
    qCInfo(lcMobile).noquote() << "client NR:" << (now.isEmpty() ? QStringLiteral("off") : now) << "->"
                               << (want.isEmpty() ? QStringLiteral("off") : want)
                               << (restricted && !clientNrChoice().isEmpty() ? QStringLiteral("(off in CW / data)") : QString());
    emit dspChanged();
}

QStringList MobileEngine::dspKeys() const
{
    if (!m_slice) {
        return {};
    }
    // Visibility rules of VfoWidget's DSP grid.
    const QString m = m_slice->mode();
    const bool fm = ModeFilters::isFmMode(m) || m == QLatin1String("DFM");
    const bool cw = isCwMode(m);
    const RadioModel& rm = m_session.radioModel();
    QStringList keys{QStringLiteral("NR"), QStringLiteral("NB"), QStringLiteral("ANF")};
    if (cw) {
        keys << QStringLiteral("APF");
    }
    if (rm.hasLmsNoiseFilters()) {
        keys << QStringLiteral("NRL") << QStringLiteral("ANFL") << QStringLiteral("ANFT");
    }
    if (rm.hasExtendedDspFilters() && !fm) {
        keys << QStringLiteral("NRS");
        if (!cw) {
            keys << QStringLiteral("RNN");
        }
        keys << QStringLiteral("NRF");
    }
    // Wideband noise blanker: the panadapter's, for every slice on it.
    if (m_pan) {
        keys << QStringLiteral("WNB");
    }
    // Client-side: beat cancel (this app's audio, not the radio): offered
    // always, dimmed and idle while a slice that is heard is in CW or data.
    keys << QStringLiteral("BC");
    // This device's own noise reduction (381), in voice modes (in CW and data
    // the desktop's policy keeps it off).
    if (!aetherDspModeRequiresDisable(m)) {
        keys << kClientNrKeys;
    }
    return keys;
}

bool MobileEngine::dspLicensed(const QString& key) const
{
    // Roadmap 416 (Ian Gilchrist VK1HF, his Aurora without SmartSDR+: NRS
    // changed nothing): the radio gates these six by its NOISE_REDUCTION
    // licence ("license feature name=NOISE_REDUCTION enabled=0 reason=PLUS"),
    // as FlexRadio's v4.0.1 notes say. Measured on the user's FLEX-6600M
    // without it (2026-12-16): anft=1 refused 50004001; lms_nr=1 and
    // lms_anf=1 answered 0 and the slice stayed nrl=0 / anfl=0.
    static const QStringList plus{QStringLiteral("NRL"), QStringLiteral("ANFL"), QStringLiteral("ANFT"),
                                  QStringLiteral("NRS"), QStringLiteral("RNN"), QStringLiteral("NRF")};
    if (!plus.contains(key)) {
        return true;
    }
    const LicenseFeatureState feature = m_session.radioModel().licenseFeature(QStringLiteral("NOISE_REDUCTION"));
    return !feature.seen || feature.enabled;
}

bool MobileEngine::dspOn(const QString& key) const
{
    if (!m_slice) {
        return false;
    }
    if (key == QLatin1String("NR")) return m_slice->nrOn();
    if (key == QLatin1String("NB")) return m_slice->nbOn();
    if (key == QLatin1String("ANF")) return m_slice->anfOn();
    if (key == QLatin1String("APF")) return m_slice->apfOn();
    if (key == QLatin1String("NRL")) return m_slice->nrlOn();
    if (key == QLatin1String("ANFL")) return m_slice->anflOn();
    if (key == QLatin1String("ANFT")) return m_slice->anftOn();
    if (key == QLatin1String("NRS")) return m_slice->nrsOn();
    if (key == QLatin1String("RNN")) return m_slice->rnnOn();
    if (key == QLatin1String("NRF")) return m_slice->nrfOn();
    if (key == QLatin1String("WNB")) return m_pan && m_pan->wnbActive();
    if (key == QLatin1String("BC")) return beatCancelSetting() && beatCancelMode();
    if (m_audio) {
        if (key == QLatin1String("NR2")) return m_audio->nr2Enabled();
        if (key == QLatin1String("NR4")) return m_audio->nr4Enabled();
        if (key == QLatin1String("RN2")) return m_audio->rn2Enabled();
        if (key == QLatin1String("NNR")) return m_audio->nnrEnabled();
        if (key == QLatin1String("DFNR")) return m_audio->dfnrEnabled();
    }
    return false;
}

bool MobileEngine::dspHasLevel(const QString& key) const
{
    static const QStringList kWithLevel{QStringLiteral("NR"),  QStringLiteral("NB"),   QStringLiteral("ANF"),
                                        QStringLiteral("APF"), QStringLiteral("NRL"),  QStringLiteral("ANFL"),
                                        QStringLiteral("NRS"), QStringLiteral("NRF"),  QStringLiteral("WNB"),
                                        QStringLiteral("NR4"), QStringLiteral("RN2"),  QStringLiteral("NNR"),
                                        QStringLiteral("DFNR")};
    return kWithLevel.contains(key);
}

int MobileEngine::dspLevel(const QString& key) const
{
    if (key == QLatin1String("WNB")) return m_pan ? m_pan->wnbLevel() : 0;
    if (kClientNrKeys.contains(key)) return clientNrLevel(key);
    if (!m_slice) {
        return 0;
    }
    if (key == QLatin1String("NR")) return m_slice->nrLevel();
    if (key == QLatin1String("NB")) return m_slice->nbLevel();
    if (key == QLatin1String("ANF")) return m_slice->anfLevel();
    if (key == QLatin1String("APF")) return m_slice->apfLevel();
    if (key == QLatin1String("NRL")) return m_slice->nrlLevel();
    if (key == QLatin1String("ANFL")) return m_slice->anflLevel();
    if (key == QLatin1String("NRS")) return m_slice->nrsLevel();
    if (key == QLatin1String("NRF")) return m_slice->nrfLevel();
    return 0;
}

int MobileEngine::dspLevelMaximum(const QString& key) const
{
    if (key == QLatin1String("NRS") && m_slice) {
        return m_slice->nrsLevelMaximum();
    }
    // 381: NR4 to 40 dB, RN2's noise floor to 50 %, as the desktop.
    if (key == QLatin1String("NR4")) return 40;
    if (key == QLatin1String("RN2")) return 50;
    return 100;
}

void MobileEngine::setDspLevel(const QString& key, int level)
{
    level = std::clamp(level, 0, dspLevelMaximum(key));
    if (kClientNrKeys.contains(key)) {
        if (key == QLatin1String("NR4")) {
            AppSettings::instance().setValue(QStringLiteral("MobileNr4Level"), QString::number(level));
            if (m_audio) m_audio->setNr4ReductionAmount(float(level));
        } else if (key == QLatin1String("RN2")) {
            AppSettings::instance().setValue(QStringLiteral("MobileRn2Level"), QString::number(level));
            if (m_audio) m_audio->setRn2DryMix(level / 100.0f);
        } else if (key == QLatin1String("NNR") && m_audio) {
            m_audio->setNnrStrength(level);
        } else if (key == QLatin1String("DFNR")) {
            AppSettings::instance().setValue(QStringLiteral("MobileDfnrLevel"), QString::number(level));
            if (m_audio) m_audio->setDfnrAttenLimit(float(level));
        }
        AppSettings::instance().save();
        qCInfo(lcMobile).noquote() << "client NR:" << key << "level" << level;
        emit dspChanged();
        return;
    }
    if (key == QLatin1String("WNB")) {
        if (m_pan) {
            m_session.radioModel().setPanWnbLevel(level);
        }
        return;
    }
    if (!m_slice) {
        return;
    }
    if (key == QLatin1String("NR")) m_slice->setNrLevel(level);
    else if (key == QLatin1String("NB")) m_slice->setNbLevel(level);
    else if (key == QLatin1String("ANF")) m_slice->setAnfLevel(level);
    else if (key == QLatin1String("APF")) m_slice->setApfLevel(level);
    else if (key == QLatin1String("NRL")) m_slice->setNrlLevel(level);
    else if (key == QLatin1String("ANFL")) m_slice->setAnflLevel(level);
    else if (key == QLatin1String("NRS")) m_slice->setNrsLevel(level);
    else if (key == QLatin1String("NRF")) m_slice->setNrfLevel(level);
}

void MobileEngine::setDsp(const QString& key, bool on)
{
    if (!m_slice) {
        return;
    }
    if (key == QLatin1String("NR")) m_slice->setNr(on);
    else if (key == QLatin1String("NB")) m_slice->setNb(on);
    else if (key == QLatin1String("ANF")) m_slice->setAnf(on);
    else if (key == QLatin1String("APF")) m_slice->setApf(on);
    else if (key == QLatin1String("NRL")) m_slice->setNrl(on);
    else if (key == QLatin1String("ANFL")) m_slice->setAnfl(on);
    else if (key == QLatin1String("ANFT")) m_slice->setAnft(on);
    else if (key == QLatin1String("NRS")) m_slice->setNrs(on);
    else if (key == QLatin1String("RNN")) m_slice->setRnn(on);
    else if (key == QLatin1String("NRF")) m_slice->setNrf(on);
    else if (key == QLatin1String("WNB")) m_session.radioModel().setPanWnb(on);
    else if (kClientNrKeys.contains(key)) setClientNr(key, on);
    else if (key == QLatin1String("BC")) {
        AppSettings::instance().setValue(QStringLiteral("MobileBeatCancel"), on ? QStringLiteral("1") : QStringLiteral("0"));
        AppSettings::instance().save();
        applyBeatCancel();
        emit dspChanged();
    }
}

QList<int> MobileEngine::filterPresets() const
{
    // The desktop's per-mode ladders (VFO filter grid): 8 widths a mode.
    const QVector<int>& widths = ModeFilters::widthsForMode(mode());
    return QList<int>(widths.cbegin(), widths.cend());
}

int MobileEngine::activeFilterPreset() const
{
    // The passband's labelled width, then the nearest ladder entry: the
    // radio's own defaults differ slightly from the presets.
    if (!m_slice) {
        return 0;
    }
    const int width = ModeFilters::widthForEdges(mode(), filterLow(), filterHigh());
    int best = 0;
    int bestDiff = 0;
    for (const int preset : filterPresets()) {
        const int diff = std::abs(width - preset);
        if (diff <= std::max(60, preset / 20) && (best == 0 || diff < bestDiff)) {
            best = preset;
            bestDiff = diff;
        }
    }
    return best;
}

int MobileEngine::filterWidth() const
{
    return m_slice ? ModeFilters::widthForEdges(mode(), filterLow(), filterHigh()) : 0;
}

void MobileEngine::setFilterEdges(int lowHz, int highHz)
{
    if (!m_slice) {
        return;
    }
    lowHz = std::clamp(lowHz, -12000, 12000);
    highHz = std::clamp(highHz, -12000, 12000);
    if (highHz - lowHz < 50 || (lowHz == m_slice->filterLow() && highHz == m_slice->filterHigh())) {
        return;
    }
    m_slice->setFilterWidth(lowHz, highHz);
}

void MobileEngine::setFilterWidth(int widthHz)
{
    if (!m_slice || widthHz <= 0) {
        return;
    }
    // Edge placement per mode, as the desktop VFO places a ladder width.
    ModeFilters::SliceContext ctx;
    ctx.diguOffset = m_slice->diguOffset();
    ctx.diglOffset = m_slice->diglOffset();
    // Under RADE the widths centre on its signal (1500 Hz from the carrier),
    // not the radio's DIGU / DIGL offset (2210 Hz on a tester's radio: a
    // 1.5K pick cut RADE's 750-2250 Hz in half).
    if (radeActive()) {
        ctx.diguOffset = 1500;
        ctx.diglOffset = 1500;
    }
    ctx.rttyShift = m_slice->rttyShift();
    const ModeFilters::Edges e = ModeFilters::edgesForWidth(m_slice->mode(), widthHz, ctx);
    m_slice->setFilterWidth(e.lo, e.hi);
}

void MobileEngine::onConnectionStateChanged(bool connected)
{
    const bool wasConnected = m_connected;
    if (!connected) {
        m_awayRates.clear();  // roadmap 538: the next session's pans have the same ids
    }
    if (!connected && m_followId >= 0) {
        setSliceFollow(-1, -1);  // roadmap 282: a slice's id means nothing in the next session
    }
    if (!connected && m_connected) {
        noteSessionEnd();
    } else if (connected) {
        if (!m_first) {
            rememberLastRadio();
        }
        // Roadmap 446: the crossfader counts as in the middle until it moves
        // in this session (a controller sends its position only on a move).
        m_crossfade = 0.5;
        m_crossfadeOwn.clear();
        m_crossfadeMuted.clear();
        m_crossfadeTimer.stop();
        m_crossfadePending = false;
        // Roadmap 374 (Ranjith VU2OY, build 249: "the FT8 decodes have not
        // changed after I logged off from one radio, a 6600 of my friend,
        // and logged in to my radio, a 6400, both on the same SmartLink"):
        // a decode is kept by its slice's id and band, and the next radio's
        // slice A on the same band matched both. Another radio's decodes go;
        // the same radio again (a reconnect) keeps them.
        const QString radioKey = m_connectWay.value(QStringLiteral("key")).toString();
        if (radioKey != m_digiDecodesRadio) {
            if (!m_digiDecodes.isEmpty()) {
                qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 decodes heard through another radio cleared").arg(m_digiDecodes.size());
                m_digiDecodes.clear();
                emit digiDecodesChanged();
            }
            m_digiDecodesRadio = radioKey;
        }
        // Roadmap 368: a connection in the usage summary, the radio's model
        // once its status has named it.
        addUsage(QStringLiteral("connects"));
        addUsage(m_wanActive ? QStringLiteral("connects.smartlink") : QStringLiteral("connects.network"));
        QTimer::singleShot(8000, this, [this] {
            const QString model = m_session.radioModel().model();
            if (m_connected && !model.isEmpty()) {
                addUsage(QStringLiteral("radio.") + model);
                AppSettings::instance().save();
                emit usageChanged();
            }
        });
        m_disconnectWhy.clear();
        m_lastLinkError.clear();
        if (!m_disconnectCause.isEmpty()) {
            m_disconnectCause.clear();
            emit disconnectCauseChanged();
        }
    }
    if (!connected && radeActive()) {
        // Roadmap 366: gone while RADE ran, and not by the operator's
        // Disconnect (that turns RADE off first): back on after the app's
        // own reconnect, as RADE dropping with each one was taken for the
        // app failing (Jim Popelarski W5WN).
        m_radeResume = true;
        m_radeResumeClock.start();
        deactivateRade();
        emit radeChanged();
    }
    // A station waited for (roadmap 224) is not waited for across a
    // disconnect: a call must not start by itself after a later connect.
    if (!connected && (!m_digiWaitCalls.isEmpty() || !m_digiSpotCall.isEmpty())) {
        m_digiWaitCalls.clear();
        m_digiWaitAddedMs.clear();
        m_digiSpotCall.clear();
        emit digiChanged();
    }
    if (!connected) {
        m_sliceFt4.clear();  // slice ids are the radio's, per session
        m_narrowPans.clear();
        // The receive retry is per session (roadmap 357): the next one
        // starts at 5 s again.
        m_rxRetryTimer.stop();
        m_rxRetryMs = 0;
    }
    m_connected = connected;
    if (connected) {
        m_connectedClock.start();  // roadmap 404: how long a session held
    }
    checkTxFlags();   // micMeterLive is false while not connected
    if (!connected) {
        setMacroRepeat(false);
        m_loggedLicenseSubscription.clear();
        // Where the slice was, for a slice made again after a reconnect.
        if (m_sliceNow.mhz > 0.0) {
            m_lostSlice = m_sliceNow;
            m_lostSliceAtMs = QDateTime::currentMSecsSinceEpoch();
        }
        if (m_testLostSlice.mhz > 0.0) {
            m_lostSlice = std::exchange(m_testLostSlice, SliceState{});
            m_lostSlice.radio = m_sliceNow.radio;
            m_lostSliceAtMs = QDateTime::currentMSecsSinceEpoch();
            qCInfo(lcMobile).noquote() << "slice recovery (test): the lost session's slice taken as" << QString::number(m_lostSlice.mhz, 'f', 6)
                                       << m_lostSlice.mode;
        }
        if (m_lostSlice.mhz > 0.0) {
            saveLastSlice(m_lostSlice);
        }
    }
    m_micDefaulted = false;
    m_atuLoggedStatus = -1;
    m_micDefaultSentClock.invalidate();
    m_micDefaultResent = false;
    m_micDefaultEarly = false;
    m_micPickedByOperator = false;
    m_cwPitchRepaired = false;
    // The transmit status can come before the connection is marked up.
    if (connected) {
        QTimer::singleShot(0, this, [this] { repairCwPitch(m_session.radioModel().transmitModel().cwPitch()); });
    }
    m_netSampleMs = 0;
    m_sliceRecoveryTried = false;
    m_sliceRecoveryPending = false;
    m_closingSlicePans.clear();
    // A new session: the radio has none of our pan sizes yet.
    m_sentPanId.clear();
    m_sentPanWidth = 0;
    m_sentWidthByPan.clear();
    emit networkChanged();
    emit memoriesChanged();
    emit tnfsChanged();
    if (!connected) {
        if (m_pskMqtt) {
            m_pskMqtt->stop();
        }
        stopVoicePreview();
        essbStopAll(QStringLiteral("disconnected"));
        releasePaddles();
        if (m_iambicKeyer) {
            m_iambicKeyer->stop();
        }
        if (m_dxState != QLatin1String("off")) {
            m_dxQueue.clear();
        }
    }
    if (connected) {
        defaultMicToDevice();
        // Display diagnostics for the Log page (e.g. SmartLink without a
        // waterfall): what arrived in the first seconds, and on which streams.
        m_fftFramesSeen = 0;
        m_wfRowsSeen = 0;
        m_otherWfStreamSeen = 0;
        QTimer::singleShot(6000, this, [this] {
            if (!m_connected) {
                return;
            }
            qCInfo(lcMobile).noquote()
                << QStringLiteral("display check: %1 pans=%10 pan=%2 fft=0x%3 wf=0x%4 frames=%5 wfRows=%6 otherWf=0x%7 px=%8x%9")
                       .arg(m_session.radioModel().isWan() ? QStringLiteral("WAN") : QStringLiteral("LAN"))
                       .arg(m_pan ? m_pan->panId() : QStringLiteral("-"))
                       .arg(QString::number(m_pan ? m_pan->panStreamId() : 0, 16))
                       .arg(QString::number(m_pan ? m_pan->wfStreamId() : 0, 16))
                       .arg(m_fftFramesSeen).arg(m_wfRowsSeen)
                       .arg(QString::number(m_otherWfStreamSeen, 16))
                       .arg(m_panWidth).arg(m_panHeight)
                       .arg(m_session.radioModel().panadapters().size());
        });
        wireRxAudio();
        wireTxPacketSink();
        if (!audioOnRadio()) {
            startAudio();   // with the audio on the radio there is nothing to play here
        }
        m_serviceHoldTimer.stop();
        setKeepScreenAwake(true);
        // Kept through the reconnect, but the device moved to another network
        // meanwhile: that login's connection is gone, a new one is made below.
        if (m_dxKeptSince.isValid() && m_dxNetworkMoved.isValid()
            && m_dxNetworkMoved.elapsed() <= m_dxKeptSince.elapsed() + 30000) {
            parkDxCluster();
        }
        m_dxKeptSince.invalidate();
        watchHeadsetLink();
        // Roadmap 556: the link is back, so the notice of why it went is old
        // news; any other notice stays.
        if (!m_lastError.isEmpty() && m_lastError == m_linkNotice) {
            setLastError({});
        }
        m_linkNotice.clear();
        setConnectionState(QStringLiteral("connected"));
        // PSK Reporter's feed (roadmap 136) once the radio's status has
        // brought its callsign.
        QTimer::singleShot(4000, this, [this] { updatePskFeed(); });
        QTimer::singleShot(4000, this, [this] { takeRxAgain(5); });
        noteSavedRadioName();
        // Roadmap 235 / 242: the slice goes back where it was when the last
        // session on this radio ended (within 2 h): after a loss (a phone
        // call, the network), after the operator's own Disconnect, and after
        // the app was ended (kept in the settings). The radio's own memory
        // gave another band (Ranjith Unnikrishnan: 40 m SSB before a call,
        // 15 m CW after it, and 21.0755 CW at each new session).
        if (linkWaiting()) {
            // Roadmap 559: a link was opened before the connection: its
            // frequency, not the last session's.
            m_restoreLostSlice = false;
            m_radeResume = false;
            qCInfo(lcMobile) << "slice recovery: not done, a link waits to be tuned";
        } else if (lostSliceWanted()) {
            m_restoreLostSlice = true;
            qCInfo(lcMobile).noquote() << (m_lostSlice.radio != sliceRadioId()
                                               ? "slice recovery (Slice follows me): the last session, on another radio, ended"
                                               : "slice recovery: the last session on this radio ended")
                                       << QString::number(lostSliceAgeMs() / 1000) << "s ago; its slice goes back to"
                                       << QString::number(m_lostSlice.mhz, 'f', 6) << m_lostSlice.mode;
        } else if (m_lostSlice.mhz > 0.0) {
            qCInfo(lcMobile).noquote() << "slice recovery: the last session's slice is not put back:"
                                       << (m_lostSlice.radio != sliceRadioId() ? QStringLiteral("another radio (or none known)")
                                                                               : QStringLiteral("too long ago"));
        }
        selectActiveSlice();
        // A slice RADE left muted when the app last went away.
        QTimer::singleShot(3000, this, [this] { healRadeMute(); });
        // RADE that the session's end turned off (roadmap 366), after the
        // heal above has put the slice back out of it.
        QTimer::singleShot(4500, this, [this] { resumeRadeAfterReconnect(); });
        applyLinkSoon(2000);
        // The DX cluster, when it was on or is set to connect by itself
        // (after the radio's status has brought its callsign).
        QTimer::singleShot(3000, this, [this] {
            if (!m_first && m_connected && m_dxState == QLatin1String("off")
                && (m_dxWanted || dxCluster().value(QStringLiteral("autoConnect")).toBool())
                && !dxCallsign().isEmpty()) {
                connectDxCluster();
            }
        });
        emit transmitStateChanged();
        emit rfPowerChanged();
        emit tuneStateChanged();
        emit txFilterChanged();
        emit eqChanged();
        emit profilesChanged();
        emit atuChanged();
        emit txAudioChanged();
        emit cwChanged();
        updateCwDecoder();
        updateRttyDecoder();
        updateMicCheck();
        updateParkSpotPolling();
        m_mainFanTimer.start();
        refreshMainFan();
        return;
    }
    stopTransmit(QStringLiteral("radio disconnected"));
    updateParkSpotPolling();
    updateCwDecoder();
    updateRttyDecoder();
    m_mainFanTimer.stop();
    refreshMainFan();
    if (m_wanActive && !m_wanUserDisconnect) {
        qCInfo(lcMobile) << "remote session dropped; reconnecting";
        m_wanReconnectTimer.start();
    } else {
        m_wanActive = false;
    }
    m_micCheckOpen = false;
    m_voxMicOpen = false;
    stopDeviceMicrophoneCapture(true);
    // Roadmap 537: a link lost in the background reconnected without
    // Android's foreground service (starting one from there is refused), and
    // Android then starved the app until it dropped again. The service stays
    // while the app tries again by itself, at most 10 minutes from the drop:
    // it holds the processor and the Wi-Fi awake, and the radio may be off.
    const bool retrying = (m_wanActive && m_wanReconnectTimer.isActive()) || m_session.radioModel().reconnectsByItself();
    if (retrying && wasConnected) {
        m_serviceHoldTimer.start(10 * 60 * 1000);
    } else if (!retrying) {
        m_serviceHoldTimer.stop();
    }
    // A failed try comes here too: it neither ends the time nor renews it.
    // The other radio still plays (413 a): the screen and the service stay.
    if (!m_peer || !m_peer->m_connected) {
        setKeepScreenAwake(false, m_serviceHoldTimer.isActive());
    }
    // Roadmap 539: the DX cluster stays on through the app's own retries. A new
    // login with each reconnect (seven in four minutes, the developer's phone)
    // made the cluster refuse the callsign for minutes.
    if (!m_serviceHoldTimer.isActive()) {
        parkDxCluster();
    } else if (wasConnected) {
        m_dxKeptSince.start();
    }
    stopAudio();
    bindSlice(nullptr);
    bindPan(nullptr);
    // A question about the radio's other station goes with the connection
    // (not the slots-full one, asked after the refused connection closed).
    if (m_stationConflict.value(QStringLiteral("open")).toBool()
        && !m_stationConflict.value(QStringLiteral("wan")).toBool()
        && !m_stationConflict.value(QStringLiteral("full")).toBool()) {
        m_stationConflict.clear();
        emit stationConflictChanged();
    }
    // Retrying a dropped remote session shows as connecting, with Cancel:
    // shown idle, a tap on the radio started a second connect beside the
    // retry (the developer's iPad, 2026-11-16).
    setConnectionState(m_wanActive && m_wanReconnectTimer.isActive() ? QStringLiteral("connecting")
                                                                     : QStringLiteral("idle"));
}

void MobileEngine::startAudio()
{
    // With its retries (and, when they run out, the slower ones of
    // rxOpenFailed): a first opening that failed was final (roadmap 181 b:
    // an iPad reconnected in the background after an interruption, the
    // play-and-record session not yet allowed, and stayed silent until the
    // app came to the front).
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio] { audio->restartRxSoon(); }, Qt::QueuedConnection);
}

void MobileEngine::stopAudio()
{
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio] { audio->stopRxStream(); }, Qt::QueuedConnection);
}

void MobileEngine::wireRxAudio()
{
    for (const QMetaObject::Connection& c : std::as_const(m_rxAudioConnections)) {
        disconnect(c);
    }
    m_rxAudioConnections.clear();

    RadioModel& rm = m_session.radioModel();
    IRadioBackend* backend = rm.backend();
    if (!backend) {
        return;
    }
    // Exactly one RX source per backend: seam audio for backends that own it
    // (including the demo, whose PanadapterStream carries a different scene),
    // otherwise the Flex stream's decoded PCM. Both would sum at the sink.
    if (backend->ownsRxAudio()) {
        m_rxAudioConnections.append(connect(&rm, &RadioModel::backendAudioFrameReady,
                                            m_audio, &AudioEngine::feedPcmFrame));
    } else if (PanadapterStream* ps = rm.panStream()) {
        m_rxAudioConnections.append(connect(ps, &PanadapterStream::pcmFrameReady,
                                            m_audio, &AudioEngine::feedPcmFrame));
    }
}

void MobileEngine::setRxAudioTestSink(std::function<void(const QByteArray&, int)> sink)
{
    // The receive audio after the app's own DSP (beat cancel among it), as
    // the speaker gets it: the automation bridge's post-DSP tap.
    disconnect(m_rxAudioTestConnection);
    m_rxAudioTestSink = std::move(sink);
    if (m_rxAudioTestSink) {
        m_rxAudioTestConnection = connect(m_audio, &AudioEngine::receivePresentationPostDspAudioReady, this,
                                          [this](const QString& source, const QString&, const QByteArray& pcm,
                                                 int sampleRate, int channels) {
                                              if (m_rxAudioTestSink && source == QLatin1String("flex") && channels == 2) {
                                                  m_rxAudioTestSink(pcm, sampleRate);
                                              }
                                          });
    }
}

void MobileEngine::onSliceAdded(SliceModel* slice)
{
    // Roadmap 349 (the user's OnePlus, beta 139): a tune the tuning lock
    // refused said nothing; the FTx band buttons seemed dead while the open
    // Controls panel covered the padlock. The display's notice says it, over
    // the panel too (once in 2 s: a drag refuses many tunes).
    connect(slice, &SliceModel::tuneBlockedByLock, this, [this, s = QPointer<SliceModel>(slice)] {
        if (!s || (m_lockNoticeClock.isValid() && m_lockNoticeClock.elapsed() < 2000)) {
            return;
        }
        m_lockNoticeClock.start();
        qCInfo(lcMobile).noquote() << "tune refused: slice" << s->letter() << "has its tuning lock on";
        setLastError(tr("Slice %1's tuning lock is on: tap the padlock to tune.").arg(s->letter()));
    });
    // Roadmap 457: a repeater direction without its TX offset is mended.
    connect(slice, &SliceModel::repeaterOffsetDirChanged, this, [this] { scheduleRepeaterFix(400); });
    connect(slice, &SliceModel::fmRepeaterOffsetFreqChanged, this, [this] { scheduleRepeaterFix(400); });
    connect(slice, &SliceModel::txOffsetFreqChanged, this, [this] { scheduleRepeaterFix(400); });
    connect(slice, &SliceModel::modeChanged, this, [this] { scheduleRepeaterFix(400); });
    // FT8 / FT4 follow the TX slice.
    connect(slice, &SliceModel::txSliceChanged, this, &MobileEngine::updateDigiSlice);
    // Roadmap 346: a slice that comes while decoding has lost its own (the
    // slices made again) may be the TX slice from its first status on, with
    // no change signalled: bound once its status is in. Without it the mode
    // watch was gone, and FT8 went on in LSB after a band memory (the
    // user's OnePlus, beta 138: the TX / RX marks stayed, PTT stayed hidden).
    QTimer::singleShot(600, this, [this] {
        if (digiRunning() && !m_digiSlice) {
            updateDigiSlice();
        }
    });
    // Digital max (roadmap 37): the TX slice into or out of a digital mode.
    connect(slice, &SliceModel::txSliceChanged, this, &MobileEngine::checkDigitalMax);
    connect(slice, &SliceModel::modeChanged, this, &MobileEngine::checkDigitalMax);
    // Any audible slice's mode or mute decides whether BC may run.
    connect(slice, &SliceModel::modeChanged, this, &MobileEngine::applyBeatCancel);
    connect(slice, &SliceModel::audioMuteChanged, this, &MobileEngine::applyBeatCancel);
    connect(slice, &SliceModel::modeChanged, this, &MobileEngine::dspChanged);
    connect(slice, &SliceModel::audioMuteChanged, this, &MobileEngine::dspChanged);
    // The split's TX slice: same mode as the RX slice, muted (the RX slice
    // is what you listen to), transmits, and gets focus to tune the offset.
    if (m_splitPending && slice->sliceId() != m_splitRxId) {
        m_splitPending = false;
        m_splitTxId = slice->sliceId();
        if (SliceModel* rx = m_session.radioModel().slice(m_splitRxId); rx && slice->mode() != rx->mode()) {
            slice->setMode(rx->mode());
        }
        slice->setAudioMute(true);
        slice->setTxSlice(true);
        qCInfo(lcMobile) << "split on: RX slice" << m_splitRxId << "TX slice" << m_splitTxId
                         << "at" << slice->frequency();
        QMetaObject::invokeMethod(this, [this, id = m_splitTxId] { selectSlice(id); }, Qt::QueuedConnection);
    }
    connect(slice, &SliceModel::activeChanged, this, [this](bool) { selectActiveSlice(); });
    for (auto signal : {&SliceModel::frequencyChanged}) {
        connect(slice, signal, this, &MobileEngine::slicesChanged);
    }
    connect(slice, &SliceModel::modeChanged, this, &MobileEngine::slicesChanged);
    connect(slice, &SliceModel::txSliceChanged, this, &MobileEngine::slicesChanged);
    connect(slice, &SliceModel::letterChanged, this, &MobileEngine::slicesChanged);
    connect(slice, &SliceModel::detachedChanged, this, [this, slice](bool detached) {
        qCInfo(lcMobile).noquote() << QStringLiteral("slice %1 %2 its panadapter (%3 MHz, %4)")
                                          .arg(slice->letter(), detached ? QStringLiteral("outside") : QStringLiteral("inside"))
                                          .arg(slice->frequency(), 0, 'f', 6)
                                          .arg(BandSettings::bandForFrequency(slice->frequency()));
        emit slicesChanged();
        emit digiChanged();
    });
    // The slice a panadapter of its own was asked for (roadmap 92): its pan
    // is known once its status has come.
    if (m_ownPanMove) {
        QTimer::singleShot(300, this, [this, id = slice->sliceId()] {
            SliceModel* s = m_session.radioModel().slice(id);
            if (s && m_ownPanMove && !m_ownPanMove->newPanId.isEmpty() && s->panId() == m_ownPanMove->newPanId) {
                ownPanSliceArrived(s);
            }
        });
    }
    connect(slice, &SliceModel::audioGainChanged, this, &MobileEngine::slicesChanged);
    connect(slice, &SliceModel::audioPanChanged, this, &MobileEngine::slicesChanged);
    connect(slice, &SliceModel::audioMuteChanged, this, &MobileEngine::slicesChanged);
    emit slicesChanged();
    selectActiveSlice();
}

void MobileEngine::selectActiveSlice()
{
    const QList<SliceModel*> slices = m_session.radioModel().slices();
    SliceModel* chosen = nullptr;
    for (SliceModel* s : slices) {
        if (s->isActive()) {
            chosen = s;
            break;
        }
    }
    // With no active slice, stay on the current one rather than jumping.
    if (!chosen && m_slice && slices.contains(m_slice.data())) {
        chosen = m_slice;
    }
    if (!chosen && !slices.isEmpty()) {
        chosen = slices.first();
    }
    if (chosen != m_slice) {
        bindSlice(chosen);
    }
    PanadapterModel* pan = chosen ? m_session.radioModel().panadapter(chosen->panId()) : nullptr;
    qCDebug(lcMobile) << "selectActiveSlice slices" << slices.size() << "chosen"
                      << (chosen ? chosen->sliceId() : -1) << "pan" << (chosen ? chosen->panId() : QString())
                      << "found" << (pan != nullptr) << "pans" << m_session.radioModel().panadapters().size();
    if (pan != m_pan) {
        bindPan(pan);
    }
}

// The radio a kept slice belongs to: its serial, or for a radio connected
// to by its address (no serial known then) that address.
QString MobileEngine::sliceRadioId() const
{
    const QString serial = m_session.radioModel().serial();
    return !serial.isEmpty() ? serial : m_lastTarget.isEmpty() ? QString() : QStringLiteral("address ") + m_lastTarget;
}

bool MobileEngine::sliceFollowsMe() const
{
    return AppSettings::instance().value(QStringLiteral("MobileSliceFollowsMe"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

void MobileEngine::setSliceFollowsMe(bool on)
{
    if (on == sliceFollowsMe()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileSliceFollowsMe"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "slice follows me:" << (on ? "on" : "off");
    emit sliceFollowsMeChanged();
}

qint64 MobileEngine::lostSliceAgeMs() const
{
    return m_lostSliceAtMs > 0 ? QDateTime::currentMSecsSinceEpoch() - m_lostSliceAtMs : -1;
}

bool MobileEngine::lostSliceWanted() const
{
    if (m_lostSlice.mhz <= 0.0 || m_lostSliceAtMs <= 0 || m_lostSlice.radio.isEmpty()) {
        return false;
    }
    // Another radio's last slice follows only with Slice follows me (408),
    // and only on HF and 6 m, which every FLEX has (an XVTR's band would
    // not be there): otherwise this radio keeps its own.
    if (m_lostSlice.radio != sliceRadioId() && !(sliceFollowsMe() && m_lostSlice.mhz <= 54.0)) {
        return false;
    }
    // A clock set back gives a negative age: not put back then.
    const qint64 age = lostSliceAgeMs();
    return age >= 0 && age < kLostSliceKeepMs;
}

void MobileEngine::saveLastSlice(const SliceState& slice)
{
    if (m_first || slice.mhz <= 0.0 || slice.radio.isEmpty()) {
        return;
    }
    const qint64 at = m_lostSliceAtMs > 0 && &slice == &m_lostSlice ? m_lostSliceAtMs : QDateTime::currentMSecsSinceEpoch();
    const QString value = QStringList{QString::number(slice.mhz, 'f', 6), slice.mode, QString::number(slice.lo),
                                      QString::number(slice.hi), slice.radio, QString::number(at)}
                              .join(QLatin1Char('|'));
    AppSettings::instance().setValue(QStringLiteral("MobileLastSlice"), value);
    AppSettings::instance().save();
}

void MobileEngine::loadLastSlice()
{
    const QStringList v = AppSettings::instance().value(QStringLiteral("MobileLastSlice")).toString().split(QLatin1Char('|'));
    if (v.size() != 6 || v.at(0).toDouble() <= 0.0 || v.at(4).isEmpty() || v.at(5).toLongLong() <= 0) {
        return;
    }
    m_lostSlice = {v.at(0).toDouble(), v.at(1), v.at(2).toInt(), v.at(3).toInt(), v.at(4)};
    m_lostSliceAtMs = v.at(5).toLongLong();
    qCInfo(lcMobile).noquote() << "slice recovery: the last session's slice from the settings:" << QString::number(m_lostSlice.mhz, 'f', 6)
                               << m_lostSlice.mode << QString::number(lostSliceAgeMs() / 60000) << "min ago";
}

void MobileEngine::testLostSlice(double mhz, const QString& mode)
{
    m_testLostSlice = {mhz, mode.toUpper(), 0, 0, QString()};
    qCInfo(lcMobile).noquote() << "slice recovery (test): the next lost session's slice will be" << QString::number(mhz, 'f', 6) << mode;
}

void MobileEngine::noteSliceState()
{
    if (m_slice && m_slice->frequency() > 0.0) {
        m_sliceNow = {m_slice->frequency(), m_slice->mode(), m_slice->filterLow(), m_slice->filterHigh(), sliceRadioId()};
    }
}

void MobileEngine::testSliceRecovery()
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !m_slice) {
        return;
    }
    // As when a session ends: the slice as it was kept, then no slice.
    m_lostSlice = m_sliceNow;
    m_lostSliceAtMs = QDateTime::currentMSecsSinceEpoch();
    qCInfo(lcMobile) << "slice recovery (test): removing this app's slice and pan";
    m_sliceRecoveryTried = true;
    m_sliceRecoveryPending = true;
    // The radio itself told to drop the slices (removeSlice keeps the last
    // one), so the new pan comes with none, as when the radio refused it.
    for (SliceModel* s : rm.slices()) {
        rm.sendCommand(QStringLiteral("slice remove %1").arg(s->sliceId()));
    }
    QTimer::singleShot(800, this, [this] {
        RadioModel& r = m_session.radioModel();
        const QList<PanadapterModel*> pans = r.panadapters();
        for (PanadapterModel* pan : pans) {
            r.removePanadapter(pan->panId());
        }
        QTimer::singleShot(800, this, [this] { m_session.radioModel().createPanadapter(); });
    });
}

void MobileEngine::bindSlice(SliceModel* slice)
{
    for (const QMetaObject::Connection& c : std::as_const(m_sliceConnections)) {
        disconnect(c);
    }
    m_sliceConnections.clear();
    if (slice) {
        m_lastSliceOnPan.insert(slice->panId(), slice->sliceId());  // roadmap 269: focusPan
    }
    // Where the slice the app now uses is: after a reconnect the log shows
    // whether it is the one from before (the developer's iPad, build 181: a
    // new pan and slice from the radio's own memory, on 80 m as before).
    if (slice && slice != m_slice) {
        qCInfo(lcMobile).noquote() << "slice" << slice->letter() << "in use:"
                                   << QString::number(slice->frequency(), 'f', 6) << slice->mode()
                                   << QStringLiteral("%1..%2 Hz").arg(slice->filterLow()).arg(slice->filterHigh())
                                   << "on pan" << slice->panId();
    }
    m_slice = slice;
    bindAdaptiveSlice(slice);  // roadmap 382
    if (slice && std::exchange(m_restoreLostSlice, false)) {
        const SliceState lost = m_lostSlice;
        const bool there = std::abs(slice->frequency() - lost.mhz) < 1e-6 && slice->mode() == lost.mode
            && (lost.hi <= lost.lo || (slice->filterLow() == lost.lo && slice->filterHigh() == lost.hi));
        if (there) {
            qCInfo(lcMobile).noquote() << "slice recovery: the slice is where it was already";
        } else {
            qCInfo(lcMobile).noquote() << "slice recovery: back to" << QString::number(lost.mhz, 'f', 6) << lost.mode
                                       << QStringLiteral("%1..%2 Hz").arg(lost.lo).arg(lost.hi);
        }
        // A slice of the radio's own memory after a reconnect gets its first
        // status while the connection is still being set up: a tune sent at
        // once was written over by it in the app (the radio itself had
        // moved; roadmap 235's test). So it waits 1.5 s, and is checked
        // 2.5 s later and made once more if the slice is not there.
        const bool made = m_restoreMadeSlice;
        m_restoreMadeSlice = false;
        const auto putBack = [this, lost] {
            if (!m_slice) {
                return;
            }
            if (!lost.mode.isEmpty() && m_slice->mode() != lost.mode) {
                setMode(lost.mode);
            }
            if (lost.hi > lost.lo) {
                m_slice->setFilterWidth(lost.lo, lost.hi);
            }
            tuneToCentred(lost.mhz);
        };
        QTimer::singleShot(made ? 300 : 1500, this, [this, lost, there, putBack] {
            if (!m_slice || there) {
                return;
            }
            putBack();
            QTimer::singleShot(2500, this, [this, lost, putBack] {
                if (m_slice && (std::abs(m_slice->frequency() - lost.mhz) > 1e-6 || (!lost.mode.isEmpty() && m_slice->mode() != lost.mode))) {
                    qCInfo(lcMobile).noquote() << "slice recovery: not there yet (" << QString::number(m_slice->frequency(), 'f', 6)
                                               << m_slice->mode() << "): put back once more";
                    putBack();
                }
            });
        });
    }
    bindAgcAutoSlice();
    planRegionNow();
    applyBeatCancel();
    emit fmChanged();
    emit digiChanged();  // the FTx tab's FT8 / FT4 and bands are the active slice's
    if (slice) {
        noteSliceState();
        m_sliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, &MobileEngine::noteSliceState));
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::noteSliceState));
        m_sliceConnections.append(connect(slice, &SliceModel::filterChanged, this, &MobileEngine::noteSliceState));
        m_sliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, &MobileEngine::frequencyChanged));
        // Centre lock (359): tuned from anywhere (the knob, a spot, CAT, the
        // radio itself), the display follows the slice to its middle. Queued,
        // so it comes after a tune path's own pan move (direct entry centres
        // the passband: 1.5 kHz off in DIGU when this ran first).
        m_sliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, [this] { applyCentreLock(); },
                                          Qt::QueuedConnection));
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::modeChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, &MobileEngine::followBandPlanMode));
        m_sliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, &MobileEngine::noteCentreChange));
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::noteCentreChange));
        m_sliceConnections.append(connect(slice, &SliceModel::filterChanged, this, &MobileEngine::noteCentreChange));
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::notePlanModeChoice));
        m_sliceConnections.append(connect(slice, &SliceModel::fmToneModeChanged, this, &MobileEngine::fmChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::fmToneValueChanged, this, &MobileEngine::fmChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::repeaterOffsetDirChanged, this, &MobileEngine::fmChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::fmRepeaterOffsetFreqChanged, this, &MobileEngine::fmChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::lockedChanged, this, &MobileEngine::lockedChanged));
        for (auto sig : {&SliceModel::recordOnChanged, &SliceModel::playOnChanged, &SliceModel::playEnabledChanged}) {
            m_sliceConnections.append(connect(slice, sig, this, &MobileEngine::recordPlayChanged));
        }
        // The radio's play=0 at the recording's end ends TX Playback.
        m_sliceConnections.append(connect(slice, &SliceModel::playOnChanged, this, [this](bool on) {
            if (!on && m_txPlaybackOn) {
                stopTxPlayback(QStringLiteral("the recording ended"));
            }
        }));
        m_sliceConnections.append(connect(slice, &SliceModel::tuneBlockedByLock, this, &MobileEngine::tuneBlocked));
        // The preset set changes with the mode.
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::filterChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::modeListChanged, this, &MobileEngine::modesChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::audioGainChanged, this, &MobileEngine::afGainChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::audioMuteChanged, this, &MobileEngine::mutedChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::filterChanged, this, &MobileEngine::filterChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::nrChanged, this, &MobileEngine::dspChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::nbChanged, this, &MobileEngine::dspChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::anfChanged, this, &MobileEngine::dspChanged));
        for (auto sig : {&SliceModel::nrlChanged, &SliceModel::nrsChanged, &SliceModel::rnnChanged,
                         &SliceModel::nrfChanged, &SliceModel::anflChanged, &SliceModel::anftChanged,
                         &SliceModel::apfChanged}) {
            m_sliceConnections.append(connect(slice, sig, this, &MobileEngine::dspChanged));
        }
        for (auto sig : {&SliceModel::nrLevelChanged, &SliceModel::nbLevelChanged, &SliceModel::anfLevelChanged,
                         &SliceModel::apfLevelChanged, &SliceModel::nrlLevelChanged, &SliceModel::nrsLevelChanged,
                         &SliceModel::nrfLevelChanged, &SliceModel::anflLevelChanged,
                         &SliceModel::nrsLevelMaximumChanged}) {
            m_sliceConnections.append(connect(slice, sig, this, &MobileEngine::dspChanged));
        }
        // The DSP set changes with the mode (APF in CW, none of the 8000s in FM).
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::dspChanged));
        // Beat cancel only on voice: it would notch CW and data tones.
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::applyBeatCancel));
        m_sliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::applyModeAgc));
        // A band change brings the band's own AGC from the radio after ours.
        m_sliceConnections.append(connect(slice, &SliceModel::agcModeChanged, this, &MobileEngine::applyModeAgc));
        m_sliceConnections.append(connect(slice, &SliceModel::agcModeChanged, this, &MobileEngine::dspChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::agcThresholdChanged, this, &MobileEngine::dspChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::stepChanged, this, &MobileEngine::stepChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::ritChanged, this, &MobileEngine::ritXitChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::xitChanged, this, &MobileEngine::ritXitChanged));
        // Split by XIT reads this slice's XIT: SPLIT follows it.
        m_sliceConnections.append(connect(slice, &SliceModel::xitChanged, this, [this] {
            if (splitMethod() == QLatin1String("xit")) emit slicesChanged();
        }));
        m_sliceConnections.append(connect(slice, &SliceModel::squelchChanged, this, &MobileEngine::squelchChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::rxAntennaChanged, this, &MobileEngine::antennaChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::txAntennaChanged, this, &MobileEngine::antennaChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::rxAntennaListChanged, this, &MobileEngine::antennaChanged));
        m_sliceConnections.append(connect(slice, &SliceModel::txAntennaListChanged, this, &MobileEngine::antennaChanged));
    }
    emit frequencyChanged();
    emit lockedChanged();
    emit recordPlayChanged();
    emit modeChanged();
    emit modesChanged();
    emit afGainChanged();
    emit mutedChanged();
    emit filterChanged();
    emit dspChanged();
    emit stepChanged();
    emit ritXitChanged();
    emit squelchChanged();
    emit antennaChanged();
    emit slicesChanged();
}

void MobileEngine::bindPan(PanadapterModel* pan)
{
    for (const QMetaObject::Connection& c : std::as_const(m_panConnections)) {
        disconnect(c);
    }
    m_panConnections.clear();
    m_pan = pan;
    if (pan) {
        // A pan made while the app is away (a reconnect) streams at full
        // speed until told; one left slow by an ended app gets its own back.
        QTimer::singleShot(800, this, &MobileEngine::updateAwayRates);
        // The radio sets the band's own waterfall rate at a band change.
        m_panConnections.append(connect(pan, &PanadapterModel::waterfallLineDurationReported, this,
                                        [this, id = pan->panId()](int rate) {
            if (!m_displayActive && rate > 1) {
                m_awayRates.remove(id);
                QTimer::singleShot(0, this, &MobileEngine::updateAwayRates);
            } else if (m_displayActive && rate == 1) {
                QTimer::singleShot(0, this, &MobileEngine::updateAwayRates);
            }
        }));
        m_panConnections.append(connect(pan, &PanadapterModel::infoChanged, this, &MobileEngine::panGeometryChanged));
        // The band stack moves the view too: centre after it.
        m_panConnections.append(connect(pan, &PanadapterModel::infoChanged, this, &MobileEngine::noteCentreChange));
        m_panConnections.append(connect(pan, &PanadapterModel::rfGainChanged, this, &MobileEngine::rfGainChanged));
        m_panConnections.append(connect(pan, &PanadapterModel::wnbChanged, this, &MobileEngine::dspChanged));
        m_panConnections.append(connect(pan, &PanadapterModel::averageChanged, this, &MobileEngine::panDisplayChanged));
        m_panConnections.append(connect(pan, &PanadapterModel::fpsReported, this, &MobileEngine::panDisplayChanged));
        m_panConnections.append(connect(pan, &PanadapterModel::waterfallLineDurationChanged, this,
                                        &MobileEngine::panDisplayChanged));
        m_panConnections.append(connect(pan, &PanadapterModel::bandZoomChanged, this, &MobileEngine::panDisplayChanged));
        // A band change restores the band's stored dBm scale: put ours back.
        m_panConnections.append(connect(pan, &PanadapterModel::levelChanged, this, [this, id = pan->panId()] {
            QTimer::singleShot(300, this, [this, id] { ensurePanDbmRange(id); });
        }));
        m_panConnections.append(connect(pan, &PanadapterModel::rfGainInfoChanged, this, &MobileEngine::rfGainChanged));
        // Roadmap 269: from a view of its own into focus, the main display
        // takes that view's place, so the pan keeps the width it streams at
        // (sent again at the old place's width, its stream restarted twice).
        if (m_severalPanViews) {
            const int w = m_panViewWidths.value(pan->panId(), m_sentWidthByPan.value(pan->panId()));
            if (w > kHiddenPanPixels) {
                m_panWidth = w;
            }
        }
        // Back to the screen's width if it was sent narrow while hidden.
        sendPanDimensions(pan->panId(), m_narrowPans.remove(pan->panId()));
        if (m_severalPanViews || !m_panViewWidths.isEmpty()) {
            // Once the views have swapped places: the pan leaving focus goes
            // to a view of its own, not narrow.
            QTimer::singleShot(0, this, [this] {
                if (m_pan) {
                    narrowHiddenPans(m_pan->panId());
                }
            });
        } else {
            narrowHiddenPans(pan->panId());
        }
    }
    // Before the geometry: a display that moves to another pan takes that
    // pan's waterfall first (SpectrumItem), then follows its geometry.
    const QString shownId = pan ? pan->panId() : QString();
    if (shownId != m_shownPanId) {
        // A new pan in focus is among the views' pans first, or the page
        // shows one view for a moment (and 3D with it).
        updatePanIds();
        m_shownPanId = shownId;
        emit shownPanChanged();
    }
    emit panGeometryChanged();
    emit rfGainChanged();
}

void MobileEngine::narrowHiddenPans(const QString& shownPanId)
{
    RadioModel& rm = m_session.radioModel();
    if (!rm.usesFlexCommandPlane() || !rm.hasCommandPlane()) {
        return;
    }
    const quint32 ours = rm.ourClientHandle();
    for (PanadapterModel* p : rm.panadapters()) {
        const QString id = p->panId();
        // Roadmap 269: nor one a view of its own shows.
        if (id == shownPanId || m_narrowPans.contains(id) || m_panViewWidths.contains(id)
            || (ours != 0 && !p->ownedByClient(ours))) {
            continue;
        }
        rm.sendCommand(QStringLiteral("display pan set %1 xpixels=%2 ypixels=%3").arg(id).arg(kHiddenPanPixels).arg(kPanYPixels));
        m_narrowPans.insert(id);
        m_sentWidthByPan.insert(id, kHiddenPanPixels);
        if (m_sentPanId == id) {
            m_sentPanId.clear();  // shown again: its width is sent again
        }
        qCInfo(lcMobile) << "pan" << id << "not shown: sent" << kHiddenPanPixels << "px wide";
    }
}

void MobileEngine::setPanPixels(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    // The radio takes only the width (the height encoding is fixed).
    const bool widthChanged = width != m_panWidth;
    m_panWidth = width;
    m_panHeight = height;
    if (!widthChanged) {
        return;
    }
    // Each new width restarts the radio's FFT stream at the new geometry, so
    // only a size that has held for a moment is sent; layout settling and
    // rotation produce bursts of intermediate sizes.
    m_panPixelsTimer.start();
}

void MobileEngine::sendPanDimensions(const QString& panId, bool force)
{
    RadioModel& rm = m_session.radioModel();
    // Roadmap 269: a pan a view not in focus shows, at that view's width.
    const bool shown = m_pan && m_pan->panId() == panId;
    const bool inView = m_panViewWidths.contains(panId) && !shown;
    // A pan sent narrow and not shown stays narrow when the radio asks
    // again (it took the screen's width before).
    const int width = inView ? m_panViewWidths.value(panId)
                             : (!shown && m_narrowPans.contains(panId) ? kHiddenPanPixels : m_panWidth);
    if (panId.isEmpty() || width <= 0 || m_panHeight <= 0 || !rm.panadapter(panId)) {
        return;
    }
    // The radio's pan and waterfall both report the reset in one go, which
    // asked twice: the same size within half a second is sent once. Kept
    // per pan: a pan streaming at this width already is not sent again.
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool same = m_sentWidthByPan.value(panId) == width;
    if (same && (!force || (panId == m_sentPanId && nowMs - m_sentPanSizeMs < 500))) {
        ensurePanDbmRange(panId);
        return;
    }
    m_sentPanId = panId;
    m_sentPanWidth = width;
    m_sentPanSizeMs = nowMs;
    m_sentWidthByPan.insert(panId, width);
    // Self-shaping backends take the width through the seam; the
    // xpixels/ypixels text is the Flex command-plane contract.
    // ypixels sets only the FFT's vertical resolution (the view scales the
    // dBm values itself), so it stays fixed at kPanYPixels.
    const int yPixels = kPanYPixels;
    if (!rm.requestLocalPanPixelWidth(panId, width) && rm.hasCommandPlane()) {
        rm.sendCommand(QStringLiteral("display pan set %1 xpixels=%2 ypixels=%3")
                           .arg(panId).arg(width).arg(yPixels));
    }
    if (inView) {
        qCInfo(lcMobile) << "pan" << panId << "in a view of its own: sent" << width << "px wide";
    }
    ensurePanDbmRange(panId);
}

void MobileEngine::ensurePanDbmRange(const QString& panId)
{
    // The radio keeps a dBm scale per band and restores it on a band change
    // (160 m came back at -112..-17 dBm, pinning 96 % of the bins flat), so
    // the app's wide scale goes back whenever the pan reports another one.
    // At most every 2 s, so a client that insists cannot start a tug of war.
    RadioModel& rm = m_session.radioModel();
    const PanadapterModel* pan = rm.panadapter(panId);
    if (!pan || !rm.hasCommandPlane()
        || (std::abs(pan->minDbm() - kPanMinDbm) <= 0.5f && std::abs(pan->maxDbm() - kPanMaxDbm) <= 0.5f)) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 last = m_lastDbmRangeSendMs.value(panId);
    if (now - last < 2000) {
        // Too soon after the last write: look again once the 2 s have passed.
        if (!m_dbmRangeRetryPending.contains(panId)) {
            m_dbmRangeRetryPending.insert(panId);
            QTimer::singleShot(2050 - (now - last), this, [this, panId] {
                m_dbmRangeRetryPending.remove(panId);
                ensurePanDbmRange(panId);
            });
        }
        return;
    }
    m_lastDbmRangeSendMs.insert(panId, now);
    qCInfo(lcMobile).noquote() << QStringLiteral("pan dBm scale %1..%2 -> %3..%4")
                                      .arg(pan->minDbm(), 0, 'f', 0).arg(pan->maxDbm(), 0, 'f', 0)
                                      .arg(kPanMinDbm, 0, 'f', 0).arg(kPanMaxDbm, 0, 'f', 0);
    rm.sendCommand(QStringLiteral("display pan set %1 min_dbm=%2 max_dbm=%3")
                       .arg(panId)
                       .arg(static_cast<double>(kPanMinDbm), 0, 'f', 2)
                       .arg(static_cast<double>(kPanMaxDbm), 0, 'f', 2));
}

double MobileEngine::frequencyMhz() const
{
    return m_slice ? m_slice->frequency() : 0.0;
}

void MobileEngine::setFrequencyMhz(double mhz)
{
    if (m_slice && mhz > 0.0) {
        m_slice->setFrequency(mhz);
    }
}

QString MobileEngine::mode() const
{
    return m_slice ? m_slice->mode() : QString();
}

void MobileEngine::setMode(const QString& mode)
{
    if (m_slice && mode != m_slice->mode()) {
        // Out of DIGU / DIGL RADE has nothing to decode; off first, which
        // also unmutes the slice.
        if (mode != QLatin1String("DIGU") && mode != QLatin1String("DIGL")) {
            stopRadeBeforeLeaving("mode change");
        }
        if (mode == m_slice->mode()) {
            return;  // RADE's own restore already set it
        }
        armModeAgc();
        m_slice->setMode(mode);
    }
}

QStringList MobileEngine::modes() const
{
    if (!m_slice) {
        return {};
    }
    const QStringList preferred{QStringLiteral("LSB"), QStringLiteral("USB"), QStringLiteral("CW"),
                                QStringLiteral("AM"), QStringLiteral("FM"), QStringLiteral("DIGU")};
    const QStringList available = m_slice->modeList();
    if (available.isEmpty()) {
        return preferred;
    }
    // The common modes first, then whatever else the radio offers in its own
    // order (DIGL, SAM, NFM, RTTY, and waveform modes such as FreeDV's FDVU/FDVL).
    QStringList result;
    for (const QString& m : preferred) {
        if (available.contains(m)) {
            result.append(m);
        }
    }
    for (const QString& m : available) {
        if (!result.contains(m)) {
            result.append(m);
        }
    }
    return result;
}

double MobileEngine::afGain() const
{
    return m_slice ? m_slice->audioGain() : 0.0;
}

void MobileEngine::setAfGain(double gain)
{
    if (m_slice) {
        m_slice->setAudioGain(static_cast<float>(std::clamp(gain, 0.0, 100.0)));
        noteSliceGain(m_slice, std::clamp(gain, 0.0, 100.0));
    }
}

bool MobileEngine::muted() const
{
    return m_slice && sliceMuted(m_slice);
}

bool MobileEngine::sliceMuted(const SliceModel* s) const
{
    return radeActive() && s->sliceId() == m_radeSliceId ? m_radeSpeechMuted : s->audioMute();
}

void MobileEngine::muteSlice(SliceModel* s, bool muted)
{
    if (!radeActive() || s->sliceId() != m_radeSliceId) {
        s->setAudioMute(muted);
        return;
    }
    if (muted != m_radeSpeechMuted) {
        m_radeSpeechMuted = muted;
        setRadeSpeechLevel();
        emit mutedChanged();
        emit slicesChanged();
    }
}

// As loud as the slice's own volume would play it.
void MobileEngine::setRadeSpeechLevel()
{
    const SliceModel* s = m_session.radioModel().slice(m_radeSliceId);
    m_radeSpeechLevel->store(m_radeSpeechMuted ? 0.0f : s ? std::clamp(s->audioGain() / 100.0f, 0.0f, 1.0f) : 1.0f);
}

bool MobileEngine::showDemoRadio() const
{
    return AppSettings::instance().value(QStringLiteral("MobileShowDemoRadio"), QStringLiteral("True")).toString()
        == QLatin1String("True");
}

void MobileEngine::setShowDemoRadio(bool on)
{
    if (on != showDemoRadio()) {
        AppSettings::instance().setValue(QStringLiteral("MobileShowDemoRadio"), on ? QStringLiteral("True") : QStringLiteral("False"));
        AppSettings::instance().save();
        qCInfo(lcMobile) << "demo radio" << (on ? "shown" : "hidden");
        emit showDemoRadioChanged();
    }
}

int MobileEngine::lanRadioCount() const
{
    int n = 0;
    for (int row = 0; row < m_radios.rowCount(); ++row) {
        if (m_radios.radioAt(row)->transport != QLatin1String("sim")) {
            ++n;
        }
    }
    return n;
}

void MobileEngine::setBigButtons(bool on)
{
    if (on == m_bigButtons) {
        return;
    }
    m_bigButtons = on;
    qCInfo(lcMobile) << "Big buttons" << (on ? "on" : "off");
    emit bigButtonsChanged();
}

// Roadmap 289 (Peter W2JV): Big buttons with a VFO knob in place of − and +,
// stored on this device.
bool MobileEngine::bigKnob() const
{
    return AppSettings::instance().value(QStringLiteral("MobileBigKnob")).toString() == QLatin1String("1");
}

void MobileEngine::setBigKnob(bool on)
{
    if (on == bigKnob()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileBigKnob"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "Big buttons tune with" << (on ? "the VFO knob" : "- and +");
    emit bigButtonsChanged();
}

void MobileEngine::setMuted(bool muted)
{
    if (m_slice) {
        muteSlice(m_slice, muted);
    }
}

QString MobileEngine::sMeterText() const
{
    if (m_sMeterDbm <= kS9Dbm) {
        const int s = std::max(0, static_cast<int>(std::lround(9.0 + (m_sMeterDbm - kS9Dbm) / kDbPerSUnit)));
        return QStringLiteral("S%1  %2 dBm").arg(s).arg(m_sMeterDbm, 0, 'f', 0);
    }
    return QStringLiteral("S9+%1  %2 dBm").arg(std::lround(m_sMeterDbm - kS9Dbm)).arg(m_sMeterDbm, 0, 'f', 0);
}

double MobileEngine::panCenterMhz() const
{
    if (!m_pan) {
        return 0.0;
    }
    // While a drag moves the view, show where it is going, not the radio's
    // last echo, so the waterfall and markers follow the finger at once
    // (as SpectrumWidget's pan-drag preview does).
    if (m_panPreviewUntilMs > QDateTime::currentMSecsSinceEpoch()) {
        return m_panPreviewMhz;
    }
    return m_pan->centerMhz();
}

double MobileEngine::panBandwidthMhz() const
{
    return m_pan ? m_pan->bandwidthMhz() : 0.0;
}

bool MobileEngine::operateKey(int key, int modifiers, bool autoRepeat)
{
    int memory = -1;
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12) {
        memory = key - Qt::Key_F1;
    } else if ((modifiers & Qt::ControlModifier) && key >= Qt::Key_0 && key <= Qt::Key_9) {
        memory = key == Qt::Key_0 ? 9 : key - Qt::Key_1;
    }
    if (memory < 0 && key != Qt::Key_Escape) {
        return false;
    }
    // A repeating macro ends at any key (an F-key then starts its own).
    if (!autoRepeat) {
        cancelMacroRepeat(QStringLiteral("a key"));
        // Which key came and where it goes (a Mac's keys from Ulanzi Studio:
        // whether they arrive at all).
        const QObject* focus = QGuiApplication::focusObject();
        qCInfo(lcMobile).noquote() << "key" << (key == Qt::Key_Escape ? QStringLiteral("Esc") : QStringLiteral("F%1").arg(memory + 1))
                                   << (key == Qt::Key_Escape ? QStringLiteral("stops the keyers")
                                       : cwMode() ? QStringLiteral("-> CW memory")
                                       : textModeActive() ? QStringLiteral("-> Digi macro") : QStringLiteral("-> voice keyer"))
                                   << "from" << (focus ? QString::fromLatin1(focus->metaObject()->className()) : QStringLiteral("none"));
    }
    // A held key's auto-repeat is taken and does nothing (roadmap 120): it
    // started the voice keyer's slot again and again (Rob Metallo VA3MET's
    // F400, whose PTT key is F2: one long press sent 32 playback starts), and
    // would queue a CW memory or a Digi macro the same way.
    if (autoRepeat) {
        return true;
    }
    if (key == Qt::Key_Escape) {
        stopCwx();
        dvkStop();
        stopTextTx();
    } else if (cwMode()) {
        sendCwMemory(memory);
    } else if (textModeActive()) {
        if (memory < 8) {
            sendTextMacro(memory);
        }
    } else {
        dvkPlay(memory + 1);
    }
    return true;
}

void MobileEngine::holdBackgroundTime()
{
    // Asked each time: one the system let run out is asked for again (the
    // platform side keeps a single one).
    m_backgroundHeld = true;
    setBackgroundTimeHeld(true);
    m_backgroundHoldTimer.start(60000);
}

void MobileEngine::releaseBackgroundTime(int afterMs)
{
    if (!m_backgroundHeld) {
        return;
    }
    if (afterMs > 0) {
        m_backgroundHoldTimer.start(afterMs);
        return;
    }
    m_backgroundHoldTimer.stop();
    m_backgroundHeld = false;
    if (!m_peer || !m_peer->m_backgroundHeld) {
        setBackgroundTimeHeld(false);
    }
}

void MobileEngine::setConnectionState(const QString& state)
{
    if (state != m_connectionState) {
        m_connectionState = state;
        if (state != QLatin1String("idle")) {
            m_disconnectAsked = false;
        }
        qCInfo(lcMobile) << "connection state" << state;
        emit connectionStateChanged();
        // A new connection starts with the Controls drawer closed (it is
        // kept open only across a page built anew while connected).
        if (state != QLatin1String("connected")) {
            setControlsDrawerOpen(false);
        }
        // A connect or reconnect gets time to finish in the background; once
        // up, its receive audio keeps the app running (3 s for it to start).
        if (state == QLatin1String("connecting")) {
            holdBackgroundTime();
        } else if (state == QLatin1String("connected")) {
            releaseBackgroundTime(3000);
        } else {
            releaseBackgroundTime();
        }
        if (state == QLatin1String("connecting")) {
            m_pendingWanConflict.clear();
        } else if (state == QLatin1String("idle") && !m_pendingWanConflict.isEmpty()) {
            askWanStationConflict();
        }
        // Idle with nothing trying again: the app gave the connection up.
        if (state == QLatin1String("idle") && !m_session.radioModel().reconnectsByItself()) {
            endServiceHold("no longer trying to reconnect");
        }
    }
}

void MobileEngine::askWanStationConflict()
{
    const QString serial = m_pendingWanConflict;
    m_pendingWanConflict.clear();
    for (int i = 0; i < m_wanRadios.size(); ++i) {
        const WanRadioInfo& radio = m_wanRadios.at(i);
        const QVariantList clients = wanClients(radio);
        if (radio.serial == serial && !clients.isEmpty()) {
            m_conflictWanIndex = i;
            openStationConflict(true, radio.nickname.isEmpty() ? radio.model : radio.nickname, clients,
                                m_registrationFull);
            return;
        }
    }
    qCInfo(lcMobile) << "station conflict: SmartLink lists no stations on the radio, nothing to ask";
}

void MobileEngine::logAtuCycle(const TransmitModel& t, int endStatus)
{
    // Roadmap 491: one line per ATU cycle, its readings from start to end.
    const char* end = endStatus == int(ATUStatus::Successful) ? "tuned"
        : endStatus == int(ATUStatus::OK) ? "OK"
        : endStatus == int(ATUStatus::FailBypass) ? "failed, bypassed"
        : endStatus == int(ATUStatus::Fail) ? "failed"
        : endStatus == int(ATUStatus::Aborted) ? "aborted" : "ended";
    const double secs = m_atuCycleStartMs > 0 ? (QDateTime::currentMSecsSinceEpoch() - m_atuCycleStartMs) / 1000.0 : 0.0;
    // The first and last readings near the cycle's full power: the antenna
    // as first measured, and the match the ATU left.
    double peakW = 0.0;
    for (const QPointF& p : std::as_const(m_atuSamples)) {
        peakW = std::max(peakW, p.x());
    }
    double first = 0.0, last = 0.0;
    for (const QPointF& p : std::as_const(m_atuSamples)) {
        if (p.x() >= 0.8 * peakW) {
            if (first < 1.0) {
                first = p.y();
            }
            last = p.y();
        }
    }
    const QString readings = first >= 1.0
        ? QStringLiteral("SWR %1 at its start (the antenna as first measured), %2 at its end, %3 W")
              .arg(first, 0, 'f', 2)
              .arg(last, 0, 'f', 2)
              .arg(qRound(peakW))
        : QStringLiteral("no SWR read (no carrier seen: a memory recalled?)");
    qCInfo(lcMobile).noquote() << QStringLiteral("ATU cycle %1: %2 MHz, %3, %4 s%5")
                                      .arg(QLatin1String(end))
                                      .arg(QString::number(t.transmitFreq(), 'f', 6), readings)
                                      .arg(secs, 0, 'f', 1)
                                      .arg(t.memoriesEnabled() ? QStringLiteral(", memories on") : QString());
}

void MobileEngine::setLastError(const QString& error)
{
    // Every notice is announced, even a repeat of the last one: the display
    // shows each as a popup (lastErrorChanged), so a second refusal must
    // show again.
    m_lastError = error;
    // Roadmap 481 (Joe Word N9VX's log): what the user saw is in a sent log
    // too; the same notice again within 2 s (a held key, a repeated tap) once.
    if (!error.isEmpty()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (error != m_lastErrorLogged || now - m_lastErrorLoggedMs > 2000) {
            qCInfo(lcMobile).noquote() << "notice:" << error;
        }
        m_lastErrorLogged = error;
        m_lastErrorLoggedMs = now;
    }
    emit lastErrorChanged();
}

QString MobileEngine::appVersion() const
{
    return QStringLiteral("%1 (%2)").arg(QCoreApplication::applicationVersion(),
                                         QStringLiteral(AETHER_MOBILE_BUILD_NUMBER));
}

QString MobileEngine::manualUrl() const
{
    return QStringLiteral("https://github.com/OH6OKSA/OksaSDR/blob/HEAD/docs/mobile/MANUAL.md");
}

QString MobileEngine::privacyUrl() const
{
    return QStringLiteral("https://github.com/OH6OKSA/OksaSDR/blob/HEAD/mobile/PRIVACY.md");
}

int MobileEngine::cpuCores() const
{
    return std::max(1, QThread::idealThreadCount());
}

QString MobileEngine::networkQuality() const
{
    return m_connected ? m_session.radioModel().networkQuality() : QStringLiteral("Off");
}

int MobileEngine::networkRttMs() const
{
    return m_connected ? m_session.radioModel().lastPingRtt() : 0;
}

QVariantMap MobileEngine::networkDetails()
{
    const RadioModel& rm = m_session.radioModel();
    QVariantMap d;
    d[QStringLiteral("quality")] = networkQuality();
    d[QStringLiteral("rttMs")] = networkRttMs();
    d[QStringLiteral("path")] = remoteSession() ? QStringLiteral("SmartLink (internet)") : QStringLiteral("Local network");
    d[QStringLiteral("radio")] = rm.targetRadioIp();
    d[QStringLiteral("lossPercent")] = rm.packetLossPercent();
    d[QStringLiteral("lossWindowS")] = rm.packetLossWindowSeconds();
    d[QStringLiteral("lossDrops")] = rm.packetLossWindowDrops();
    d[QStringLiteral("lossPackets")] = rm.packetLossWindowPackets();
    d[QStringLiteral("audioGapMs")] = rm.audioPacketGapMs();
    d[QStringLiteral("audioGapMaxMs")] = rm.audioPacketGapMaxMs();
    d[QStringLiteral("jitterMs")] = rm.audioPacketJitterMs();
    d[QStringLiteral("sessionDrops")] = rm.packetDropCount();
    d[QStringLiteral("sessionPackets")] = rm.packetTotalCount();
    QVariantList streams;
    if (rm.hasStreamCategoryStats()) {
        const std::pair<const char*, PanadapterStream::StreamCategory> cats[] = {
            {"Audio", PanadapterStream::CatAudio}, {"FFT", PanadapterStream::CatFFT},
            {"Waterfall", PanadapterStream::CatWaterfall}, {"Meters", PanadapterStream::CatMeter},
        };
        for (const auto& [name, cat] : cats) {
            const PanadapterStream::CategoryStats st = rm.categoryStats(cat);
            streams << QVariantMap{{QStringLiteral("name"), QString::fromLatin1(name)},
                                   {QStringLiteral("packets"), st.packets},
                                   {QStringLiteral("errors"), st.errors}};
        }
    }
    d[QStringLiteral("streams")] = streams;
    // Rates since the previous call (the dialog polls once a second).
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 rx = rm.rxBytes();
    const qint64 tx = rm.txBytes();
    double rxKbps = 0.0;
    double txKbps = 0.0;
    if (m_netSampleMs > 0 && now > m_netSampleMs && rx >= m_netRxBytes && tx >= m_netTxBytes) {
        const double s = (now - m_netSampleMs) / 1000.0;
        rxKbps = (rx - m_netRxBytes) * 8.0 / 1000.0 / s;
        txKbps = (tx - m_netTxBytes) * 8.0 / 1000.0 / s;
    }
    m_netRxBytes = rx;
    m_netTxBytes = tx;
    m_netSampleMs = now;
    d[QStringLiteral("rxKbps")] = rxKbps;
    d[QStringLiteral("txKbps")] = txKbps;
    d[QStringLiteral("rxMB")] = rx / 1e6;
    d[QStringLiteral("txMB")] = tx / 1e6;
    return d;
}

QVariantMap MobileEngine::radioSetup() const
{
    const RadioModel& rm = m_session.radioModel();
    const TransmitModel& tx = rm.transmitModel();
    QVariantMap d;
    d[QStringLiteral("callsign")] = callsign();
    d[QStringLiteral("nickname")] = rm.nickname();
    d[QStringLiteral("model")] = rm.model();
    d[QStringLiteral("serial")] = m_redactIdentity ? QStringLiteral("(hidden)")
                                : rm.serial().isEmpty() ? rm.chassisSerial() : rm.serial();
    d[QStringLiteral("version")] = rm.version();
    d[QStringLiteral("region")] = rm.region();
    d[QStringLiteral("ip")] = rm.targetRadioIp();
    d[QStringLiteral("remoteOn")] = rm.remoteOnEnabled();
    d[QStringLiteral("muteLocalWhenRemote")] = rm.muteLocalWhenRemote();
    d[QStringLiteral("maxPower")] = tx.maxPowerLevel();
    d[QStringLiteral("txDelay")] = tx.txDelay();
    d[QStringLiteral("interlockTimeoutS")] = tx.interlockTimeout() / 1000;
    // Keying an amplifier, as SmartSDR's and the desktop's Transmit tab:
    // each output's delay after PTT, the TX REQ inputs' polarity, and the
    // TX band settings (per band: power, the outputs and inputs that work
    // there), kept in the radio's TX profile.
    d[QStringLiteral("accTxDelay")] = tx.accTxDelay();
    d[QStringLiteral("tx1Delay")] = tx.tx1Delay();
    d[QStringLiteral("tx2Delay")] = tx.tx2Delay();
    d[QStringLiteral("tx3Delay")] = tx.tx3Delay();
    d[QStringLiteral("rcaTxReqPolarity")] = tx.rcaTxReqPolarity();
    d[QStringLiteral("accTxReqPolarity")] = tx.accTxReqPolarity();
    d[QStringLiteral("txProfile")] = tx.activeProfile();
    QVariantList bands;
    for (const auto& b : rm.txBandSettings()) {
        bands << QVariantMap{{QStringLiteral("id"), b.bandId}, {QStringLiteral("name"), b.bandName},
                             {QStringLiteral("rfPower"), b.rfPower}, {QStringLiteral("tunePower"), b.tunePower},
                             {QStringLiteral("inhibit"), b.inhibit}, {QStringLiteral("hwAlc"), b.hwAlc},
                             {QStringLiteral("accTxReq"), b.accTxReq}, {QStringLiteral("rcaTxReq"), b.rcaTxReq},
                             {QStringLiteral("accTx"), b.accTx}, {QStringLiteral("tx1"), b.tx1},
                             {QStringLiteral("tx2"), b.tx2}, {QStringLiteral("tx3"), b.tx3},
                             {QStringLiteral("tuneSuppress"), b.tuneTxSuppress},
                             {QStringLiteral("tuneSuppressKnown"), b.haveTuneTxSuppress}};
    }
    d[QStringLiteral("txBands")] = bands;
    // Hardware PTT (the RCA PTT, ACC or mic jack) sends the analog mic
    // whatever the TX source (SmartSDR 4.3; only a radio that reports it).
    d[QStringLiteral("pttMicOverrideKnown")] = tx.havePttMicOverride();
    d[QStringLiteral("pttMicOverride")] = tx.pttMicOverride();
    // This device's own setting, as the desktop's Inhibit during TUNE: the
    // outputs held open while TUNE (or the ATU) transmits, so tuning does
    // not key the amplifier (the engine applies it on the TX band).
    for (const char* k : {"TuneInhibitTx1", "TuneInhibitTx2", "TuneInhibitTx3", "TuneInhibitAccTx"}) {
        d[QString::fromLatin1(k)] = AppSettings::instance().value(QString::fromLatin1(k), QStringLiteral("False")).toString()
                                    == QLatin1String("True");
    }
    d[QStringLiteral("tuneMode")] = tx.tuneMode();
    d[QStringLiteral("showTxInWaterfall")] = tx.showTxInWaterfall();
    d[QStringLiteral("cwDelay")] = tx.cwDelay();
    d[QStringLiteral("iambic")] = tx.cwIambic();
    d[QStringLiteral("iambicMode")] = tx.cwIambicMode();
    d[QStringLiteral("swapPaddles")] = tx.cwSwapPaddles();
    d[QStringLiteral("micBias")] = tx.micBias();
    d[QStringLiteral("micBoost")] = tx.micBoost();
    d[QStringLiteral("lineoutGain")] = rm.lineoutGain();
    d[QStringLiteral("lineoutMute")] = rm.lineoutMute();
    d[QStringLiteral("headphoneGain")] = rm.headphoneGain();
    d[QStringLiteral("headphoneMute")] = rm.headphoneMute();
    d[QStringLiteral("networkMtu")] = rm.networkMtuSetting();

    // The rest of SmartSDR's Radio Setup, as the desktop has it (the user:
    // an operator may have only this app). Each "...Known" says whether the
    // radio offers it, as the desktop's capability gates.
    d[QStringLiteral("stationName")] = AppSettings::instance().effectiveStationName();
    d[QStringLiteral("canReboot")] = m_caps.canReboot;
    d[QStringLiteral("multiFlexKnown")] = m_caps.hasMultiClientSessions;
    d[QStringLiteral("multiFlex")] = rm.multiFlexEnabled();
    d[QStringLiteral("options")] = rm.radioOptions();
    d[QStringLiteral("licenseKnown")] = m_caps.hasLicenseInfo;
    d[QStringLiteral("licenseSubscription")] = rm.licenseSubscription();
    d[QStringLiteral("licenseExpiration")] = rm.licenseExpirationDate();
    d[QStringLiteral("licenseMaxVersion")] = rm.licenseMaxVersion();
    d[QStringLiteral("licenseRadioId")] = m_redactIdentity ? QStringLiteral("(hidden)") : rm.licenseRadioId();
    // GPS: status only (the desktop sends it nothing), with a GPS fitted.
    d[QStringLiteral("gpsKnown")] = rm.hasGpsSetupHardware();
    d[QStringLiteral("gpsStatus")] = rm.gpsStatus();
    d[QStringLiteral("gpsTracked")] = rm.gpsTracked();
    d[QStringLiteral("gpsVisible")] = rm.gpsVisible();
    d[QStringLiteral("gpsGrid")] = rm.gpsGrid();
    d[QStringLiteral("gpsLat")] = rm.gpsLat();
    d[QStringLiteral("gpsLon")] = rm.gpsLon();
    d[QStringLiteral("gpsAltitude")] = rm.gpsAltitude();
    d[QStringLiteral("gpsSpeed")] = rm.gpsSpeed();
    d[QStringLiteral("gpsFreqError")] = rm.gpsFreqError();
    d[QStringLiteral("gpsTime")] = rm.gpsTime();
    // Network: the radio's address as it reports it, DHCP or a static
    // address the client may write, private-IP enforcement.
    d[QStringLiteral("netConfigKnown")] = m_caps.hasClientNetworkConfig;
    d[QStringLiteral("radioIp")] = rm.ip();
    d[QStringLiteral("netmask")] = rm.netmask();
    d[QStringLiteral("gateway")] = rm.gateway();
    d[QStringLiteral("mac")] = m_redactIdentity ? QStringLiteral("(hidden)") : rm.mac();
    d[QStringLiteral("networkName")] = rm.networkName();
    d[QStringLiteral("hasStaticIp")] = rm.hasStaticIp();
    d[QStringLiteral("staticIp")] = rm.staticIp();
    d[QStringLiteral("staticNetmask")] = rm.staticNetmask();
    d[QStringLiteral("staticGateway")] = rm.staticGateway();
    d[QStringLiteral("privateIpKnown")] = m_caps.hasPrivateIpConnectionPolicy;
    d[QStringLiteral("enforcePrivateIp")] = rm.enforcePrivateIp();
    // Receive: calibration, the 10 MHz reference, binaural.
    d[QStringLiteral("calFreq")] = rm.calFreqMhz();
    d[QStringLiteral("freqErrorPpb")] = rm.freqErrorPpb();
    d[QStringLiteral("calState")] = m_calState;
    d[QStringLiteral("calResult")] = m_calResult;
    d[QStringLiteral("calPrevPpb")] = m_calPrevPpb;
    d[QStringLiteral("oscSetting")] = rm.oscSetting().trimmed().toLower() == QLatin1String("ext") ? QStringLiteral("external")
                                                                                                    : rm.oscSetting().trimmed().toLower();
    d[QStringLiteral("oscState")] = rm.oscState().trimmed().toLower() == QLatin1String("ext") ? QStringLiteral("external")
                                                                                                : rm.oscState().trimmed().toLower();
    d[QStringLiteral("oscLocked")] = rm.oscLocked();
    d[QStringLiteral("tcxoPresent")] = rm.tcxoPresent();
    d[QStringLiteral("gpsdoPresent")] = rm.gpsdoPresent();
    d[QStringLiteral("extPresent")] = rm.extPresent();
    d[QStringLiteral("binauralRx")] = rm.binauralRx();
    // Filters: the radio's sharpness per mode (0-3) or automatic, and the
    // low-latency filters for the digital modes.
    d[QStringLiteral("filtersKnown")] = m_caps.hasSharpFilters;
    d[QStringLiteral("filterVoice")] = rm.filterSharpnessVoice();
    d[QStringLiteral("filterVoiceAuto")] = rm.filterSharpnessVoiceAuto();
    d[QStringLiteral("filterCw")] = rm.filterSharpnessCw();
    d[QStringLiteral("filterCwAuto")] = rm.filterSharpnessCwAuto();
    d[QStringLiteral("filterDigital")] = rm.filterSharpnessDigital();
    d[QStringLiteral("filterDigitalAuto")] = rm.filterSharpnessDigitalAuto();
    d[QStringLiteral("lowLatencyDigital")] = rm.lowLatencyDigital();
    // The front speaker of an M model (its name ends in M).
    d[QStringLiteral("frontSpeakerKnown")] = rm.model().endsWith(QLatin1Char('M'));
    d[QStringLiteral("frontSpeakerMute")] = rm.frontSpeakerMute();
    // Phone & CW: the meter in receive, CW on the lower sideband, CWX in
    // step with the radio's keyer speed, the radio's default RTTY mark.
    d[QStringLiteral("metInRx")] = tx.metInRx();
    d[QStringLiteral("cwlEnabled")] = tx.cwlEnabled();
    d[QStringLiteral("syncCwx")] = tx.syncCwx();
    d[QStringLiteral("rttyMarkDefault")] = rm.rttyMarkDefault();
    return d;
}

void MobileEngine::startCalibration()
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !rm.usesFlexCommandPlane() || m_calState == QLatin1String("starting")
        || m_calState == QLatin1String("running")) {
        return;
    }
    const int run = ++m_calRun;
    m_calState = QStringLiteral("starting");
    m_calResult.clear();
    m_calRunningSeen = false;
    m_calPrevPpb = rm.freqErrorPpb();
    const QString freq = QString::number(rm.calFreqMhz(), 'f', 6);
    qCInfo(lcMobile).noquote() << "calibration: start at" << freq << "MHz";
    rm.sendCommand(QStringLiteral("radio set cal_freq=") + freq);
    rm.sendCommand(QStringLiteral("radio set freq_error_ppb=0"));
    QPointer<MobileEngine> self(this);
    rm.sendCmdPublic(QStringLiteral("radio pll_start"), [self, run](int code, const QString& body) {
        QMetaObject::invokeMethod(self, [self, run, code, body] {
            if (!self || self->m_calRun != run || self->m_calState != QLatin1String("starting")) {
                return;
            }
            if (code == 0) {
                self->m_calState = QStringLiteral("running");
            } else {
                // Refused, nothing measured: the offset cleared above goes back.
                self->m_calState = QStringLiteral("error");
                self->m_calResult = QStringLiteral("0x%1").arg(code, 0, 16).toUpper();
                self->m_session.radioModel().sendCommand(
                    QStringLiteral("radio set freq_error_ppb=%1").arg(self->m_calPrevPpb));
                qCWarning(lcMobile).noquote() << "calibration: radio pll_start refused:" << self->m_calResult << body;
                self->setLastError(self->tr("The radio did not start the calibration (%1).").arg(self->m_calResult));
            }
        });
    });
    // As the desktop's: 20 s for the radio to report the end.
    QTimer::singleShot(20000, this, [this, run] {
        if (m_calRun == run && (m_calState == QLatin1String("starting") || m_calState == QLatin1String("running"))) {
            m_calState = QStringLiteral("timeout");
            qCInfo(lcMobile) << "calibration: no end reported in 20 s";
        }
    });
}

void MobileEngine::rebootRadio()
{
    if (!m_connected || !m_caps.canReboot) {
        return;
    }
    qCInfo(lcMobile) << "radio: reboot asked from Radio Setup";
    m_session.radioModel().rebootRadio();
}

void MobileEngine::setRadioSetup(const QString& key, const QVariant& value)
{
    if (!m_connected) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    TransmitModel& tx = rm.transmitModel();
    const bool flex = rm.usesFlexCommandPlane();
    qCInfo(lcMobile) << "radio setup:" << key << "=" << value;
    if (key == QLatin1String("callsign")) {
        setCallsign(value.toString());
    } else if (key == QLatin1String("nickname") && flex) {
        rm.setRadioNickname(value.toString().trimmed());
    } else if (key == QLatin1String("remoteOn")) {
        rm.setRemoteOnEnabled(value.toBool());
    } else if (key == QLatin1String("muteLocalWhenRemote") && flex) {
        rm.setMuteLocalWhenRemote(value.toBool());
    } else if (key == QLatin1String("maxPower") && flex) {
        rm.sendCommand(QStringLiteral("transmit set max_power_level=%1").arg(std::clamp(value.toInt(), 0, 100)));
    } else if (key == QLatin1String("txDelay") && flex) {
        rm.sendCommand(QStringLiteral("interlock set tx_delay=%1").arg(std::max(0, value.toInt())));
    } else if (key == QLatin1String("interlockTimeoutS") && flex) {
        // The radio takes the timeout in milliseconds (FlexLib Radio.cs).
        rm.sendCommand(QStringLiteral("interlock set timeout=%1").arg(std::max(0, value.toInt()) * 1000));
    } else if ((key == QLatin1String("accTxDelay") || key == QLatin1String("tx1Delay")
                || key == QLatin1String("tx2Delay") || key == QLatin1String("tx3Delay")) && flex) {
        // Each keying output's delay after PTT (ms), as the desktop's
        // Timings; the radio's RF waits for TX delay.
        const QString field = key == QLatin1String("accTxDelay") ? QStringLiteral("acc_tx_delay")
                            : key == QLatin1String("tx1Delay")   ? QStringLiteral("tx1_delay")
                            : key == QLatin1String("tx2Delay")   ? QStringLiteral("tx2_delay")
                                                                 : QStringLiteral("tx3_delay");
        rm.sendCommand(QStringLiteral("interlock set %1=%2").arg(field).arg(std::clamp(value.toInt(), 0, 1000)));
    } else if ((key == QLatin1String("rcaTxReqPolarity") || key == QLatin1String("accTxReqPolarity")) && flex) {
        // 0 active low (a contact to ground transmits), 1 active high.
        rm.sendCommand(QStringLiteral("interlock set %1=%2")
                           .arg(key == QLatin1String("rcaTxReqPolarity") ? QStringLiteral("rca_txreq_polarity")
                                                                          : QStringLiteral("acc_txreq_polarity"))
                           .arg(value.toInt() ? 1 : 0));
    } else if (key == QLatin1String("pttMicOverride") && flex) {
        tx.setPttMicOverride(value.toBool());
    } else if (key == QLatin1String("TuneInhibitTx1") || key == QLatin1String("TuneInhibitTx2")
               || key == QLatin1String("TuneInhibitTx3") || key == QLatin1String("TuneInhibitAccTx")) {
        AppSettings::instance().setValue(key, value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        // The desktop's "None" entry follows the four.
        bool any = false;
        for (const char* k : {"TuneInhibitTx1", "TuneInhibitTx2", "TuneInhibitTx3", "TuneInhibitAccTx"}) {
            any |= AppSettings::instance().value(QString::fromLatin1(k), QStringLiteral("False")).toString() == QLatin1String("True");
        }
        AppSettings::instance().setValue(QStringLiteral("TuneInhibitNone"), any ? QStringLiteral("False") : QStringLiteral("True"));
        AppSettings::instance().save();
    } else if (key == QLatin1String("stationName")) {
        // How the other stations list this device (multiFLEX), sent now
        // and on every connect after, as the handshake sends it (spaces as
        // dashes: a space ends the radio's value).
        const QString name = value.toString().trimmed().left(32);
        const QString wire = AppSettings::instance().renameEffectiveStation(name);
        if (!wire.isEmpty()) {
            AppSettings::instance().setValue(QStringLiteral("StationName"), name);
            AppSettings::instance().save();
            rm.sendCommand(QStringLiteral("client station ") + wire);
        }
    } else if (key == QLatin1String("staticIp") && flex && m_caps.hasClientNetworkConfig) {
        // {ip, netmask, gateway}, or empty for DHCP, as the desktop applies
        // it (asked first on the page: the radio's address may change).
        const QVariantMap m = value.toMap();
        const QString ip = m.value(QStringLiteral("ip")).toString().trimmed();
        if (ip.isEmpty()) {
            rm.sendCommand(QStringLiteral("radio static_net_params reset"));
        } else {
            rm.sendCommand(QStringLiteral("radio static_net_params ip=%1 gateway=%2 netmask=%3")
                               .arg(ip, m.value(QStringLiteral("gateway")).toString().trimmed(),
                                    m.value(QStringLiteral("netmask")).toString().trimmed()));
        }
    } else if (key == QLatin1String("calFreq") && flex) {
        const double mhz = value.toDouble();
        if (mhz > 0.0 && mhz < 1000.0) {
            rm.sendCommand(QStringLiteral("radio set cal_freq=") + QString::number(mhz, 'f', 6));
        }
    } else if (key == QLatin1String("freqErrorPpb") && flex) {
        rm.sendCommand(QStringLiteral("radio set freq_error_ppb=%1").arg(std::clamp(value.toInt(), -100000, 100000)));
    } else if (key == QLatin1String("oscillator") && flex) {
        const QString src = value.toString();
        if (src == QLatin1String("auto") || src == QLatin1String("tcxo") || src == QLatin1String("gpsdo")
            || src == QLatin1String("external")) {
            rm.sendCommand(QStringLiteral("radio oscillator ") + src);
        }
    } else if ((key == QLatin1String("filterLevel") || key == QLatin1String("filterAuto")) && flex && m_caps.hasSharpFilters) {
        // {mode: voice | cw | digital, value}: the radio's filter sharpness.
        const QVariantMap m = value.toMap();
        const QString mode = m.value(QStringLiteral("mode")).toString();
        if (mode != QLatin1String("voice") && mode != QLatin1String("cw") && mode != QLatin1String("digital")) {
            return;
        }
        if (key == QLatin1String("filterLevel")) {
            rm.setFilterSharpness(mode, std::clamp(m.value(QStringLiteral("value")).toInt(), 0, 3));
        } else {
            rm.setFilterSharpnessAuto(mode, m.value(QStringLiteral("value")).toBool());
        }
    } else if (key == QLatin1String("frontSpeakerMute") && flex) {
        rm.setFrontSpeakerMute(value.toBool());
    } else if (key == QLatin1String("metInRx") && flex) {
        rm.sendCommand(QStringLiteral("transmit set met_in_rx=%1").arg(value.toBool() ? 1 : 0));
    } else if (key == QLatin1String("cwlEnabled") && flex) {
        tx.setCwlEnabled(value.toBool());
    } else if (key == QLatin1String("syncCwx") && flex) {
        // No status follows (fw 4.3.16): the model takes the radio's yes.
        const bool on = value.toBool();
        rm.sendCmdPublic(QStringLiteral("cw synccwx %1").arg(on ? 1 : 0), [&tx, on](int code, const QString&) {
            if (code == 0) {
                TransmitDelta d;
                d.syncCwx = on;
                tx.applyChanges(d);
            }
        });
    } else if (key == QLatin1String("rttyMarkDefault") && flex) {
        rm.setRttyMarkDefault(std::clamp(value.toInt(), 100, 4000));
    } else if (key == QLatin1String("txBand") && flex) {
        // {id, field, value}: one TX band setting, as the desktop's TX Band
        // Settings sends it: power and inhibit / HW ALC to the band's
        // transmit settings, the outputs and TX REQ inputs to its interlock.
        const QVariantMap m = value.toMap();
        const int id = m.value(QStringLiteral("id")).toInt();
        const QString field = m.value(QStringLiteral("field")).toString();
        if (!rm.txBandSettings().contains(id)) {
            return;
        }
        static const QHash<QString, QString> transmitFields{
            {QStringLiteral("rfPower"), QStringLiteral("rfpower")}, {QStringLiteral("tunePower"), QStringLiteral("tunepower")},
            {QStringLiteral("inhibit"), QStringLiteral("inhibit")}, {QStringLiteral("hwAlc"), QStringLiteral("hwalc_enabled")}};
        static const QHash<QString, QString> interlockFields{
            {QStringLiteral("accTx"), QStringLiteral("acc_tx_enabled")}, {QStringLiteral("rcaTxReq"), QStringLiteral("rca_txreq_enable")},
            {QStringLiteral("accTxReq"), QStringLiteral("acc_txreq_enable")}, {QStringLiteral("tx1"), QStringLiteral("tx1_enabled")},
            {QStringLiteral("tx2"), QStringLiteral("tx2_enabled")}, {QStringLiteral("tx3"), QStringLiteral("tx3_enabled")},
            {QStringLiteral("tuneSuppress"), QStringLiteral("tune_tx_suppress")}};
        // The radio's own TUNE suppression only where the band reports it
        // (SmartSDR 4.3+): older firmware answers an unknown key with success
        // and changes nothing, so the write would look applied.
        if (field == QLatin1String("tuneSuppress") && !rm.txBandSettings().value(id).haveTuneTxSuppress) {
            return;
        }
        if (field == QLatin1String("rfPower") || field == QLatin1String("tunePower")) {
            rm.sendCommand(QStringLiteral("transmit bandset %1 %2=%3").arg(id).arg(transmitFields.value(field))
                               .arg(std::clamp(m.value(QStringLiteral("value")).toInt(), 0, 100)));
        } else if (transmitFields.contains(field)) {
            rm.sendCommand(QStringLiteral("transmit bandset %1 %2=%3").arg(id).arg(transmitFields.value(field))
                               .arg(m.value(QStringLiteral("value")).toBool() ? 1 : 0));
        } else if (interlockFields.contains(field)) {
            rm.sendCommand(QStringLiteral("interlock bandset %1 %2=%3").arg(id).arg(interlockFields.value(field))
                               .arg(m.value(QStringLiteral("value")).toBool() ? 1 : 0));
        }
    } else if (key == QLatin1String("tuneMode")) {
        tx.setTuneMode(value.toString());
    } else if (key == QLatin1String("showTxInWaterfall")) {
        // The radio's own setting (SmartSDR and the desktop show the same),
        // as the desktop's Radio Setup sends it; a backend that keeps the
        // flag on the client takes it itself.
        if (!rm.requestLocalShowTxInWaterfall(value.toBool()) && flex) {
            rm.sendCommand(QStringLiteral("transmit set show_tx_in_waterfall=%1").arg(value.toBool() ? 1 : 0));
        }
    } else if (key == QLatin1String("cwDelay")) {
        tx.setCwDelay(std::clamp(value.toInt(), 0, 2000));
    } else if (key == QLatin1String("iambic")) {
        tx.setCwIambic(value.toBool());
    } else if (key == QLatin1String("iambicMode")) {
        tx.setCwIambicMode(value.toInt() ? 1 : 0);
    } else if (key == QLatin1String("swapPaddles")) {
        tx.setCwSwapPaddles(value.toBool());
    } else if (key == QLatin1String("micBias")) {
        tx.setMicBias(value.toBool());
    } else if (key == QLatin1String("micBoost")) {
        tx.setMicBoost(value.toBool());
    } else if (key == QLatin1String("lineoutGain")) {
        rm.setLineoutGain(std::clamp(value.toInt(), 0, 100));
    } else if (key == QLatin1String("lineoutMute")) {
        rm.setLineoutMute(value.toBool());
    } else if (key == QLatin1String("headphoneGain")) {
        rm.setHeadphoneGain(std::clamp(value.toInt(), 0, 100));
    } else if (key == QLatin1String("headphoneMute")) {
        rm.setHeadphoneMute(value.toBool());
    } else if (key == QLatin1String("networkMtu")) {
        // The app's own setting (VITA-49 packet size the radio sends us),
        // as the desktop's Network MTU: saved, then sent (capped over a
        // tailnet by the core).
        const int mtu = std::clamp(value.toInt(), kMinNetworkMtu, kMaxNetworkMtu);
        AppSettings::instance().setValue(QStringLiteral("NetworkMtu"), QString::number(mtu));
        AppSettings::instance().save();
        if (flex) {
            rm.sendCommand(QStringLiteral("client set enforce_network_mtu=1 network_mtu=%1")
                               .arg(rm.networkMtuParam(mtu)));
        }
    }
}

QVariantMap MobileEngine::usbCables()
{
    RadioModel& rm = m_session.radioModel();
    QVariantList cables;
    for (const UsbCable& c : rm.usbCableModel().cables()) {
        QVariantList bits;
        for (const UsbCableBit& b : c.bits) {
            bits << QVariantMap{{QStringLiteral("enabled"), b.enabled}, {QStringLiteral("source"), b.source},
                                {QStringLiteral("sourceRxAnt"), b.sourceRxAnt}, {QStringLiteral("sourceTxAnt"), b.sourceTxAnt},
                                {QStringLiteral("sourceSlice"), b.sourceSlice}, {QStringLiteral("output"), b.output},
                                {QStringLiteral("band"), b.band}, {QStringLiteral("lowMhz"), b.lowFreqMhz},
                                {QStringLiteral("highMhz"), b.highFreqMhz}, {QStringLiteral("activeHigh"), b.activeHigh},
                                {QStringLiteral("pttDependent"), b.pttDependent}, {QStringLiteral("pttDelay"), b.pttDelayMs},
                                {QStringLiteral("txDelay"), b.txDelayMs}};
        }
        cables << QVariantMap{{QStringLiteral("sn"), c.serialNumber}, {QStringLiteral("type"), c.type},
                              {QStringLiteral("enabled"), c.enabled}, {QStringLiteral("present"), c.present},
                              {QStringLiteral("name"), c.name}, {QStringLiteral("speed"), c.speed},
                              {QStringLiteral("dataBits"), c.dataBits}, {QStringLiteral("parity"), c.parity},
                              {QStringLiteral("stopBits"), c.stopBits}, {QStringLiteral("flow"), c.flowControl},
                              {QStringLiteral("source"), c.source}, {QStringLiteral("sourceRxAnt"), c.sourceRxAnt},
                              {QStringLiteral("sourceTxAnt"), c.sourceTxAnt}, {QStringLiteral("sourceSlice"), c.sourceSlice},
                              {QStringLiteral("autoReport"), c.autoReport}, {QStringLiteral("activeHigh"), c.activeHigh},
                              {QStringLiteral("ldpaBand"), c.ldpaBand}, {QStringLiteral("preamp"), c.preamp},
                              {QStringLiteral("bits"), bits}};
    }
    QVariantList slices;
    for (int i = 0; i < std::max(1, rm.maxSlices()); ++i) {
        slices << i;
    }
    return {{QStringLiteral("cables"), cables},
            {QStringLiteral("antennas"), rm.knownAntennaTokens()},
            {QStringLiteral("slices"), slices}};
}

void MobileEngine::setUsbCable(const QString& sn, const QString& key, const QString& value)
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !rm.usesFlexCommandPlane() || !rm.usbCableModel().cables().contains(sn)) {
        return;
    }
    qCInfo(lcMobile).noquote() << "usb cable" << sn << key << "=" << value;
    // The radio takes a name's spaces as 0x7F (FlexLib, the desktop). It
    // sends no status for a cable setting (seen on the FLEX-6600M: the new
    // value shows only on the next connect), so its OK is what the page
    // shows, as FlexLib keeps the value it set.
    const QString wire = key == QLatin1String("name") ? QString(value).replace(QLatin1Char(' '), QChar(0x7F)) : value;
    rm.sendCmdPublic(QStringLiteral("usb_cable set %1 %2=%3").arg(sn, key, wire),
                     [&rm, self = QPointer<MobileEngine>(this), sn, key, wire](int code, const QString& body) {
        if (code != 0) {
            qCWarning(lcMobile).noquote() << "usb cable" << sn << key << "refused:" << Qt::hex << code << body;
            QMetaObject::invokeMethod(self, [self, code] {
                if (self) {
                    self->setLastError(self->tr("The radio did not take the cable setting (0x%1).").arg(code, 8, 16, QLatin1Char('0')));
                }
            }, Qt::QueuedConnection);
            return;
        }
        rm.usbCableModel().applyStatus(sn, {{key, wire}});
    });
}

void MobileEngine::setUsbCableBit(const QString& sn, int bit, const QString& key, const QString& value)
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !rm.usesFlexCommandPlane() || bit < 0 || bit > 7 || !rm.usbCableModel().cables().contains(sn)) {
        return;
    }
    qCInfo(lcMobile).noquote() << "usb cable" << sn << "bit" << bit << key << "=" << value;
    rm.sendCmdPublic(QStringLiteral("usb_cable setbit %1 %2 %3=%4").arg(sn).arg(bit).arg(key, value),
                     [&rm, self = QPointer<MobileEngine>(this), sn, bit, key, value](int code, const QString& body) {
        if (code != 0) {
            qCWarning(lcMobile).noquote() << "usb cable" << sn << "bit" << bit << key << "refused:" << Qt::hex << code << body;
            QMetaObject::invokeMethod(self, [self, code] {
                if (self) {
                    self->setLastError(self->tr("The radio did not take the cable setting (0x%1).").arg(code, 8, 16, QLatin1Char('0')));
                }
            }, Qt::QueuedConnection);
            return;
        }
        rm.usbCableModel().applyStatus(sn, {{QStringLiteral("_bit_number"), QString::number(bit)}, {key, value}});
    });
}

void MobileEngine::removeUsbCable(const QString& sn)
{
    RadioModel& rm = m_session.radioModel();
    if (!m_connected || !rm.usesFlexCommandPlane() || !rm.usbCableModel().cables().contains(sn)) {
        return;
    }
    qCInfo(lcMobile).noquote() << "usb cable" << sn << "removed";
    rm.sendCmdPublic(QStringLiteral("usb_cable remove %1").arg(sn), [&rm, self = QPointer<MobileEngine>(this), sn](int code, const QString& body) {
        if (code != 0) {
            qCWarning(lcMobile).noquote() << "usb cable" << sn << "remove refused:" << Qt::hex << code << body;
            QMetaObject::invokeMethod(self, [self, code] {
                if (self) {
                    self->setLastError(self->tr("The radio did not remove the cable (0x%1).").arg(code, 8, 16, QLatin1Char('0')));
                }
            }, Qt::QueuedConnection);
            return;
        }
        rm.usbCableModel().handleRemoved(sn);
    });
}

const QString kHintsShownKey = QStringLiteral("MobileHintsShown");

bool MobileEngine::hintsShown() const
{
    return AppSettings::instance().value(kHintsShownKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setHintsShown(bool shown)
{
    if (shown == hintsShown()) {
        return;
    }
    AppSettings::instance().setValue(kHintsShownKey, shown ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit hintsChanged();
}

void MobileEngine::showHints()
{
    emit hintsRequested();
}

bool MobileEngine::setupSuggested() const
{
    const RadioModel& rm = m_session.radioModel();
    if (!m_connected || !rm.usesFlexCommandPlane() || !callsign().isEmpty()) {
        return false;
    }
    const QString key = QStringLiteral("MobileSetupOffered_%1").arg(rm.serial());
    return AppSettings::instance().value(key, QStringLiteral("0")).toString() != QLatin1String("1");
}

void MobileEngine::dismissSetupSuggestion()
{
    const QString key = QStringLiteral("MobileSetupOffered_%1").arg(m_session.radioModel().serial());
    AppSettings::instance().setValue(key, QStringLiteral("1"));
    AppSettings::instance().save();
}

namespace {
const QString kMobileAudioCompressionKey = QStringLiteral("MobileAudioCompression");

// How the radio is reached: on a local network (an address of this device's
// own networks holds it), through this device's VPN (no local network holds
// it and a tunnel interface, iOS utun/ipsec, wg, tun, ppp, carries IPv4), or
// routed (neither: another subnet, a router's site-to-site VPN among them,
// as the ThinkPad reached the cabin's FLEX over LTE).
enum class RadioPath { Local, Vpn, Routed };

RadioPath radioPath(const QHostAddress& radio)
{
    if (radio.protocol() != QAbstractSocket::IPv4Protocol || radio.isLoopback()) {
        return RadioPath::Local;
    }
    bool tunnel = false;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp)) {
            continue;
        }
        const QString name = iface.name();
        const bool tunnelName = name.startsWith(QLatin1String("utun")) || name.startsWith(QLatin1String("ipsec"))
            || name.startsWith(QLatin1String("wg")) || name.startsWith(QLatin1String("tun"))
            || name.startsWith(QLatin1String("ppp"));
        for (const QNetworkAddressEntry& entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol) {
                continue;
            }
            if (tunnelName) {
                tunnel = true;
            } else if (entry.prefixLength() > 0 && radio.isInSubnet(entry.ip(), entry.prefixLength())) {
                return RadioPath::Local;
            }
        }
    }
    return tunnel ? RadioPath::Vpn : RadioPath::Routed;
}
} // namespace

QString MobileEngine::audioBuffer() const
{
    const QString v = AppSettings::instance().value(QStringLiteral("MobileAudioBuffer"), QStringLiteral("Normal")).toString();
    return (v == QLatin1String("Low") || v == QLatin1String("Smooth")) ? v : QStringLiteral("Normal");
}

void MobileEngine::setAudioBuffer(const QString& mode)
{
    if (mode == audioBuffer()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileAudioBuffer"), mode);
    AppSettings::instance().save();
    applyAudioBuffer();
    emit audioCompressionChanged();
}

QString MobileEngine::audioOutput() const
{
    const QString v = AppSettings::instance().value(QStringLiteral("MobileAudioOutput"), QStringLiteral("Auto")).toString();
    return (v == QLatin1String("Speaker") || v == QLatin1String("Bluetooth")) ? v : QStringLiteral("Auto");
}

bool MobileEngine::audioOutputChoosable() const
{
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    return true;
#else
    return false;
#endif
}

// Roadmap 444: the line under Audio output in words, from the platform's
// route (AudioSession audioRouteFacts) on a phone or tablet, or from the
// devices chosen in Radio Setup › Audio on a computer.
void MobileEngine::refreshAudioRouteNow()
{
    QString outKind;
    QString outName;
    QString inKind = QStringLiteral("builtin");
    QString inName;
    QString unused;
    QString device;
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    const QStringList facts = audioRouteFacts().split(QLatin1Char('\t'));
    if (facts.size() >= 6) {
        outKind = facts.at(0);
        outName = facts.at(1).trimmed();
        inKind = facts.at(2);
        inName = facts.at(3).trimmed();
        unused = facts.at(4).trimmed();
        device = facts.at(5);
    }
#else
    const auto chosen = [](const QVariantList& list) {
        for (const QVariant& v : list) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("current")).toBool()) {
                return m.value(QStringLiteral("name")).toString();
            }
        }
        return QString();
    };
    outKind = QStringLiteral("other");
    outName = chosen(audioOutputs());
    if (outName.isEmpty()) {
        outName = QMediaDevices::defaultAudioOutput().description();
    }
    inKind = QStringLiteral("other");
    inName = chosen(audioInputs());
    if (inName.isEmpty()) {
        inName = QMediaDevices::defaultAudioInput().description();
    }
#endif
    QString thisDevice = tr("this device");
    if (device == QLatin1String("iPhone")) {
        thisDevice = tr("this iPhone");
    } else if (device == QLatin1String("iPad")) {
        thisDevice = tr("this iPad");
    } else if (device == QLatin1String("Mac")) {
        thisDevice = tr("this Mac");
    } else if (device == QLatin1String("phone")) {
        thisDevice = tr("this phone");
    } else if (device == QLatin1String("tablet")) {
        thisDevice = tr("this tablet");
    }
    QString rx;
    QString icon = QStringLiteral("speaker");
    if (outKind.isEmpty()) {
        rx = tr("not known yet");
    } else if (outKind == QLatin1String("speaker")) {
        rx = tr("%1's speaker").arg(thisDevice);
    } else if (outKind == QLatin1String("earpiece")) {
        rx = tr("%1's earpiece").arg(thisDevice);
    } else if (outKind == QLatin1String("bluetooth")) {
        rx = outName.isEmpty() ? tr("Bluetooth headset") : outName;
        icon = QStringLiteral("headset");
    } else if (outKind == QLatin1String("bluetooth-music")) {
        rx = tr("%1 (music link)").arg(outName.isEmpty() ? tr("Bluetooth device") : outName);
        icon = QStringLiteral("headphones");
    } else if (outKind == QLatin1String("wired") || outKind == QLatin1String("wired-mic")) {
        rx = outName.isEmpty() ? (outKind == QLatin1String("wired") ? tr("headphones") : tr("headset")) : outName;
        icon = outKind == QLatin1String("wired") ? QStringLiteral("headphones") : QStringLiteral("headset");
    } else if (outKind == QLatin1String("usb") || outKind == QLatin1String("usb-mic")) {
        rx = outName.isEmpty() ? tr("USB audio") : outName;
        icon = outKind == QLatin1String("usb") ? QStringLiteral("headphones") : QStringLiteral("headset");
    } else {
        rx = outName.isEmpty() ? tr("not known") : outName;
    }
    if (!unused.isEmpty()) {
        rx += QLatin1Char(' ') + tr("(%1 not used)").arg(unused == QLatin1String("-") ? tr("Bluetooth headset") : unused);
    }
    if (audioOutputChoosable() && audioOutput() == QLatin1String("Bluetooth") && !outKind.isEmpty()
        && outKind != QLatin1String("bluetooth-music") && outKind != QLatin1String("bluetooth")) {
        rx += QLatin1Char(' ') + tr("(no Bluetooth device)");
    }
    QString tx;
    if (!usingDeviceMicrophone()) {
        tx = tr("the radio's microphone");
    } else if (inKind == QLatin1String("builtin")) {
        tx = tr("%1's microphone").arg(thisDevice);
    } else if (inKind == QLatin1String("none")) {
        tx = tr("no microphone");
    } else if (inKind == QLatin1String("other")) {
        tx = inName.isEmpty() ? tr("not known") : inName;
    } else {
        // A headset's own: its name once, then "microphone".
        tx = tr("%1 microphone").arg(inName.isEmpty() ? tr("headset") : inName);
    }
    const QVariantMap now{{QStringLiteral("rx"), rx},
                          {QStringLiteral("tx"), tx},
                          {QStringLiteral("icon"), icon},
                          {QStringLiteral("headsetNear"), icon == QLatin1String("headset") || !unused.isEmpty()}};
    if (now != m_audioRouteNow) {
        m_audioRouteNow = now;
        qCInfo(lcMobile).noquote() << "audio route now: receive" << rx << "| transmit" << tx;
        emit audioRouteNowChanged();
    }
}

void MobileEngine::setAudioOutput(const QString& mode)
{
    if (mode == audioOutput()) {
        return;
    }
#ifdef Q_OS_ANDROID
    const bool leavingHeadsetLink = headsetInUse();
#endif
    AppSettings::instance().setValue(QStringLiteral("MobileAudioOutput"), mode);
    AppSettings::instance().save();
    setAudioOutputMode(audioOutput());
    applyAudioOutputDevice();
    watchHeadsetLink();
    qCInfo(lcMobile).noquote() << "audio output:" << audioOutput();
#ifdef Q_OS_ANDROID
    // From a headset's call link to its music link (Mattias SM6YEC, beta
    // 120: Bluetooth media chosen while connected, no receive at all): the
    // stream opened 0.3 s after the change, while Android still had the call
    // link up, and a stream stays where it opened. Opened once more when the
    // link has had time to go.
    if (leavingHeadsetLink && audioOutput() == QLatin1String("Bluetooth") && m_connected && m_audio) {
        QTimer::singleShot(1500, this, [this] {
            if (m_connected && m_audio && audioOutput() == QLatin1String("Bluetooth")) {
                qCInfo(lcMobile) << "receive opened again on the media route, the headset's call link let go";
                QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
            }
        });
    }
#endif
    emit audioCompressionChanged();
}

// Android: Qt opens the receive and microphone streams each on one device
// (an AAudio stream with that device's id), and Android's routing (the
// communication device, the speakerphone) does not move them afterwards:
// with Bluetooth on, Speaker kept playing in the Bluetooth device and the
// microphone was the headset's in every choice (beta 37, the user's phone;
// a Bluetooth microphone also turns the link to hands-free, so Bluetooth
// media lost its sound). Speaker opens the receive stream on the built-in
// speaker; Auto on Qt's default output (a wired or USB headset first, then a
// Bluetooth headset's call device); Bluetooth media on the headset's music
// device, which the app's copy of Qt's device list names "Bluetooth media"
// (roadmap 219: Qt showed one Bluetooth device only, on the user's phone the
// call device, so the choice could not open the music device), and on the
// phone's speaker when there is none (the headset off, or its media audio
// off in Android's settings): never on a call device whose link is not up.
// The microphone: Auto Qt's default input (a Bluetooth headset's first),
// Speaker and Bluetooth the device's own. Running streams restart on the new
// device.
void MobileEngine::applyAudioOutputDevice()
{
#ifdef Q_OS_ANDROID
    if (!m_audio) {
        return;
    }
    const auto named = [](const QList<QAudioDevice>& devices, QLatin1String description) {
        for (const QAudioDevice& candidate : devices) {
            if (candidate.description() == description) {
                return candidate;
            }
        }
        return QAudioDevice{};
    };
    const QString mode = audioOutput();
    const AndroidAudioDevices devices = androidAudioDevices();
    QAudioDevice output;
    if (mode == QLatin1String("Speaker")) {
        output = named(devices.outputs, QLatin1String("Built in speaker"));
    } else if (mode == QLatin1String("Bluetooth")) {
        output = named(devices.outputs, QLatin1String("Bluetooth media"));
        if (output.isNull()) {
            output = named(devices.outputs, QLatin1String("Built in speaker"));
        }
    }
    const QAudioDevice input = mode == QLatin1String("Auto")
        ? QAudioDevice{} : named(devices.inputs, QLatin1String("Built in microphone"));
    if (m_outputDeviceApplied && output.id() == m_outputDeviceId && input.id() == m_inputDeviceId) {
        return;
    }
    m_outputDeviceApplied = true;
    m_outputDeviceId = output.id();
    m_inputDeviceId = input.id();
    const auto name = [](const QAudioDevice& device) {
        return device.isNull() ? QStringLiteral("the system default") : device.description();
    };
    qCInfo(lcMobile).noquote() << "audio devices: output" << name(output) << "/ microphone" << name(input);
    // The microphone first: opening it can change Android's route, which
    // ends a receive stream opened before it.
    // Receive opens again if the change left it stopped (an open refused
    // while Android changed the route, beta 39: it stayed silent).
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, output, input, connected = m_connected] {
        audio->setInputDevice(input, AudioDeviceSelection::Fallback);
        audio->setOutputDevice(output, AudioDeviceSelection::Fallback);
        if (connected) {
            audio->restartRxSoon();
        }
    }, Qt::QueuedConnection);
#endif
}

// Android, Auto with a Bluetooth headset: Android brings the headset's
// hands-free link up a moment after the route is asked for, and a receive
// stream opened before it stays where it opened. From Speaker the route
// change ended the stream and it reopened on the headset; from Bluetooth
// media it stayed on the headset's music link, which the headset shuts while
// hands-free is up: no sound in the headset until the next change (beta 41).
// Every quarter second for 4 s: when the link came up after receive opened,
// receive opens again; with no word from Android in 4 s but the headset as
// the route, once anyway.
void MobileEngine::watchHeadsetLink()
{
#ifdef Q_OS_ANDROID
    if (!m_connected || audioOutput() != QLatin1String("Auto")) {
        m_headsetLinkTimer.stop();
        return;
    }
    m_headsetLinkTicks = 0;
    m_headsetLinkTimer.start();
#endif
}

// Android: receive opened again on a headset's link that came up at
// linkUpMs, unless an opening that was under way meanwhile has landed on the
// link already. (The engine tries again by itself half a second after an
// opening that failed while the link was coming up; opening receive once
// more on top of that cost another 0.7 s of silence: the user's phone, the
// preview of beta 122.) Looked at on the audio thread, after whatever it was
// doing. 0: no link time known, opened again as it is.
void MobileEngine::reopenRxOnHeadsetLink(qint64 linkUpMs)
{
#ifdef Q_OS_ANDROID
    if (!m_audio) {
        return;
    }
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, linkUpMs] {
        if (linkUpMs > 1 && audio->rxStartedAtMs() > linkUpMs) {
            qCInfo(lcMobile) << "receive had opened on the headset's link meanwhile: left as it is";
            return;
        }
        audio->reopenRx();
    }, Qt::QueuedConnection);
#else
    Q_UNUSED(linkUpMs);
#endif
}

// Roadmap 404 (Larry Averbeck W9FLA, beta 144, a Galaxy Tab SM-X230 with
// Soundcore earbuds on Audio output Auto): the headset's hands-free (call)
// link shares the tablet's 2.4 GHz radio with its Wi-Fi, and its fixed time
// slots starved the Wi-Fi: the radio's packets went missing about 2 s after
// the link came up and the radio stopped answering pings about 11 s into
// each session, seven sessions in two minutes. A link lost within a minute
// of connecting with that link up, twice in a row: Bluetooth media instead
// (the headset's music link, this device's microphone), saying why. On 5 GHz
// Wi-Fi the call link held a whole session.
void MobileEngine::callLinkLossCheck()
{
#ifdef Q_OS_ANDROID
    const qint64 linkUpMs = QJniObject::callStaticMethod<jlong>("fi/oh6oksa/oksasdr/Platform", "scoUpAt");
    const qint64 heldMs = m_connectedClock.isValid() ? m_connectedClock.elapsed() : -1;
    if (audioOutput() != QLatin1String("Auto") || linkUpMs == 0 || heldMs < 0 || heldMs > 60000) {
        m_callLinkLosses = 0;
        return;
    }
    ++m_callLinkLosses;
    qCInfo(lcMobile).noquote() << QStringLiteral("link lost %1 s into the session with the headset's call link up (%2 in a row)")
                                      .arg(heldMs / 1000.0, 0, 'f', 1)
                                      .arg(m_callLinkLosses);
    if (m_callLinkLosses < 2) {
        return;
    }
    m_callLinkLosses = 0;
    qCInfo(lcMobile) << "the headset's call link stopped the network twice: audio output Bluetooth media";
    setAudioOutput(QStringLiteral("Bluetooth"));
    setLastError(tr("The Bluetooth headset's call link stopped the network twice: Audio output is now Bluetooth "
                    "media (the headset's music link, this device's microphone). 5 GHz Wi-Fi lets the call link "
                    "work; Auto again in Controls › Audio."));
#endif
}

void MobileEngine::testReceiveFailures(int n)
{
    if (!m_audio) {
        return;
    }
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, n] {
        audio->testFailRxOpens(n);
        audio->reopenRx();
    }, Qt::QueuedConnection);
}

// Receive that could not be opened, tried again (AudioEngine::rxOpenFailed).
// why: nullptr for the slow retry (one open, the wait doubles), else the
// reason (the app came to the front: the wait starts again at 5 s and the
// engine tries for a few seconds, as a route that just came back needs).
void MobileEngine::retryReceiveOpen(const char* why)
{
    if (!m_connected || !m_audio) {
        m_rxRetryTimer.stop();
        m_rxRetryMs = 0;
        return;
    }
    // The play-and-record session first (iOS: lost to an interruption).
    configureAudioSession();
    if (why) {
        qCInfo(lcMobile).noquote() << "receive: opening it again," << why;
        m_rxRetryTimer.stop();
        m_rxRetryMs = 0;
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->restartRxSoon(); }, Qt::QueuedConnection);
    } else {
        qCInfo(lcMobile).noquote() << "receive: opening it again after" << m_rxRetryMs / 1000 << "s";
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->tryRxOnce(); }, Qt::QueuedConnection);
    }
}

// Android, twice a second: a Bluetooth headset's route kept while it is the
// Auto route (roadmap 201 and 214; the members' comments have the story).
// It mends only a link it has itself seen up, and what it does at each step
// is what the app or the user's hand did before. What its first run on a
// device showed is in it (the user's OnePlus Open with a Jabra Evolve2 65,
// beta 121): an answer with no route is a try that failed while Android
// still lists the headset, never "no headset"; a phone call's route is left
// alone; and back in front nothing is renewed while the link is up.
void MobileEngine::headsetKeeperTick()
{
#ifdef Q_OS_ANDROID
    // Nothing asked of Android's audio service while a call to it is still
    // out (roadmap 221: it can take 15 s over one while a headset with a
    // music link goes, and the app stood still with it).
    if (androidAudioBusy()) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool inUse = m_connected && m_audio && headsetInUse();
    // The microphone that stays open (roadmap 216) follows the route. It is
    // open for the headset's link while the headset is the route and for
    // itself otherwise, so when the route is taken or let go the reason
    // changes and the microphone stays open through it; a stream stays on
    // the device it opened on, so the audio engine moves it when the default
    // input is another now (a headset that went or came back; nothing when
    // it is on the right one already: a headset's microphone shut and opened
    // at once is what left the user's headset chirping, roadmap 144). And it
    // is not held through a phone call: Android's audio mode says one.
    const int mode = m_connected ? androidAudioMode() : 0;
    const bool phoneCall = mode == 1 || mode == 2 || mode == 4;
    const bool routeChanged = inUse != m_headsetRouteSeen;
    const bool micRecheck = routeChanged || phoneCall != m_phoneCall;
    m_headsetRouteSeen = inUse;
    m_phoneCall = phoneCall;
    if (routeChanged && m_connected && m_audio) {
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reseatTxOnDefaultInput(); }, Qt::QueuedConnection);
    }
    // Bluetooth media: the headset's music device looked for every 5 s too
    // (roadmap 219). The word of a device's going or coming arrives while
    // Android's audio service stands (up to 15 s as a headset goes, roadmap
    // 221) and the device list cannot be read then, so the change would be
    // missed: the audio engine falls back to Qt's default by itself, which
    // with the headset still listed is its call device, silent in this
    // choice. Nothing happens while the device is the same.
    if (m_connected && m_audio && now >= m_mediaDeviceLookAtMs && audioOutput() == QLatin1String("Bluetooth")) {
        m_mediaDeviceLookAtMs = now + 5000;
        applyAudioOutputDevice();
    }
    if (!inUse) {
        if (m_headsetMicHold || micRecheck) {
            m_headsetMicHold = false;
            updateMicCheck();
        }
        m_headsetBadSinceMs = 0;
        m_headsetTries = 0;
        m_headsetNoticeShown = false;
        m_headsetWasAway = false;
        m_headsetCycleUntilMs = 0;
        m_headsetLinkSeenUp = false;
        m_headsetGaveUp = false;
        m_headsetNextTryMs = 0;
        m_headsetInCall = false;
        m_headsetMicClosedMs = 0;
        // With the choice Auto, a Bluetooth headset Android lists is taken
        // when it is not the route: one that was the route and went off the
        // list and came back, and one switched on after connecting (roadmap
        // 223: it waited for the first PTT, an Audio output change or a new
        // connect). Looked for every 5 s, not during a phone call.
        if (!m_connected || !m_audio || audioOutput() != QLatin1String("Auto")) {
            m_headsetLost = false;
            return;
        }
        if (now < m_headsetLookAtMs) {
            return;
        }
        m_headsetLookAtMs = now + 5000;
        const int lostMode = androidAudioMode();
        if (lostMode == 1 || lostMode == 2 || lostMode == 4) {
            return;
        }
        if (!headsetListed()) {
            m_headsetNoRouteSaid = false;
            return;
        }
        const bool wasLost = m_headsetLost;
        reapplyAudioRoute();
        applyAudioOutputDevice();
        if (headsetInUse()) {
            m_headsetLost = false;
            m_headsetNoRouteSaid = false;
            qCInfo(lcMobile).noquote() << (wasLost ? "headset route: Android lists a Bluetooth headset again, its route taken ("
                                                   : "headset route: a Bluetooth headset switched on, its route taken (")
                                              + headsetState() + ")";
            QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
            watchHeadsetLink();
        } else {
            // Listed, but Android gave it no route (another device may hold
            // it): looked at again in 20 s, said in the log once.
            m_headsetLookAtMs = now + 20000;
            if (!std::exchange(m_headsetNoRouteSaid, true)) {
                qCInfo(lcMobile) << "headset route: a Bluetooth headset is listed but Android gave it no route: tried again every 20 s";
            }
        }
        return;
    }
    if (m_headsetLost) {
        // The route was taken by an answer that came after the tick that
        // asked for it (Android's audio service was slow): receive opens on
        // it now.
        qCInfo(lcMobile).noquote() << "headset route: taken after a slow answer from Android (" + headsetState() + ")";
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
        watchHeadsetLink();
    }
    m_headsetLost = false;
    const Qt::ApplicationState appState = QGuiApplication::applicationState();
    // In front: also while another window has the focus for a moment (a
    // system dialog, the notification shade); the background begins when
    // the app is suspended or hidden.
    const bool inFront = appState == Qt::ApplicationActive || appState == Qt::ApplicationInactive;
    if (!inFront) {
        m_headsetWasAway = true;
    }
    // A phone call (the phone rings, a call is on or being screened): the
    // headset's route is the call's. Nothing is asked of Android and the
    // microphone is not held; when the call has ended the link is looked at
    // afresh, as after any drop. (Beta 121 read a call made with the app in
    // the background as a drop and asked for the route in the middle of it.)
    if (phoneCall) {
        if (!m_headsetInCall) {
            m_headsetInCall = true;
            qCInfo(lcMobile).noquote() << QStringLiteral("a phone call (audio mode %1): the headset's route left alone until it has ended")
                                              .arg(mode);
        }
        if (m_headsetMicHold || micRecheck) {
            m_headsetMicHold = false;
            updateMicCheck();
        }
        m_headsetBadSinceMs = 0;
        m_headsetTries = 0;
        m_headsetGaveUp = false;
        m_headsetNextTryMs = 0;
        return;
    }
    if (m_headsetInCall) {
        m_headsetInCall = false;
        qCInfo(lcMobile).noquote() << "the phone call has ended: the headset's link looked at again (" + headsetState() + ")";
    }
    // The route taken (again): receive opens on it, and the link watch opens
    // it once more if the link comes up after that.
    const auto take = [this] {
        if (!m_connected || !m_audio) {
            return;
        }
        const QString route = reassertHeadsetRoute();
        if (androidAudioBusy()) {
            return;   // the request is still out: nothing is known yet
        }
        if (route.isEmpty()) {
            if (headsetInUse() && headsetListed()) {
                // Android lists the headset but gave it no route this time:
                // a try that failed, not the end. The route stays the
                // headset's and the next try comes a second later. (Beta
                // 121 took one such answer for "no headset", went to the
                // phone's own route and never looked for the headset again:
                // the user's phone, a link that had dropped by itself.)
                m_headsetNextTryMs = QDateTime::currentMSecsSinceEpoch() + 1000;
                qCInfo(lcMobile) << "headset route: Android gave the headset no route this time (it is still listed): tried again in a second";
                return;
            }
            // Not listed: switched off or out of reach. The phone's own
            // route, and the headset looked for every 5 s (above).
            qCInfo(lcMobile) << "headset route: Android lists no Bluetooth headset any more: the phone's own route until one is listed again";
            reapplyAudioRoute();
            applyAudioOutputDevice();
            m_headsetLost = !headsetInUse() && audioOutput() == QLatin1String("Auto");
            m_headsetLookAtMs = QDateTime::currentMSecsSinceEpoch() + 5000;
        }
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->reopenRx(); }, Qt::QueuedConnection);
        if (headsetInUse()) {
            watchHeadsetLink();
        }
    };
    if (inFront && m_headsetWasAway && appState == Qt::ApplicationActive) {
        m_headsetWasAway = false;
        m_headsetGaveUp = false;
        m_headsetBadSinceMs = 0;
        m_headsetTries = 0;
        m_headsetNextTryMs = 0;
        // Back in front with the link down: the route let go and taken
        // again at once, for a headset used over its call link alone (its
        // media audio off in Android's settings: the user's phone stayed
        // silent after the background until this was done by hand). With
        // the link up nothing is done: the keeper mends a drop in the
        // background too, and renewing a link that was up cost a needless
        // second and a half of silence (the user's phone, beta 121).
        if (!headsetRouteOk()) {
            const QString state = headsetState();
            if (state.contains(QLatin1String("media audio off"))) {
                m_headsetCycleUntilMs = now + 1600;
                qCInfo(lcMobile).noquote() << "back in front with the Bluetooth headset's link down: its route let go and taken again ("
                                                  + state + ")";
                dropHeadsetRoute();
                QTimer::singleShot(700, this, take);
            }
        }
    }
    // The microphone held open for the link: this device's microphone, the
    // app in front (in the background Android does not let it stay open),
    // not during the route's own round above, and only once the microphone
    // is allowed (never asked for from here).
    bool hold = inFront && now >= m_headsetCycleUntilMs
        && m_session.radioModel().transmitModel().micSelection() == kDeviceMicSelection;
    if (hold && !m_headsetMicHold) {
        hold = qApp->checkPermission(QMicrophonePermission{}) == Qt::PermissionStatus::Granted;
    }
    if (hold != m_headsetMicHold) {
        if (!hold && !inFront) {
            // The app left the front: the microphone closes and the headset
            // stays the route. The app's call mode is taken again first, so
            // that the link holds through the closing (roadmap 218; until
            // then it dropped here every time and was back three seconds
            // later). The moment is kept: a link that drops all the same is
            // taken again at once.
            holdHeadsetMode();
            m_headsetMicClosedMs = now;
        }
        m_headsetMicHold = hold;
        updateMicCheck();
    } else if (micRecheck) {
        updateMicCheck();
    }
    // Not judged during that round, while transmitting (receive is silent
    // then), nor while a change of route is being followed already (the
    // link watch).
    if (now < m_headsetCycleUntilMs || m_pttHeld || radioTransmitting() || m_headsetLinkTimer.isActive()) {
        return;
    }
    if (headsetRouteOk()) {
        if (m_headsetBadSinceMs != 0) {
            // The link came back: a receive stream opened before it stays
            // where it opened, so it opens again on the link.
            const qint64 linkUpMs = QJniObject::callStaticMethod<jlong>("fi/oh6oksa/oksasdr/Platform", "scoUpAt");
            const bool reopen = linkUpMs > 1 && m_audio->rxStartedAtMs() < linkUpMs;
            qCInfo(lcMobile).noquote() << QStringLiteral("headset link back after %1 ms (%2 tries)%3")
                                              .arg(now - m_headsetBadSinceMs).arg(m_headsetTries)
                                              .arg(reopen ? QStringLiteral(": receive opened again on it") : QString());
            if (reopen) {
                reopenRxOnHeadsetLink(linkUpMs);
            }
            if (m_headsetNoticeShown) {
                setLastError({});
            }
        }
        m_headsetLinkSeenUp = true;
        m_headsetBadSinceMs = 0;
        m_headsetTries = 0;
        m_headsetNoticeShown = false;
        m_headsetGaveUp = false;
        m_headsetNextTryMs = 0;
        return;
    }
    // Down. A drop only if it has been up: a headset or phone that gives no
    // link state is not touched.
    if (!m_headsetLinkSeenUp) {
        return;
    }
    if (m_headsetBadSinceMs == 0) {
        m_headsetBadSinceMs = now;
        // A change in progress gets its moment, 1.5 s. Not a drop right
        // after the app itself closed the held microphone: its cause is
        // known, and the route is taken again at once (roadmap 218: that
        // wait was half of the three seconds of silence when the app left
        // the front).
        const bool ownClose = m_headsetMicClosedMs != 0 && now - m_headsetMicClosedMs < 3000;
        m_headsetNextTryMs = ownClose ? now : now + 1500;
        if (!ownClose) {
            return;
        }
    }
    if (now < m_headsetNextTryMs) {
        return;
    }
    // 1.5 s into the drop the route is taken again, as after a
    // transmission; from the third time it is let go first and taken 0.7 s
    // later (what Audio output > Speaker and back to Auto does by hand);
    // 3 s apart, five times. After those, once every 20 s for as long as
    // Android lists the headset: a link that Android refuses now may be
    // given later, and the sound must not stay off the headset for good.
    constexpr int kTries = 5;
    const qint64 badMs = now - m_headsetBadSinceMs;
    if (m_headsetGaveUp) {
        m_headsetNextTryMs = now + 20000;
        qCInfo(lcMobile).noquote() << QStringLiteral("headset link down for %1 s (%2): the route taken again, one try every 20 s")
                                          .arg(badMs / 1000).arg(headsetState());
        take();
        return;
    }
    if (m_headsetTries >= kTries) {
        m_headsetGaveUp = true;
        m_headsetNextTryMs = now + 20000;
        qCWarning(lcMobile).noquote() << QStringLiteral("headset link still down after %1 tries (%2): one try every 20 s from now")
                                             .arg(m_headsetTries).arg(headsetState());
        if (inFront && !m_headsetNoticeShown) {
            m_headsetNoticeShown = true;
            setLastError(tr("No receive on the Bluetooth headset: Android does not open its call link. "
                            "In Controls › Audio choose Audio output › Speaker, then Auto again, or connect the headset again."));
        }
        return;
    }
    ++m_headsetTries;
    m_headsetNextTryMs = now + 3000;
    qCWarning(lcMobile).noquote() << QStringLiteral("headset link down for %1 ms (%2): the route %3, try %4 of %5")
                                         .arg(badMs).arg(headsetState(),
                                              m_headsetTries <= 2 ? QStringLiteral("taken again")
                                                                  : QStringLiteral("let go and taken again"))
                                         .arg(m_headsetTries).arg(kTries);
    if (m_headsetTries <= 2) {
        take();
    } else {
        // Let go for real: while the microphone is held open on the headset,
        // Qt's own request for the headset stands beside the app's (roadmap
        // 218), so the microphone closes for the round too.
        m_headsetCycleUntilMs = now + 1600;
        if (m_headsetMicHold) {
            m_headsetMicHold = false;
            updateMicCheck();
        }
        dropHeadsetRoute();
        QTimer::singleShot(700, this, take);
    }
#endif
}

void MobileEngine::applyAudioBuffer()
{
    const QString mode = audioBuffer();
    const int capMs = mode == QLatin1String("Low") ? 100 : mode == QLatin1String("Smooth") ? 400 : 200;
    const int prebufferMs = mode == QLatin1String("Low") ? 0 : mode == QLatin1String("Smooth") ? 150 : 60;
    AudioEngine* audio = m_audio;
    QMetaObject::invokeMethod(audio, [audio, capMs, prebufferMs] {
        audio->setRxBufferCapMs(capMs);
        audio->setReceivePresentationDelays(prebufferMs, 0);
    }, Qt::QueuedConnection);
    qCInfo(lcMobile).noquote() << QStringLiteral("receive audio buffer: %1 (%2 ms, prebuffer %3 ms)")
                                      .arg(mode).arg(capMs).arg(prebufferMs);
}

QString MobileEngine::audioCompression() const
{
    const QString v = AppSettings::instance().value(kMobileAudioCompressionKey, QStringLiteral("Auto")).toString();
    return (v == QLatin1String("Opus") || v == QLatin1String("None")) ? v : QStringLiteral("Auto");
}

void MobileEngine::setAudioCompression(const QString& mode)
{
    if (mode == audioCompression()) {
        return;
    }
    AppSettings::instance().setValue(kMobileAudioCompressionKey, mode);
    AppSettings::instance().save();
    emit audioCompressionChanged();
}

void MobileEngine::applyAudioCompression(const QHostAddress& radio, bool wan)
{
    const QString choice = audioCompression();
    QString core = choice;   // the core's AudioCompression: Auto, Opus or None
    QString why;
    if (choice == QLatin1String("Auto")) {
        // Uncompressed only on the radio's own network: through a VPN or a
        // router (another subnet, maybe a slow link: the ThinkPad lost a
        // third of every stream, FT8 decoding nothing, with four
        // panadapters, four DAX streams and uncompressed audio) Opus.
        const RadioPath path = wan ? RadioPath::Local : radioPath(radio);
        if (wan) {
            why = QStringLiteral("SmartLink");
        } else if (path == RadioPath::Vpn) {
            core = QStringLiteral("Opus");
            why = QStringLiteral("VPN");
        } else if (path == RadioPath::Routed) {
            core = QStringLiteral("Opus");
            why = QStringLiteral("the radio on another network");
        }
    }
    AppSettings::instance().setValue(QStringLiteral("AudioCompression"), core);
    const bool opus = core == QLatin1String("Opus") || (core == QLatin1String("Auto") && wan);
    m_audioCodingInUse = opus ? (why.isEmpty() ? QStringLiteral("Opus") : QStringLiteral("Opus (%1)").arg(why))
                              : QStringLiteral("Uncompressed");
    qCInfo(lcMobile).noquote() << "receive audio:" << m_audioCodingInUse << "(setting" << choice + ")";
    emit audioCompressionChanged();
}

namespace {
const QString kBandPlanKey = QStringLiteral("MobileBandPlan");
}

QString MobileEngine::bandPlan() const
{
    // Unset: IARU Region 1 (the app's first users are in Europe); "Off"
    // hides the strip.
    const QString v = AppSettings::instance().value(kBandPlanKey, QStringLiteral("IARU Region 1")).toString();
    return v == QLatin1String("Off") ? QString() : v;
}

void MobileEngine::setBandPlan(const QString& name)
{
    const QString stored = name.isEmpty() ? QStringLiteral("Off") : name;
    AppSettings::instance().setValue(kBandPlanKey, stored);
    AppSettings::instance().save();
    if (!name.isEmpty()) {
        m_bandPlan.setActivePlan(name);
    }
    planRegionNow();
    emit bandPlanChanged();
}

QStringList MobileEngine::bandPlans() const
{
    return m_bandPlan.availablePlans();
}

QVariantList MobileEngine::atuPreTuneBands() const
{
    // Upstream's table (AtuPreTuneDialog.cpp, #2624): a search window per
    // band, the edges from the band plan's segments in it, and the IARU R1
    // segment size.
    struct BandSpec {
        const char* name;
        double lowMhz;
        double highMhz;
        int segmentKhz;
    };
    static constexpr BandSpec kBands[] = {
        {"160m", 1.6, 2.1, 9},     {"80m", 3.3, 4.1, 9},      {"60m", 5.2, 5.5, 9},
        {"40m", 6.9, 7.4, 25},     {"30m", 10.0, 10.2, 25},   {"20m", 13.9, 14.5, 51},
        {"17m", 18.0, 18.3, 51},   {"15m", 20.9, 21.6, 75},   {"12m", 24.8, 25.1, 75},
        {"10m", 27.9, 30.0, 75},   {"6m", 49.0, 54.5, 101},
    };
    QVariantList out;
    for (const BandSpec& band : kBands) {
        QVariantList points;
        const double segMhz = band.segmentKhz / 1000.0;
        for (const BandPlanManager::Region& r : m_bandPlan.contiguousRegionsForBand(band.lowMhz, band.highMhz)) {
            // A channel narrower than a segment (60 m's): its middle.
            if (r.highMhz - r.lowMhz < segMhz) {
                points.append((r.lowMhz + r.highMhz) / 2.0);
                continue;
            }
            for (double f : computeCenters(r.lowMhz, r.highMhz, band.segmentKhz)) {
                points.append(f);
            }
        }
        if (!points.isEmpty()) {
            out.append(QVariantMap{{QStringLiteral("name"), QString::fromLatin1(band.name)},
                                   {QStringLiteral("points"), points}});
        }
    }
    return out;
}

QVector<BandPlanManager::Segment> MobileEngine::bandPlanSegments() const
{
    if (bandPlan().isEmpty() || m_bandPlan.activePlanName() != bandPlan()) {
        return {};
    }
    return m_bandPlan.segments();
}

const QString kBandPlanLockKey = QStringLiteral("MobileBandPlanLock");

bool MobileEngine::bandPlanLock() const
{
    return AppSettings::instance().value(kBandPlanLockKey, QStringLiteral("False")).toString()
           == QLatin1String("True");
}

void MobileEngine::setBandPlanLock(bool on)
{
    if (on == bandPlanLock()) {
        return;
    }
    AppSettings::instance().setValue(kBandPlanLockKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "band plan lock:" << (on ? "on" : "off");
    emit bandPlanChanged();
    setLastError(on ? tr("Band plan lock on: the band plan (%1) sets the mode on HF, and PLAN by the mode "
                         "shows it. Tap PLAN to unlock.")
                          .arg(m_bandPlan.activePlanName())
                    : tr("Band plan lock off: any mode on any frequency."));
    // On: the part the slice is in sets its mode now.
    m_planRegionAt.clear();
    followBandPlanMode();
}

namespace {

enum class PlanUse { None, Cw, Phone, All };

// What a band plan segment is for (labels across the bundled plans): CW,
// CW DX, CW QRP, CW 15W, CW/BCN are CW; PHONE, SSB, SSB DX phone; ALL,
// ALLA all modes (phone by default). Mixed ones (CW/USB/DATA, CW/SSB,
// SSB/DIGI, CW/NB), data, beacons, AM and FM give no mode and allow any.
PlanUse segmentUse(const BandPlanManager::Segment& seg)
{
    // An all-mode row the plan gives to digimodes ("Digimodes", the SSA's
    // "Digimoder": 1.840-1.843 with FT8, 14.101-14.112 ...) sets no mode, as
    // while those rows were labelled DIGI (roadmap 152): phone by default
    // there would turn a digi slice to SSB on its way in.
    if (seg.usage.contains(QLatin1String("digimod"), Qt::CaseInsensitive)) {
        return PlanUse::None;
    }
    static const QRegularExpression power(QStringLiteral("\\s+\\d+W$"));
    QString label = seg.label.trimmed().toUpper();
    label.remove(power);
    static const QStringList cw{QStringLiteral("CW"), QStringLiteral("CW DX"), QStringLiteral("CW QRP"),
                                QStringLiteral("CW/BCN")};
    static const QStringList phone{QStringLiteral("PHONE"), QStringLiteral("SSB"), QStringLiteral("SSB DX")};
    static const QStringList all{QStringLiteral("ALL"), QStringLiteral("ALLA")};
    if (cw.contains(label)) {
        return PlanUse::Cw;
    }
    if (phone.contains(label)) {
        return PlanUse::Phone;
    }
    if (all.contains(label)) {
        return PlanUse::All;
    }
    return PlanUse::None;
}

// The amateur band a frequency is in ("20m"), or empty.
QString bandOf(double mhz)
{
    for (const BandDef& b : kBands) {
        if (mhz >= b.lowMhz && mhz <= b.highMhz) {
            return QString::fromLatin1(b.name);
        }
    }
    return {};
}

} // namespace

const BandPlanManager::Segment* MobileEngine::bandPlanSegmentAt(double mhz) const
{
    // HF only: above 30 MHz the plans' "all modes" segments are FM and
    // repeaters too. The plan on the spectrum, or with the strip off the
    // one last chosen.
    if (mhz <= 0.0 || mhz >= 30.0) {
        return nullptr;
    }
    for (const BandPlanManager::Segment& s : m_bandPlan.segments()) {
        if (mhz >= s.lowMhz && mhz < s.highMhz) {
            return &s;
        }
    }
    return nullptr;
}

QString MobileEngine::bandPlanMode(double mhz, QString* region) const
{
    const BandPlanManager::Segment* seg = bandPlanSegmentAt(mhz);
    if (!seg) {
        return {};
    }
    const PlanUse use = segmentUse(*seg);
    if (region) {
        // The region: the segment and the touching ones of the same use (CW
        // DX and CW, or two phone segments, are one part).
        const QVector<BandPlanManager::Segment>& segs = m_bandPlan.segments();
        double low = seg->lowMhz;
        double high = seg->highMhz;
        for (bool grew = use != PlanUse::None; grew;) {
            grew = false;
            for (const BandPlanManager::Segment& s : segs) {
                if (segmentUse(s) != use) {
                    continue;
                }
                if (std::abs(s.highMhz - low) < 1e-6) {
                    low = s.lowMhz;
                    grew = true;
                } else if (std::abs(s.lowMhz - high) < 1e-6) {
                    high = s.highMhz;
                    grew = true;
                }
            }
        }
        *region = QStringLiteral("%1-%2").arg(low, 0, 'f', 4).arg(high, 0, 'f', 4);
    }
    switch (use) {
    case PlanUse::Cw:
        return QStringLiteral("CW");
    case PlanUse::Phone:
    case PlanUse::All: {
        // LSB under 10 MHz, but USB on 60 m (channel and band use alike).
        const double mid = (seg->lowMhz + seg->highMhz) / 2.0;
        const bool sixty = mid >= 5.25 && mid < 5.45;
        return (mid < 10.0 && !sixty) ? QStringLiteral("LSB") : QStringLiteral("USB");
    }
    case PlanUse::None:
        break;
    }
    return {};
}

QStringList MobileEngine::bandPlanModesAt(double mhz) const
{
    // Empty: any mode. RADE is voice too: DIGU / DIGL with it on.
    const BandPlanManager::Segment* seg = bandPlanSegmentAt(mhz);
    switch (seg ? segmentUse(*seg) : PlanUse::None) {
    case PlanUse::Cw:
        return {QStringLiteral("CW")};
    case PlanUse::Phone: {
        QStringList voice{QStringLiteral("LSB"), QStringLiteral("USB"), QStringLiteral("AM"),
                          QStringLiteral("SAM"), QStringLiteral("FM"), QStringLiteral("NFM"),
                          QStringLiteral("DFM")};
        if (radeActive()) {
            voice << QStringLiteral("DIGU") << QStringLiteral("DIGL");
        }
        return voice;
    }
    case PlanUse::All:
    case PlanUse::None:
        break;
    }
    return {};
}

QStringList MobileEngine::bandPlanModes() const
{
    return (bandPlanLock() && m_slice) ? bandPlanModesAt(m_slice->frequency()) : QStringList{};
}

bool MobileEngine::chooseMode(const QString& mode)
{
    if (!m_slice) {
        return false;
    }
    const QStringList allowed = bandPlanModes();
    if (!allowed.isEmpty() && !allowed.contains(mode)) {
        refusePlanMode(mode);
        return false;
    }
    setMode(mode);
    return true;
}

void MobileEngine::refusePlanMode(const QString& mode)
{
    const double mhz = m_slice ? m_slice->frequency() : 0.0;
    const QStringList allowed = bandPlanModesAt(mhz);
    qCInfo(lcMobile) << "band plan lock:" << mode << "refused at" << mhz << "MHz, allowed" << allowed;
    setLastError(tr("Band plan lock: %1 is not used at %2 MHz (here: %3). Tap PLAN by the mode to unlock.")
                     .arg(mode, QString::number(mhz, 'f', 3), allowed.join(QStringLiteral(", "))));
}

void MobileEngine::planRegionNow()
{
    m_planRegionAt.clear();
    if (m_slice) {
        bandPlanMode(m_slice->frequency(), &m_planRegionAt);
    }
    emit bandPlanRegionChanged();
}

void MobileEngine::followBandPlanMode()
{
    if (!m_slice) {
        return;
    }
    QString region;
    const QString planMode = bandPlanMode(m_slice->frequency(), &region);
    // Only a move into another part sets the mode: a mode chosen inside the
    // part (one it allows) stays while tuning there.
    if (region == m_planRegionAt) {
        return;
    }
    m_planRegionAt = region;
    emit bandPlanRegionChanged();
    if (!bandPlanLock() || !m_connected || planMode.isEmpty() || radioTransmitting()) {
        return;
    }
    const QString current = m_slice->mode();
    const QStringList allowed = bandPlanModesAt(m_slice->frequency());
    const bool fits = allowed.isEmpty() || allowed.contains(current);
    // A spot, memory or band button (FTx's bands too) that set a mode the
    // part allows just now wins; RADE stays on in a phone or all-mode part.
    const bool justSet = m_modeSetClock.isValid() && m_modeSetClock.elapsed() < 1500;
    const bool radeVoice = radeActive() && (current == QLatin1String("DIGU") || current == QLatin1String("DIGL"));
    if (current == planMode || (justSet && fits) || (radeVoice && fits)) {
        return;
    }
    qCInfo(lcMobile) << "band plan lock:" << current << "->" << planMode << "at" << m_slice->frequency() << "MHz";
    if (justSet) {
        refusePlanMode(current);  // a spot's or memory's mode the part does not use: say so
    }
    setMode(planMode);
}

void MobileEngine::notePlanModeChoice()
{
    m_modeSetClock.restart();
    emit bandPlanRegionChanged();
    if (bandPlanLock()) {
        // Judged where the slice lands: a spot or memory sets the mode,
        // then the frequency.
        QTimer::singleShot(400, this, &MobileEngine::judgePlanModeChoice);
    }
}

void MobileEngine::judgePlanModeChoice()
{
    // A mode the part does not use, from a spot, a memory or another
    // station: the part's own, and the notice.
    if (!m_slice || !bandPlanLock() || !m_connected || radioTransmitting()) {
        return;
    }
    const QString mode = m_slice->mode();
    const QStringList allowed = bandPlanModesAt(m_slice->frequency());
    const QString planMode = bandPlanMode(m_slice->frequency());
    if (allowed.isEmpty() || allowed.contains(mode) || planMode.isEmpty()) {
        return;
    }
    refusePlanMode(mode);
    setMode(planMode);
}

QString MobileEngine::callsign() const
{
    return m_session.radioModel().callsign().trimmed().toUpper();
}

void MobileEngine::setCallsign(const QString& callsign)
{
    const QString call = callsign.trimmed().toUpper();
    RadioModel& rm = m_session.radioModel();
    // Empty is "no change", never "erase" (as the desktop's station field).
    if (call.isEmpty() || call == rm.callsign() || !m_connected) {
        return;
    }
    if (rm.usesFlexCommandPlane()) {
        rm.setRadioCallsign(call);
    }
    rm.setStationCallsign(call);
    qCInfo(lcMobile) << "callsign set to" << call;
    emit callsignChanged();
}

// Battery optimization on Android (roadmap 98 / 333): only read here; the
// operator sets it in OksaSDR's App info page.
void MobileEngine::readBatteryUnrestricted()
{
#ifdef Q_OS_ANDROID
    const bool on = QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/Platform", "batteryUnrestricted",
        "(Landroid/content/Context;)Z", QNativeInterface::QAndroidApplication::context().object());
    if (on != m_batteryUnrestricted) {
        m_batteryUnrestricted = on;
        qCInfo(lcMobile) << "battery optimization" << (on ? "off for OksaSDR (Unrestricted)" : "on");
        emit batteryUnrestrictedChanged();
    }
#endif
}

// Roadmap 536: a fresh install has the optimization on, and on some phones it
// ends receive in the background; nothing told that (Google Play allows no
// dialog asking the exemption). Not always the cause (538), so the notice says
// "on some phones".
void MobileEngine::batteryLinkLost()
{
    if (m_batteryUnrestricted) {
        return;
    }
    // A process Android held still finds the link dead only once it runs
    // again, so just back in front counts too.
    const bool justBack = m_displayActive && m_frontSince.isValid() && m_frontSince.elapsed() < 20000;
    if (!m_displayActive || justBack) {
        m_lostWhileAway = true;
    }
    if (justBack) {
        batteryNoticeInFront();
    }
}

void MobileEngine::batteryNoticeInFront()
{
    if (m_batteryUnrestricted) {
        m_lostWhileAway = false;
        if (m_batteryNotice) {
            m_batteryNotice = false;
            emit batteryNoticeChanged();
        }
        return;
    }
    if (!std::exchange(m_lostWhileAway, false) || m_batteryNotice) {
        return;
    }
    const QDate last = QDate::fromString(AppSettings::instance().value(kBatteryNoticeKey, QString()).toString(), Qt::ISODate);
    if (last.isValid() && std::abs(last.daysTo(QDate::currentDate())) < 7) {
        return;
    }
    AppSettings::instance().setValue(kBatteryNoticeKey, QDate::currentDate().toString(Qt::ISODate));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "battery optimization on and the radio was lost in the background: saying so";
    m_batteryNotice = true;
    emit batteryNoticeChanged();
}

void MobileEngine::dismissBatteryNotice()
{
    if (m_batteryNotice) {
        m_batteryNotice = false;
        emit batteryNoticeChanged();
    }
}

void MobileEngine::openBatterySettings()
{
#ifdef Q_OS_ANDROID
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        const QString result = QJniObject::callStaticObjectMethod("fi/oh6oksa/oksasdr/Platform", "openBatterySettings",
            "(Landroid/content/Context;)Ljava/lang/String;",
            QNativeInterface::QAndroidApplication::context().object()).toString();
        qCInfo(lcMobile).noquote() << "battery settings:" << result;
    });
#endif
}

} // namespace AetherSDR::mobile
