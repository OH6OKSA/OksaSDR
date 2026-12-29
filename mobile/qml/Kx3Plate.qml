import QtQuick
import AetherMobile

// What the KX3's panel has printed round a small knob (roadmap 566 b): its
// name above, the arc with − and +, and what a press or a hold does in yellow
// at the lower right. `d` is the knob's diameter, the knob's middle this
// item's.
Item {
    id: pl
    property real d: 100
    property string name: ""
    property string press: ""
    readonly property color white: "#f2f4f6"
    readonly property color yellow: "#f0c94a"
    readonly property real type: Math.max(Theme.panelType, Math.min(15 * Math.max(1, Theme.panelScale), d * 0.11))
    // How much the printing takes round the knob.
    readonly property real arcR: d / 2 + (Theme.panelWidth > 0 ? d * 0.05 : Math.max(5, d * 0.05))
    Text {
        visible: pl.name.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: pl.height / 2 - pl.arcR - height - 3 * Theme.panelScale
        text: pl.name
        color: pl.white
        font.pixelSize: pl.type
        font.weight: Font.DemiBold
    }
    Canvas {
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        readonly property real r: pl.arcR
        onRChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"); c.reset()
            const x = width / 2, y = height / 2, a = 0.36 * Math.PI, up = -Math.PI / 2
            c.strokeStyle = pl.white; c.fillStyle = pl.white; c.lineWidth = Math.max(1, 1.6 * Theme.panelScale)
            c.beginPath(); c.arc(x, y, r, up - a, up + a); c.stroke()
            for (const s of [-1, 1]) {
                const t = up + s * a, px = x + r * Math.cos(t), py = y + r * Math.sin(t), k = Math.max(3, r * 0.09)
                c.save(); c.translate(px, py); c.rotate(t + (s > 0 ? Math.PI / 2 : -Math.PI / 2))
                c.beginPath(); c.moveTo(k * 1.7, 0); c.lineTo(-k * 0.2, -k * 0.7); c.lineTo(-k * 0.2, k * 0.7); c.closePath(); c.fill(); c.restore()
            }
            if (pl.press.length > 0) {
                const u = Theme.panelScale, t = 0.27 * Math.PI, x1 = x + (pl.d / 2 + 2) * Math.cos(t), y1 = y + (pl.d / 2 + 2) * Math.sin(t)
                c.strokeStyle = pl.yellow; c.lineWidth = Math.max(1.2, 2 * u)
                c.beginPath(); c.moveTo(x1, y1); c.lineTo(x1 + 5 * u, y1 + 5 * u); c.lineTo(x1 + 12 * u, y1 + 5 * u); c.stroke()
            }
        }
    }
    Text {
        x: pl.width / 2 - pl.d / 2 - width - 6 * Theme.panelScale
        anchors.verticalCenter: parent.verticalCenter
        text: "−"
        color: pl.white
        font.pixelSize: pl.type * 1.25
        font.bold: true
    }
    Text {
        x: pl.width / 2 + pl.d / 2 + 6 * Theme.panelScale
        anchors.verticalCenter: parent.verticalCenter
        text: "+"
        color: pl.white
        font.pixelSize: pl.type * 1.25
        font.bold: true
    }
    Text {
        visible: pl.press.length > 0
        readonly property real t: 0.27 * Math.PI
        x: pl.width / 2 + (pl.d / 2 + 2) * Math.cos(t) + 15 * Theme.panelScale
        y: pl.height / 2 + (pl.d / 2 + 2) * Math.sin(t) + 5 * Theme.panelScale - height / 2
        text: pl.press
        color: pl.yellow
        font.pixelSize: pl.type
        font.bold: true
    }
}
