import QtQuick
import AetherMobile

// Round the KX3's large knob in the real look: the TX lamp at its lower left,
// at its right A in a box, and the lamp that tells that the transmit and the
// receive frequency differ (split, RIT or XIT).
Item {
    id: vm
    property var st: ({})
    readonly property real type: Theme.panelWidth > 0 ? Math.max(Theme.panelType, width * 0.042) : Math.max(11, Math.min(17, width * 0.042))
    readonly property real lampD: Math.max(8, 15 * Theme.panelScale)
    Column {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        spacing: 4 * Theme.panelScale
        Kx3Lamp { anchors.horizontalCenter: parent.horizontalCenter; width: vm.lampD; height: vm.lampD; radius: vm.lampD / 2; lamp: "#ff3b30"; lit: Engine.transmitting }
        Text { text: "TX"; color: "#f2f4f6"; font.pixelSize: vm.type; font.weight: Font.DemiBold }
    }
    Column {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 4 * Theme.panelScale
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
        Item { width: 1; height: Theme.panelWidth > 0 ? vm.type * 0.2 : vm.type }
        Kx3Lamp {
            anchors.horizontalCenter: parent.horizontalCenter
            width: vm.lampD; height: vm.lampD; radius: vm.lampD / 2
            lit: !!vm.st.split || (Engine.ritOn && Engine.ritHz !== 0) || (Engine.xitOn && Engine.xitHz !== 0)
        }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Δf"; color: "#f2f4f6"; font.pixelSize: vm.type; font.weight: Font.DemiBold }
    }
}
