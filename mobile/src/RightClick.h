#pragma once

#include <functional>

namespace AetherSDR::mobile {

// iOS (roadmap 533, Pentti Pärnänen OH6PP: the iPad app on a Mac): Qt's iOS
// plugin has no right mouse button; a right click comes to the app as an
// ordinary touch and acts as a tap. With this a right click (a mouse or a
// trackpad on an iPad, or the app on a Mac) at a point where
// wants(x, y) is true goes to clicked(x, y) instead (points in the app's
// window; both on the main thread). Every other click, and every finger, is
// left as it was: the gesture never sees them. Call when the app comes to
// the front: a window gets the gesture once. Returns how many windows have
// it; 0 on Android and the desktops, whose right button Qt delivers itself.
int watchRightClicks(std::function<bool(double x, double y)> wants, std::function<void(double x, double y)> clicked);

} // namespace AetherSDR::mobile
