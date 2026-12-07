#pragma once

#include <QString>

#include <functional>

namespace AetherSDR::mobile {

// Roadmap 327: a picture for SSTV from the photo library or the camera.
// iOS: Apple's photo picker (PHPicker: no permission, it runs outside the
// app) or the camera (UIImagePickerController, under the camera's usage
// text). Android: the camera only, the phone's own camera app, after the
// CAMERA permission (Qt Multimedia lists it in the manifest, and with it
// listed the camera app starts only with it granted); its library pick is
// the app's own image picker (pickDocument). The picture is written to a
// file of the app's own and DONE is called with its path ("" when
// cancelled) and, when it could not be taken, why, on the main thread.
// False where the platform has none (the caller uses its own picker).
bool pickPhoto(bool camera, std::function<void(const QString& path, const QString& error)> done);
bool cameraAvailable();

} // namespace AetherSDR::mobile
