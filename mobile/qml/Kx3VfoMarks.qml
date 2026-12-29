import QtQuick
import AetherMobile

// Round the KX3's large knob in the real look: the TX lamp at its lower left,
// at its right A in a box, and the lamp that tells that the transmit and the
// receive frequency differ (split, RIT or XIT).
Item {
    id: vm
    property var st: ({})
    readonly property real type: Math.max(11, Math.min(17, width * 0.042))
    Column {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        spacing: 4
        Kx3Lamp { anchors.horizontalCenter: parent.horizontalCenter; width: 15; height: 15; radius: 7.5; lamp: "#ff3b30"; lit: Engine.transmitting }
        Text { text: "TX"; color: "#f2f4f6"; font.pixelSize: vm.type; font.weight: Font.DemiBold }
    }
    Column {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 4
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: vm.type * 1.5
            height: width
            radius: 3
            color: "transparent"
            border.color: "#f2f4f6"
            border.width: 1.5
            Text { anchors.centerIn: parent; text: "A"; color: "#f2f4f6"; font.pixelSize: vm.type; font.bold: true }
        }
        Item { width: 1; height: vm.type }
        Kx3Lamp {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 15; height: 15; radius: 7.5
            lit: !!vm.st.split || (Engine.ritOn && Engine.ritHz !== 0) || (Engine.xitOn && Engine.xitHz !== 0)
        }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Δf"; color: "#f2f4f6"; font.pixelSize: vm.type; font.weight: Font.DemiBold }
    }
}
