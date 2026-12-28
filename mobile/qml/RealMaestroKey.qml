import QtQuick
import AetherMobile

// MaestroKey's face in the real look: black with a lit rim, round for RX,
// TX, Step and Lock, and what a hold does on a light tag under it.
Item {
    id: rk
    readonly property var of: parent ? parent.of : null
    readonly property bool round: of ? of.round : false
    readonly property string sub: of ? of.sub : ""
    readonly property bool lit: of ? of.checked : false
    readonly property bool down: of ? of.down : false
    readonly property real tagH: sub.length > 0 || round || (of && of.tagged) ? 17 : 0
    readonly property real capH: Math.max(10, Math.min(round ? 56 : 54, height - (tagH > 0 ? tagH + 7 : 4), round ? width - 2 : 999))
    readonly property real capW: round ? capH : Math.max(10, width - 6)
    readonly property real capY: Math.max(1, (height - capH - (tagH > 0 ? tagH + 6 : 0)) / 2)
    Rectangle {
        x: (rk.width - rk.capW) / 2
        y: rk.capY
        width: rk.capW
        height: rk.capH
        radius: rk.round ? height / 2 : 8 * Math.min(1, height / 44)
        color: rk.lit && rk.of ? rk.of.faceOn : Theme.rimKey
        opacity: rk.of && rk.of.enabled ? 1 : 0.5
        RealLight {
            pic: (rk.round ? "ring" : "rim") + (rk.lit ? (rk.down ? "-lit-down" : "-lit") : rk.down ? "-down" : "-up")
            pad: 8
            edge: rk.round ? 59 : 44
            full: rk.round
        }
        Text {
            anchors.centerIn: parent
            width: parent.width - 10
            horizontalAlignment: Text.AlignHCenter
            text: rk.of ? rk.of.text : ""
            font.pixelSize: rk.of ? rk.of.font.pixelSize : 14
            font.bold: true
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9
            color: rk.lit ? "#ffffff" : "#e8edf2"
        }
    }
    Rectangle {
        visible: rk.sub.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: rk.capY + rk.capH + 6
        width: Math.min(rk.width - 2, tag.implicitWidth + 14)
        height: 17
        radius: 4
        readonly property bool on: rk.of ? rk.of.subLit : false
        color: on ? "#ffe08a" : Theme.light ? "#343b43" : "#c4c9ce"
        Text {
            id: tag
            anchors.centerIn: parent
            width: Math.min(implicitWidth, rk.width - 6)
            elide: Text.ElideRight
            text: rk.sub
            color: Theme.light && !parent.on ? "#f2f5f8" : "#15181c"
            font.pixelSize: 12
            font.bold: true
        }
    }
}
