import QtQuick
import AetherMobile

// The KX3's OFS / B knob in the real look (roadmap 566 b): as large as the
// three others, and as on the radio a press chooses what it turns: OFS, the
// RIT or XIT offset (10 Hz a step), or VFO B. The lamps tell which; a hold,
// CLR, sets the offset to zero.
Item {
    id: kb
    property real d: 100
    // The largest knob that fits with its printing.
    readonly property real type: Math.max(Theme.panelType, Math.min(15 * Math.max(1, Theme.panelScale), d * 0.11))
    readonly property real fitD: Math.max(40, Math.min(width - 56 * Theme.panelScale, (height - 24 * Theme.panelScale) / 1.12))
    property bool ofs: false
    property var adjust: null
    readonly property bool offset: Engine.ritOn || Engine.xitOn
    onOffsetChanged: ofs = offset
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(0, kb.height / 2 - plate.arcR - height - 3 * Theme.panelScale)
        spacing: 7 * Theme.panelScale
        Text { anchors.verticalCenter: parent.verticalCenter; text: "OFS"; color: plate.white; font.pixelSize: kb.type; font.weight: Font.DemiBold }
        Kx3Lamp { anchors.verticalCenter: parent.verticalCenter; scale: Math.min(1, Math.max(0.6, Theme.panelScale)); lit: kb.ofs }
        Item { width: 4 * Theme.panelScale; height: 1 }
        Kx3Lamp { anchors.verticalCenter: parent.verticalCenter; scale: Math.min(1, Math.max(0.6, Theme.panelScale)); lit: !kb.ofs; lamp: "#5fe05f" }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: kb.type * 1.45
            height: width
            radius: 3
            color: "transparent"
            border.color: plate.white
            border.width: 1.5
            Text { anchors.centerIn: parent; text: "B"; color: plate.white; font.pixelSize: kb.type; font.bold: true }
        }
    }
    Kx3Plate { id: plate; anchors.fill: parent; d: kb.d; press: "CLR" }
    VfoKnob {
        objectName: "kx3BKnob"
        anchors.centerIn: parent
        width: kb.d / 0.95
        height: width
        label: ""
        own: true
        Accessible.name: kb.ofs ? qsTr("RIT and XIT offset") : qsTr("VFO B")
        Accessible.description: qsTr("Press to choose the offset or VFO B; hold to clear the offset")
        onStepped: (steps) => {
            if (kb.adjust && kb.adjust.page >= 0) { kb.adjust.scroll(steps); return }
            if (!kb.ofs) { Engine.tuneSliceSteps("B", steps); return }
            // No offset in use: the KX3 tunes VFO A in coarse steps with it.
            if (!kb.offset) { Engine.tuneSliceSteps("A", steps * Math.max(1, Math.round(1000 / Math.max(1, Engine.stepHz)))); return }
            if (Engine.ritOn) Engine.ritHz = Engine.ritHz + steps * 10
            if (Engine.xitOn) Engine.xitHz = Engine.xitHz + steps * 10
        }
        onTapped: kb.ofs = !kb.ofs
        onHeldDown: {
            Engine.ritHz = 0
            Engine.xitHz = 0
        }
    }
}
