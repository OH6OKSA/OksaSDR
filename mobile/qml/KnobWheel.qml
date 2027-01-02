import QtQuick
import AetherMobile

// Roadmap 566 (c), the user 2026-12-28: a mouse wheel (or two fingers on a
// trackpad) turns the knob under the pointer, a detent a notch, forward up as
// on the display (Setup › App › Mouse wheel turns it round). On a two-in-one
// knob the part under the pointer turns: the ring, or the knob inside it.
WheelHandler {
    id: kw
    target: null
    // On Linux Qt can give a mouse's wheel to a touchpad (PanadapterView).
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    // The knob's middle in the item, its radius, and the inside knob's (0: one
    // knob only, no ring).
    property real middleX: 0
    property real middleY: 0
    property real radius: 0
    property real innerRadius: 0
    property real notch: 0          // a trackpad's part notches
    property bool onRing: false
    signal turned(int steps, bool ring)
    onWheel: (event) => {
        // A trackpad's glide after the fingers have left it turns nothing.
        if (event.phase === Qt.ScrollMomentum)
            return
        const r = Math.hypot(event.x - middleX, event.y - middleY)
        if (r > radius)
            return
        const ring = innerRadius > 0 && r > innerRadius
        if (ring !== onRing) {
            onRing = ring
            notch = 0
        }
        notch += Engine.wheelReversed ? -event.angleDelta.y : event.angleDelta.y
        const steps = Math.trunc(notch / 120)
        if (steps !== 0) {
            notch -= steps * 120
            turned(steps, ring)
        }
    }
}
