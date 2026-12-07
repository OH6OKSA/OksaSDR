// Roadmap 327: no photo picker of the platform's own here (Android and the
// desktop use their file pickers): the caller opens its own.
#include "PhotoPicker.h"

namespace AetherSDR::mobile {

bool pickPhoto(bool, std::function<void(const QString&)>)
{
    return false;
}

bool cameraAvailable()
{
    return false;
}

} // namespace AetherSDR::mobile
