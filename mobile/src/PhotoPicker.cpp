// Roadmap 327: a picture for an SSTV Send slot. Android: the phone's own
// camera app (its library pick is OksaActivity.pickDocument's image picker).
// The desktop: none here; the caller opens its file dialog.
#include "PhotoPicker.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QLoggingCategory>
#include <QPermissions>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)
#endif

namespace AetherSDR::mobile {

#ifdef Q_OS_ANDROID
namespace {

std::function<void(const QString&, const QString&)> s_done;
bool s_bridge = false;

void finish(const QString& path, const QString& error = QString())
{
    auto done = std::move(s_done);
    s_done = nullptr;
    if (done) {
        done(path, error);
    }
}

// From Java on Android's main thread: the picture's file, "" if none.
void photoTakenFromJava(JNIEnv* env, jclass, jstring path)
{
    const char* chars = path ? env->GetStringUTFChars(path, nullptr) : nullptr;
    const QString text = chars ? QString::fromUtf8(chars) : QString();
    if (chars) {
        env->ReleaseStringUTFChars(path, chars);
    }
    QMetaObject::invokeMethod(qApp, [text] { finish(text); }, Qt::QueuedConnection);
}

bool bridge()
{
    if (!s_bridge) {
        QJniEnvironment env;
        const JNINativeMethod methods[] = {
            {"photoTaken", "(Ljava/lang/String;)V", reinterpret_cast<void*>(photoTakenFromJava)}};
        s_bridge = env.registerNativeMethods("fi/oh6oksa/oksasdr/OksaActivity", methods, 1);
        if (!s_bridge) {
            qCWarning(lcMobile) << "camera: the bridge to Android did not register";
        }
    }
    return s_bridge;
}

void startCamera()
{
    const bool started = QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/OksaActivity", "takePhoto", "()Z");
    QJniEnvironment env;
    if (env.checkAndClearExceptions() || !started) {
        finish(QString(), QCoreApplication::translate("PhotoPicker", "The camera could not be opened."));
    }
}

} // namespace

bool pickPhoto(bool camera, std::function<void(const QString&, const QString&)> done)
{
    if (!camera || !cameraAvailable() || !bridge()) {
        return false;
    }
    // A camera app left without a word (the app killed under it): its
    // callback is told "nothing" and this one goes on.
    if (s_done) {
        finish(QString());
    }
    s_done = std::move(done);
    const QCameraPermission permission;
    if (qApp->checkPermission(permission) == Qt::PermissionStatus::Granted) {
        startCamera();
        return true;
    }
    qApp->requestPermission(permission, qApp, [](const QPermission& result) {
        if (result.status() == Qt::PermissionStatus::Granted) {
            startCamera();
        } else {
            qCInfo(lcMobile) << "camera: permission not given";
            finish(QString(), QCoreApplication::translate(
                                  "PhotoPicker", "OksaSDR may not use the camera. Allow it in Android's Settings › Apps › "
                                                 "OksaSDR › Permissions › Camera."));
        }
    });
    return true;
}

bool cameraAvailable()
{
    const bool has = QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/OksaActivity", "hasCamera", "()Z");
    QJniEnvironment env;
    return !env.checkAndClearExceptions() && has;
}
#else
bool pickPhoto(bool, std::function<void(const QString&, const QString&)>)
{
    return false;
}

bool cameraAvailable()
{
    return false;
}
#endif

} // namespace AetherSDR::mobile
