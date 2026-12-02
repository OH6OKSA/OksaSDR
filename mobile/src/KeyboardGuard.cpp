#include "KeyboardGuard.h"

namespace AetherSDR::mobile {

int guardKeyboardFromPresses(std::function<bool(double x, double y)>)
{
    return 0;
}

bool deferTapRecognizerDisable()
{
    return false;
}

} // namespace AetherSDR::mobile
