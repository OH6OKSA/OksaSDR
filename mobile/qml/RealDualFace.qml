import QtQuick
import AetherMobile

// DualKnob's face in the real look: the ring and the knob inside it, each
// with its mark. The knob inside is smaller than on the radio, so that the
// ring is wide enough for a finger (the user, 2026-12-27).
Item {
    id: rd
    readonly property var of: parent ? parent.of : null
    RealKnob { pic: "dual"; teeth: 30; unit: 1.08; angle: rd.of ? rd.of.outerAngle : 0 }
    Item {
        anchors.fill: parent
        rotation: rd.of ? rd.of.outerAngle : 0
        Rectangle { width: 3; height: rd.height * 0.13; radius: 1.5; color: "#e6edf3"; x: parent.width / 2 - 1.5; y: rd.height * 0.075 }
    }
    Item {
        id: inner
        anchors.centerIn: parent
        width: rd.width * 0.5
        height: width
        RealKnob { pic: "inner"; teeth: 22; unit: 124 / 112; angle: rd.of ? rd.of.innerAngle : 0 }
        Item {
            anchors.fill: parent
            rotation: rd.of ? rd.of.innerAngle : 0
            Rectangle { width: 3; height: inner.height * 0.24; radius: 1.5; color: Theme.dark.accent; x: parent.width / 2 - 1.5; y: inner.height * 0.12 }
        }
        Text {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: inner.height * 0.10
            text: rd.of ? rd.of.centreText : ""
            color: "#d5dbe1"
            font.pixelSize: Math.max(9, inner.height * 0.3)
            font.bold: true
        }
    }
    Rectangle {
        visible: rd.of ? rd.of.dimmed : false
        anchors.centerIn: parent
        width: rd.width * 1.06
        height: width
        radius: width / 2
        color: Theme.background
        opacity: 0.6
    }
}
