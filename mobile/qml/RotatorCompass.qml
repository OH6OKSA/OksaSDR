import QtQuick
import AetherMobile

// Where the antenna points (roadmap 184): north up, the needle where the
// controller says it is, a mark on the rim where it is going. Without a
// heading there is no needle: an unknown heading is not north.
Item {
    id: dial
    property bool known: false
    property real heading: 0
    property real target: -1
    // Chosen on the dial but not turned to yet (RotatorPanel).
    property real picked: -1
    property bool moving: false
    // The sector the controller lets the antenna into, clockwise from the
    // first to the second (Sergio Landoni LU7YS); both 0 = not told. The
    // rest of the dial is shaded.
    property real from: 0
    property real to: 0
    readonly property real sector: ((to - from) % 360 + 360) % 360
    readonly property bool limited: sector > 0 && sector < 350
    readonly property real r: Math.min(width, height) / 2
    Rectangle {
        id: face
        anchors.centerIn: parent
        width: 2 * dial.r; height: width; radius: width / 2
        color: Theme.surface
        border.color: dial.known ? Theme.textDim : Theme.surfaceRaised
        border.width: Math.max(1, dial.r / 40)
    }
    Loader {
        anchors.fill: face
        active: dial.limited
        sourceComponent: Canvas {
            readonly property string at: [dial.from, dial.to, width, Theme.light].join(" ")
            onAtChanged: requestPaint()
            onPaint: {
                const c = getContext("2d"), m = width / 2, rad = (d) => (d - 90) * Math.PI / 180
                c.reset()
                // Where it may not go, from the end of the sector to its start.
                c.beginPath()
                c.moveTo(m, m)
                c.arc(m, m, m - 1, rad(dial.to), rad(dial.to + 360 - dial.sector), false)
                c.closePath()
                c.fillStyle = Theme.light ? "rgba(0,0,0,0.22)" : "rgba(0,0,0,0.55)"
                c.fill()
                c.lineWidth = Math.max(1, m / 60)
                c.strokeStyle = String(Theme.textDim)
                c.stroke()
            }
        }
    }
    Repeater {
        model: dial.r > 50 ? 36 : 12
        delegate: Item {
            required property int index
            readonly property int deg: index * (dial.r > 50 ? 10 : 30)
            anchors.centerIn: parent
            width: 2 * dial.r; height: width
            rotation: deg
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: dial.r * 0.05
                width: Math.max(1, dial.r / (parent.deg % 90 === 0 ? 28 : 60))
                height: dial.r * (parent.deg % 90 === 0 ? 0.13 : parent.deg % 30 === 0 ? 0.1 : 0.06)
                color: parent.deg % 90 === 0 ? Theme.text : Theme.textDim
            }
        }
    }
    Repeater {
        model: dial.r > 34 ? [qsTr("N"), qsTr("E"), qsTr("S"), qsTr("W")] : []
        delegate: Text {
            required property int index
            required property string modelData
            readonly property real a: index * Math.PI / 2
            x: dial.width / 2 + Math.sin(a) * dial.r * 0.68 - width / 2
            y: dial.height / 2 - Math.cos(a) * dial.r * 0.68 - height / 2
            text: modelData
            color: index === 0 ? Theme.text : Theme.textDim
            font.pixelSize: Math.max(9, dial.r * 0.17)
            font.bold: true
        }
    }
    component Mark: Item {
        property real at: -1
        property color color: Theme.warning
        visible: at >= 0
        anchors.centerIn: parent
        width: 2 * dial.r; height: width
        rotation: at
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: -dial.r * 0.03
            width: dial.r * 0.17; height: width
            radius: width / 2
            color: parent.color
        }
    }
    Mark { at: dial.picked; color: Theme.accent }
    Mark { at: dial.target; color: Theme.warning }
    // The needle: the antenna's boom.
    Item {
        visible: dial.known
        anchors.centerIn: parent
        width: 2 * dial.r; height: width
        rotation: dial.heading
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: dial.r * 0.2
            width: Math.max(2, dial.r * 0.055); height: dial.r * 1.15
            radius: width / 2
            color: dial.moving ? Theme.warning : Theme.accent
        }
        // Its head.
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: dial.r * 0.17 - height * 0.3
            text: "▲"
            color: dial.moving ? Theme.warning : Theme.accent
            font.pixelSize: Math.max(8, dial.r * 0.36)
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: Math.max(3, dial.r * 0.12); height: width; radius: width / 2
        color: Theme.text
    }
}
