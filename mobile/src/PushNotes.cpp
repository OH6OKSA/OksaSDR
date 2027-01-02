#include "PushNotes.h"

// iPhone, iPad and Mac: ios/PushNotes.mm.
#if !defined(Q_OS_IOS)

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)
#else
#include "DeskNotes.h"
#endif

namespace AetherSDR::mobile {

#ifdef Q_OS_ANDROID
namespace {
constexpr char kReceiver[] = "fi/oh6oksa/oksasdr/AlertReceiver";
PushHandlers s_handlers;

QString text(jstring s)
{
    return s ? QJniObject(s).toString() : QString();
}

// All three on Android's own thread.
void addressFromJava(JNIEnv*, jclass, jstring token, jstring why)
{
    const QString t = text(token);
    const QString w = text(why);
    QMetaObject::invokeMethod(QCoreApplication::instance(), [t, w] {
        if (s_handlers.address) {
            s_handlers.address(QStringLiteral("google"), t, w);
        }
    }, Qt::QueuedConnection);
}

void arrivedFromJava(JNIEnv*, jclass, jstring title, jstring body, jstring link)
{
    const QString t = text(title);
    const QString b = text(body);
    const QUrl l(text(link));
    QMetaObject::invokeMethod(QCoreApplication::instance(), [t, b, l] {
        if (s_handlers.arrived) {
            s_handlers.arrived(t, b, l);
        }
    }, Qt::QueuedConnection);
}

void mutedFromJava(JNIEnv*, jclass, jlong until)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [until] {
        if (s_handlers.muted) {
            s_handlers.muted(qint64(until));
        }
    }, Qt::QueuedConnection);
}
} // namespace

void keepAlertsMuted(qint64 untilMs)
{
    QJniObject::callStaticMethod<void>("fi/oh6oksa/oksasdr/Platform", "setAlertsMutedUntil", "(Landroid/content/Context;J)V",
                                       QNativeInterface::QAndroidApplication::context().object(), jlong(untilMs));
    QJniEnvironment().checkAndClearExceptions();
}

qint64 keptAlertsMuted()
{
    const jlong until = QJniObject::callStaticMethod<jlong>("fi/oh6oksa/oksasdr/Platform", "alertsMutedUntil",
                                                            "(Landroid/content/Context;)J",
                                                            QNativeInterface::QAndroidApplication::context().object());
    QJniEnvironment().checkAndClearExceptions();
    return until;
}
#endif

void setPushHandlers(PushHandlers handlers)
{
#ifdef Q_OS_ANDROID
    s_handlers = std::move(handlers);
    // Java calls the three only once they are registered (an unregistered one
    // would throw in the receiver). A tap comes as a link (LinkActivity).
    QJniEnvironment env;
    const JNINativeMethod methods[] = {
        {"address", "(Ljava/lang/String;Ljava/lang/String;)V", reinterpret_cast<void*>(addressFromJava)},
        {"arrived", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V", reinterpret_cast<void*>(arrivedFromJava)},
        {"muted", "(J)V", reinterpret_cast<void*>(mutedFromJava)}};
    if (env.registerNativeMethods(kReceiver, methods, 3)) {
        QJniObject::callStaticMethod<void>(kReceiver, "setAppUp", "(Z)V", jboolean(true));
    } else {
        qCWarning(lcMobile) << "alert push: the bridge to Android did not register";
    }
    env.checkAndClearExceptions();
#else
    QObject::connect(DeskNotes::instance(), &DeskNotes::tapped, DeskNotes::instance(), handlers.tapped);
#endif
}

void requestNotifications()
{
    // Android 13 and later: the app asks for its notifications at its first
    // connection (the background receive's).
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("fi/oh6oksa/oksasdr/Platform", "askNotifications", "(Landroid/content/Context;)V",
                                       QNativeInterface::QAndroidApplication::context().object());
    QJniEnvironment().checkAndClearExceptions();
#endif
}

void askPushAddress()
{
    // A trial build has another id than the one Google's service knows.
#if defined(Q_OS_ANDROID) && !defined(OKSASDR_TRIAL)
    QJniObject::callStaticMethod<void>(kReceiver, "askAddress", "(Landroid/content/Context;)V",
                                       QNativeInterface::QAndroidApplication::context().object());
    QJniEnvironment().checkAndClearExceptions();
#endif
}

void notificationsAllowed(std::function<void(bool)> then)
{
#ifdef Q_OS_ANDROID
    const bool on = QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/Platform", "notificationsShown", "(Landroid/content/Context;)Z",
                                                           QNativeInterface::QAndroidApplication::context().object());
    QJniEnvironment().checkAndClearExceptions();
    then(on);
#else
    DeskNotes::instance()->canShow(std::move(then));
#endif
}

void postNotification(const QString& title, const QString& body, const QUrl& link, bool front)
{
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("fi/oh6oksa/oksasdr/Platform", "postNotification",
                                       "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V",
                                       QNativeInterface::QAndroidApplication::context().object(),
                                       QJniObject::fromString(title).object<jstring>(),
                                       QJniObject::fromString(body).object<jstring>(),
                                       QJniObject::fromString(link.toString(QUrl::FullyEncoded)).object<jstring>(),
                                       jboolean(front));
    QJniEnvironment().checkAndClearExceptions();
#else
    DeskNotes::instance()->show(title, body, link, front);
#endif
}

} // namespace AetherSDR::mobile

#endif
