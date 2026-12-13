#include "SideKeys.h"

#include <QTimer>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QtDebug>
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QLoggingCategory>
#include <QObject>
#include <QSocketNotifier>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcUlanziEvdev, "oksa.mobile.ulanzi")
#endif

namespace AetherSDR::mobile {

#ifdef Q_OS_ANDROID
namespace {
std::function<void(SideKey, bool)> s_sideCallback;

// OksaActivity's native sideKey(int, boolean), on Android's UI thread: 0
// left Control, 1 right Control, 2 left Alt, 3 right Alt (SideKey's order).
void JNICALL sideKeyFromJava(JNIEnv*, jclass, jint key, jboolean pressed)
{
    if (key < 0 || key > static_cast<int>(SideKey::RightOption)) {
        return;
    }
    QCoreApplication* app = QCoreApplication::instance();
    if (!app) {
        return;
    }
    const bool down = pressed;
    const int k = key;
    QMetaObject::invokeMethod(app, [k, down] {
        if (s_sideCallback) {
            s_sideCallback(static_cast<SideKey>(k), down);
        }
    }, Qt::QueuedConnection);
}
} // namespace
#endif

// Qt's scan codes tell left and right apart on the desktop; Android's
// plugin gives none (roadmap 354), so OksaActivity reports the side keys.
bool sideKeysAvailable()
{
    return false;
}

bool paddleSideKeysAvailable()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

void startSideKeys(std::function<void(SideKey key, bool pressed)> callback)
{
#ifdef Q_OS_ANDROID
    if (s_sideCallback) {
        return;  // once
    }
    s_sideCallback = std::move(callback);
    // Java is told to call sideKey only once the native is registered (an
    // unregistered one would throw in dispatchKeyEvent and close the app).
    QJniEnvironment env;
    const JNINativeMethod methods[] = {
        {"sideKey", "(IZ)V", reinterpret_cast<void*>(sideKeyFromJava)}};
    if (env.registerNativeMethods("fi/oh6oksa/oksasdr/OksaActivity", methods, 1)) {
        QJniObject::callStaticMethod<void>("fi/oh6oksa/oksasdr/OksaActivity", "setSideKeysOn", "(Z)V", jboolean(true));
    } else {
        qWarning() << "CW keyboard paddles: the side-key bridge to Android did not register; left and right Ctrl / Alt come as one key";
    }
#else
    Q_UNUSED(callback);
#endif
}

void setSideKeysSuspended(bool)
{
}

int sideKeysSeen()
{
    return 0;
}

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
// The Ulanzi Dial on Linux (roadmap 331): its evdev node "Ulanzi Dial
// Keyboard" carries the knob (Volume Up / Down), its press (Mute), the top
// keys and the side keys (Ctrl+V / C / Y / Z) as Linux key codes, the codes
// the engine's UlanziChordDecoder takes. Grabbed while on, as the desktop's
// EvdevEncoderManager does, or the system would turn its volume and paste.
// Hot-plug: /dev/input watched, and while access is refused (no udev rule)
// a retry every 3 s, since granting it changes nothing in the directory.
namespace {
const QString kDialName = QStringLiteral("Ulanzi Dial Keyboard");
std::function<void(int, bool)> s_ulanziCallback;
bool s_ulanziOn = false;
int s_dialFd = -1;
QString s_dialName;
QString s_dialProblem;
QSocketNotifier* s_dialNotifier = nullptr;
QFileSystemWatcher* s_dialWatcher = nullptr;
QTimer* s_dialRescan = nullptr;
QTimer* s_dialRetry = nullptr;

QString inputName(const QString& event)
{
    QFile f(QStringLiteral("/sys/class/input/%1/device/name").arg(event));
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

void tell(int code, bool pressed)
{
    if (s_ulanziCallback) {
        s_ulanziCallback(code, pressed);
    }
}

void closeDial()
{
    delete s_dialNotifier;
    s_dialNotifier = nullptr;
    if (s_dialFd >= 0) {
        int grab = 0;
        ioctl(s_dialFd, EVIOCGRAB, &grab);
        ::close(s_dialFd);
        s_dialFd = -1;
        qCInfo(lcUlanziEvdev) << "Ulanzi Dial: let go of" << s_dialName;
        s_dialName.clear();
        tell(-1, false);  // anything it held is let go
        tell(-2, false);
    }
}

void readDial()
{
    input_event ev[64];
    for (;;) {
        const ssize_t n = ::read(s_dialFd, ev, sizeof(ev));
        if (n < 0 && errno == EAGAIN) {
            return;
        }
        if (n <= 0) {
            // ENODEV: the dial went (Bluetooth off, out of range): watch for it again.
            qCInfo(lcUlanziEvdev) << "Ulanzi Dial: gone (" << (n < 0 ? strerror(errno) : "end") << ")";
            closeDial();
            if (s_dialRescan) {
                s_dialRescan->start();
            }
            return;
        }
        for (ssize_t i = 0; i < n / ssize_t(sizeof(input_event)); ++i) {
            // A press and a release; a key's autorepeat (2) is no new press.
            if (ev[i].type == EV_KEY && ev[i].value != 2) {
                qCDebug(lcUlanziEvdev) << "Ulanzi Dial: key" << ev[i].code << (ev[i].value == 1 ? "down" : "up");
                tell(ev[i].code, ev[i].value == 1);
            }
        }
    }
}

void openDial()
{
    if (!s_ulanziOn || s_dialFd >= 0) {
        return;
    }
    const QString before = s_dialProblem;
    s_dialProblem.clear();
    const QStringList events = QDir(QStringLiteral("/dev/input")).entryList({QStringLiteral("event*")}, QDir::System);
    for (const QString& event : events) {
        const QString name = inputName(event);
        if (name != kDialName) {
            continue;
        }
        const QString path = QStringLiteral("/dev/input/") + event;
        const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            if (errno == EACCES || errno == EPERM) {
                s_dialProblem = QObject::tr("The dial is paired, but this app may not read it: install the udev rule "
                                            "70-ulanzi-dial.rules (see the manual) and turn the dial off and on.");
            }
            continue;
        }
        int grab = 1;
        if (ioctl(fd, EVIOCGRAB, &grab) < 0) {
            // Another program has it (the desktop AetherSDR): reading it too would act twice.
            s_dialProblem = QObject::tr("Another program has the dial (the desktop AetherSDR?). Close it, or turn "
                                        "the dial off there.");
            ::close(fd);
            continue;
        }
        s_dialFd = fd;
        s_dialName = name;
        s_dialNotifier = new QSocketNotifier(fd, QSocketNotifier::Read);
        QObject::connect(s_dialNotifier, &QSocketNotifier::activated, [] { readDial(); });
        qCInfo(lcUlanziEvdev) << "Ulanzi Dial: reading" << name << "at" << path << "(taken for the app alone)";
        if (s_dialRetry) {
            s_dialRetry->stop();
        }
        tell(-2, false);
        return;
    }
    if (s_dialProblem != before) {
        if (!s_dialProblem.isEmpty()) {
            qCInfo(lcUlanziEvdev).noquote() << "Ulanzi Dial:" << s_dialProblem;
        }
        tell(-2, false);
    }
    // Refused access is granted without a change in /dev/input: try again.
    if (!s_dialProblem.isEmpty() && s_dialRetry && !s_dialRetry->isActive()) {
        s_dialRetry->start();
    }
}
} // namespace

void startUlanziKeys(std::function<void(int, bool)> callback)
{
    s_ulanziCallback = std::move(callback);
}

void setUlanziKeysOn(bool on)
{
    s_ulanziOn = on;
    if (!on) {
        closeDial();
        delete s_dialWatcher;
        s_dialWatcher = nullptr;
        delete s_dialRescan;
        s_dialRescan = nullptr;
        delete s_dialRetry;
        s_dialRetry = nullptr;
        s_dialProblem.clear();
        tell(-2, false);
        return;
    }
    if (!s_dialRescan) {
        s_dialRescan = new QTimer;
        s_dialRescan->setSingleShot(true);
        s_dialRescan->setInterval(600);  // the node's permissions settle after it appears
        QObject::connect(s_dialRescan, &QTimer::timeout, [] { openDial(); });
        s_dialRetry = new QTimer;
        s_dialRetry->setInterval(3000);
        QObject::connect(s_dialRetry, &QTimer::timeout, [] { openDial(); });
        s_dialWatcher = new QFileSystemWatcher({QStringLiteral("/dev/input")});
        QObject::connect(s_dialWatcher, &QFileSystemWatcher::directoryChanged, [] {
            if (s_dialFd < 0) {
                s_dialRescan->start();
            }
        });
    }
    openDial();
}

QString ulanziKeysDevice()
{
    return s_dialName;
}

QString ulanziKeysProblem()
{
    return s_dialProblem;
}
#else
void startUlanziKeys(std::function<void(int, bool)>)
{
}

void setUlanziKeysOn(bool)
{
}
#endif

#ifndef Q_OS_ANDROID
void startKeyLog()
{
}
#endif

bool runningAsIosAppOnMac()
{
    return false;
}

bool macTextEntryAvailable()
{
    return qEnvironmentVariableIsSet("AETHER_MAC_ENTRY_TEST");
}

void showMacTextEntry(const QString&, const QString&, const QString&, bool, const QString&, const QString&,
                      std::function<void(bool ok, const QString& text)> done)
{
    // Desktop test of the path: the variable's text, as if typed and OK'd.
    QTimer::singleShot(200, [done = std::move(done)] { done(true, qEnvironmentVariable("AETHER_MAC_ENTRY_TEST")); });
}

void startMacKeyDiagnostics()
{
}

// A desktop test of the repair's path (roadmap 122): with
// AETHER_MAC_ROUTING_TEST set the routing reads as lost.
QString macKeyRouting()
{
    return qEnvironmentVariableIsSet("AETHER_MAC_ROUTING_TEST") ? QStringLiteral("test: no first responder") : QString();
}

bool macKeyRoutingLost()
{
    return qEnvironmentVariableIsSet("AETHER_MAC_ROUTING_TEST");
}

} // namespace AetherSDR::mobile
