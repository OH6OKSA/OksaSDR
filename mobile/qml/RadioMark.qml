import QtQuick
import AetherMobile

// Roadmap 470 A (Ian Gilchrist VK1HF's corner mark; the user chose A and C,
// 2026-12-22): a small amber triangle in a control's bottom right corner
// says it acts in the radio, as the Chain… view's amber rail does (this
// device's controls carry none). Laid over its parent, taking no room.
Canvas {
    id: mark
    z: 5
    width: Math.round(Theme.px(11))
    height: width
    anchors.right: parent ? parent.right : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    Accessible.ignored: true
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.fillStyle = Theme.warning
        c.beginPath()
        c.moveTo(width, 0)
        c.lineTo(width, height)
        c.lineTo(0, height)
        c.closePath()
        c.fill()
    }
}
