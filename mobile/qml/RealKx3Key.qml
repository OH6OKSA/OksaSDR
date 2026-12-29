import QtQuick
import AetherMobile

// A KX3 key in the real look (roadmap 566 b): a cap with the tap's name in
// white, and the hold's in yellow on the panel under it, as on the radio.
Item {
    id: rk
    readonly property var of: parent ? parent.of : null
    readonly property string sub: of ? of.sub : ""
    readonly property bool lit: of ? of.checked : false
    readonly property bool down: of ? of.down : false
    // Every cap of the panel the same size, as on the radio.
    readonly property real side: Theme.panelWidth > 0 ? Theme.panelWidth * 0.06 : Window.window ? Math.min(Window.window.width * (Window.window.width > Window.window.height ? 0.068 : 0.098), 104) : 80
    readonly property real tagH: Theme.panelWidth > 0 ? Math.max(11, 20 * Theme.panelScale) : Math.min(20, height * 0.34)
    readonly property real capW: Math.min(width - 4, side)
    readonly property real capH: Math.max(10, Math.min(side * 0.64, height - tagH - 2))
    readonly property real capY: Math.max(0, (height - capH - tagH - 2) / 2)
    Rectangle {
        x: (rk.width - rk.capW) / 2
        y: rk.capY
        width: rk.capW
        height: rk.capH
        radius: Theme.radius
        color: !rk.of ? "#4a5057" : rk.lit ? rk.of.faceOn : rk.down ? Qt.darker(rk.of.faceUp, 1.25) : rk.of.faceUp
        opacity: rk.of && rk.of.enabled ? 1 : 0.5
        RealLight { pic: rk.down ? "key-down" : "key-up" }
        Text {
            anchors.centerIn: parent
            width: parent.width - 6
            horizontalAlignment: Text.AlignHCenter
            text: rk.of ? rk.of.text : ""
            font.pixelSize: Math.min(rk.of ? rk.of.font.pixelSize : 14, rk.capH * 0.3)
            font.bold: true
            lineHeight: 0.86
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: Theme.panelType
            color: "#ffffff"
        }
    }
    Text {
        id: tag
        anchors.horizontalCenter: parent.horizontalCenter
        y: rk.capY + rk.capH + 1
        width: Math.min(implicitWidth, rk.width)
        elide: Text.ElideRight
        text: rk.sub
        color: "#f0c94a"
        font.pixelSize: Theme.panelWidth > 0 ? Math.max(9, 15 * Theme.panelScale) : Math.max(9, Math.min(15, rk.tagH * 0.78))
        font.bold: true
        Rectangle {
            visible: rk.of ? rk.of.subLit : false
            anchors.top: parent.bottom
            anchors.topMargin: -1
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width + 6
            height: 2
            color: parent.color
        }
    }
}
