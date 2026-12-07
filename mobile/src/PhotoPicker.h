#pragma once

#include <QString>

#include <functional>

namespace AetherSDR::mobile {

// Roadmap 327: a picture for SSTV from the photo library or the camera.
// iOS: Apple's photo picker (PHPicker: no permission, it runs outside the
// app) or the camera (UIImagePickerController, under the camera's usage
// text). The picture is written to a file in the app's temporary folder and
// DONE is called with its path ("" when cancelled), on the main thread.
// False where the platform has none (the caller uses its file dialog).
bool pickPhoto(bool camera, std::function<void(const QString&)> done);
bool cameraAvailable();

} // namespace AetherSDR::mobile
