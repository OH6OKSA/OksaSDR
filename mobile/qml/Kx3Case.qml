import QtQuick
import AetherMobile

// The KX3's front, under its keys, knobs and display (roadmap 566 d): the case
// in the radio's own proportions, and in the real look the raised line that
// goes round the display and the large knob, with its four screws. The places
// are shares of the case, as the parts' in layouts/kx3plain.json.
Rectangle {
    id: kc
    radius: height * 0.022
    color: Theme.lcd ? "#0d0e10" : Theme.surface
    border.width: 1
    border.color: Theme.lcd ? "#3a3d42" : Theme.surfaceRaised
    gradient: Theme.lcd ? shade : null
    Gradient {
        id: shade
        GradientStop { position: 0; color: "#1f2124" }
        GradientStop { position: 0.03; color: "#121315" }
        GradientStop { position: 1; color: "#0a0b0c" }
    }
    Canvas {
        id: line
        visible: Theme.lcd
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"); c.reset()
            const w = width, h = height, r = h * 0.03
            const x1 = w * 0.105, y1 = h * 0.045, x2 = w * 0.834, y2 = h * 0.5
            // The large knob's middle and the ring the line keeps to it.
            const kx = w * 0.693, ky = h * 0.71, kr = h * 0.276
            const dx = Math.sqrt(Math.max(0, kr * kr - (ky - y2) * (ky - y2)))
            for (const pass of [{ o: 1.4, s: "#2e3135" }, { o: 0, s: "#5a5e64" }]) {
                c.strokeStyle = pass.s; c.lineWidth = 1.5
                c.beginPath()
                c.moveTo(x1 + r, y1 + pass.o)
                c.arcTo(x2, y1 + pass.o, x2, y2, r)
                c.arcTo(x2, y2 + pass.o, kx, y2 + pass.o, r)
                c.lineTo(Math.min(x2, kx + dx), y2 + pass.o)
                c.moveTo(kx - dx, y2 + pass.o)
                c.arcTo(x1, y2 + pass.o, x1, y1, r)
                c.arcTo(x1, y1 + pass.o, x2, y1 + pass.o, r)
                c.stroke()
                c.beginPath()
                c.arc(kx, ky, kr + pass.o, Math.PI * 1.5 - Math.asin(dx / kr), Math.PI * 1.5 + Math.asin(dx / kr), true)
                c.stroke()
            }
        }
    }
    Repeater {
        model: Theme.lcd ? [[0.116, 0.075], [0.822, 0.075], [0.116, 0.465], [0.822, 0.465]] : []
        Rectangle {
            required property var modelData
            width: Math.max(7, kc.height * 0.034)
            height: width
            radius: width / 2
            x: kc.width * modelData[0] - width / 2
            y: kc.height * modelData[1] - height / 2
            color: "#2b2e32"
            border.width: 1
            border.color: "#6a6e74"
            Rectangle { anchors.centerIn: parent; width: parent.width * 0.62; height: Math.max(1, parent.width * 0.14); rotation: 35; color: "#0b0c0d" }
            Rectangle { anchors.centerIn: parent; width: parent.width * 0.62; height: Math.max(1, parent.width * 0.14); rotation: 125; color: "#0b0c0d" }
        }
    }
    // The app's name where the radio has its maker's.
    Text {
        visible: Theme.lcd
        x: kc.width * 0.47 - width / 2
        y: kc.height * 0.085 - height / 2
        text: "OKSASDR"
        color: "#e8eaed"
        font.pixelSize: Math.max(9, kc.height * 0.042)
        font.letterSpacing: kc.height * 0.012
        font.weight: Font.DemiBold
        Accessible.ignored: true
    }
}
