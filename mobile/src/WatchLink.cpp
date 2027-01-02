#include "WatchLink.h"

#include <QCoreApplication>
#include <QMetaObject>

#ifdef Q_OS_ANDROID
#include "../android/AndroidJni.h"

#include <QJniEnvironment>
#include <QtDebug>
#else
#include <QTcpServer>
#include <QTcpSocket>
#endif

namespace AetherSDR::mobile {

namespace {
std::function<void(const QByteArray&)> s_said;
std::function<void(bool)> s_there;
} // namespace

#ifdef Q_OS_ANDROID

namespace {
constexpr const char* kClass = "fi/oh6oksa/oksasdr/WatchLink";

// WatchLink.java's natives, on its own thread.
void JNICALL saidFromJava(JNIEnv*, jclass, jstring line)
{
    const QByteArray text = QJniObject(line).toString().toUtf8();
    QMetaObject::invokeMethod(QCoreApplication::instance(), [text] {
        if (s_said) {
            s_said(text);
        }
    }, Qt::QueuedConnection);
}

void JNICALL thereFromJava(JNIEnv*, jclass, jboolean there)
{
    const bool on = there;
    QMetaObject::invokeMethod(QCoreApplication::instance(), [on] {
        if (s_there) {
            s_there(on);
        }
    }, Qt::QueuedConnection);
}
} // namespace

bool watchLinkAvailable()
{
    return true;
}

int startWatchLink(std::function<void(const QByteArray&)> said, std::function<void(bool)> there)
{
    static const bool registered = [] {
        QJniEnvironment env;
        const JNINativeMethod methods[] = {{"watchSaid", "(Ljava/lang/String;)V", reinterpret_cast<void*>(saidFromJava)},
                                           {"watchThere", "(Z)V", reinterpret_cast<void*>(thereFromJava)}};
        return env.registerNativeMethods(kClass, methods, 2);
    }();
    if (!registered) {
        qWarning() << "watch link: the bridge to Android did not register";
        return 1;
    }
    s_said = std::move(said);
    s_there = std::move(there);
    return QJniObject::callStaticMethod<jint>(kClass, "start", "(Landroid/content/Context;)I", androidContext().object());
}

void stopWatchLink()
{
    s_said = nullptr;
    s_there = nullptr;
    QJniObject::callStaticMethod<void>(kClass, "stop", "()V");
}

void tellWatch(const QByteArray& line)
{
    QJniObject::callStaticMethod<void>(kClass, "send", "(Ljava/lang/String;)V", QJniObject::fromString(QString::fromUtf8(line)).object<jstring>());
}

#else

// Elsewhere there is no watch. For trials only, OKSASDR_WATCH_TEST=PORT takes
// one connection from this computer with the same messages (the test watch).
namespace {
QTcpServer* s_server = nullptr;
QTcpSocket* s_watch = nullptr;
} // namespace

bool watchLinkAvailable()
{
    return qEnvironmentVariableIntValue("OKSASDR_WATCH_TEST") > 0;
}

int startWatchLink(std::function<void(const QByteArray&)> said, std::function<void(bool)> there)
{
    s_said = std::move(said);
    s_there = std::move(there);
    if (s_server) {
        return 0;
    }
    s_server = new QTcpServer(QCoreApplication::instance());
    QObject::connect(s_server, &QTcpServer::newConnection, s_server, [] {
        QTcpSocket* const next = s_server->nextPendingConnection();
        if (s_watch) {
            next->deleteLater();   // one watch at a time
            return;
        }
        s_watch = next;
        QObject::connect(next, &QTcpSocket::readyRead, next, [next] {
            while (next->canReadLine()) {
                const QByteArray line = next->readLine().trimmed();
                if (s_said) {
                    s_said(line);
                }
            }
        });
        QObject::connect(next, &QTcpSocket::disconnected, next, [next] {
            s_watch = nullptr;
            next->deleteLater();
            if (s_there) {
                s_there(false);
            }
        });
        if (s_there) {
            s_there(true);
        }
    });
    return s_server->listen(QHostAddress::LocalHost, static_cast<quint16>(qEnvironmentVariableIntValue("OKSASDR_WATCH_TEST"))) ? 0 : 1;
}

void stopWatchLink()
{
    s_said = nullptr;
    s_there = nullptr;
    if (s_watch) {
        s_watch->disconnectFromHost();
    }
    delete s_server;
    s_server = nullptr;
}

void tellWatch(const QByteArray& line)
{
    if (s_watch) {
        s_watch->write(line + '\n');
    }
}

#endif

} // namespace AetherSDR::mobile
