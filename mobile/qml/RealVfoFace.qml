import QtQuick
import AetherMobile

// VfoKnob's face in the real look: a machined knob whose grip turns while
// its light stays, and the finger's dimple going round.
Item {
    id: rv
    readonly property var of: parent ? parent.of : null
    readonly property real angle: of ? of.angle : 0
    readonly property real side: of ? of.size * 0.95 : 0
    Item {
        id: face
        anchors.centerIn: parent
        width: rv.side
        height: rv.side
        RealKnob { pic: "knob"; teeth: 44; angle: rv.angle }
        Image {
            readonly property real a: rv.angle * Math.PI / 180
            width: face.width * 0.27
            height: width
            source: Theme.realDir + "dimple.png"
            mipmap: true
            x: face.width / 2 + Math.sin(a) * face.width * 0.27 - width / 2
            y: face.height / 2 - Math.cos(a) * face.width * 0.27 - height / 2
        }
        Text {
            anchors.centerIn: parent
            text: rv.of ? rv.of.label : ""
            color: "#d5dbe1"
            style: Text.Raised
            styleColor: "#000000"
            font.pixelSize: Math.max(8, rv.side * 0.105)
            font.bold: true
        }
    }
}
