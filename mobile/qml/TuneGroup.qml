import QtQuick
import AetherMobile

// TUNE, ATU and MEM in reach on the main page (roadmap 265): the phone's
// third top row (272), larger devices' top area and an own layout's Tune
// block. They work as the TX tab's: TUNE transmits until pressed again
// (red while it does; with the transmit lock in standby a held press arms
// it), ATU starts the tuner's cycle and shows ✓ once it has tuned, MEM
// turns the tuner's memories on and off (lit while on). ATU and MEM show
// only where the radio has them.
Row {
    id: tg
    // Type size as a share of the app's buttons (a compact row's chips).
    property real fontScale: 1.0
    // The chips' height: a finger's, a little under the rows above.
    property real chipHeight: Math.round(Theme.touchTarget * 0.6)
    spacing: 4

    component Chip: Rectangle {
        id: chip
        property string label: ""
        property bool lit: false
        property color litColor: Theme.buttonFaceOn
        property bool active: true
        signal tapped()
        signal held()
        implicitWidth: chipText.implicitWidth + 12
        implicitHeight: tg.chipHeight
        radius: 4
        color: lit ? litColor : (chipTap.pressed ? Theme.buttonFaceDown : Theme.buttonFace)
        // Lit as a checked button: the lit style's edge (roadmap 230).
        border.width: lit && litColor === Theme.buttonFaceOn ? Theme.litEdgeWidth : 0
        border.color: Theme.litEdge
        opacity: active ? 1.0 : 0.5
        Accessible.role: Accessible.Button
        Accessible.onPressAction: if (chip.active) chip.tapped()
        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            font.pixelSize: Math.round(Theme.buttonFont * 0.72 * tg.fontScale)
            font.bold: true
            color: chip.lit ? Theme.buttonTextOn : Theme.buttonText
            Accessible.ignored: true
        }
        TapHandler {
            id: chipTap
            enabled: chip.active
            onTapped: chip.tapped()
            onLongPressed: chip.held()
        }
    }

    Chip {
        objectName: "tuneGroupTune"
        anchors.verticalCenter: parent.verticalCenter
        label: Engine.tuning ? qsTr("TUNE ●") : Engine.txLocked ? qsTr("TUNE · SB") : qsTr("TUNE")
        Accessible.name: Engine.tuning ? qsTr("Tune, transmitting") : Engine.txLocked ? qsTr("Tune, transmit locked, standby") : qsTr("Tune")
        Accessible.description: Engine.txLocked && !Engine.tuning ? qsTr("hold for a second to arm transmit") : ""
        lit: Engine.tuning
        litColor: Theme.transmit
        active: Engine.tuneAvailable || Engine.tuning
        onTapped: Engine.toggleTune()
        // Transmit lock in standby: held for a second, it arms (as the TX tab).
        onHeld: Engine.txLocked ? Engine.armTransmit() : Engine.toggleTune()
    }
    Chip {
        objectName: "tuneGroupAtu"
        anchors.verticalCenter: parent.verticalCenter
        visible: Engine.hasTuner
        label: Engine.atuTuned ? qsTr("ATU ✓") : qsTr("ATU")
        Accessible.name: Engine.atuTuned ? qsTr("ATU, tuned") : qsTr("ATU")
        // Roadmap 295 (the user, 2026-12-04): green while the frequency is
        // tuned, to catch the eye; the check mark stays (not colour alone).
        lit: Engine.atuTuned
        litColor: Theme.stateTuned
        active: Engine.tuneAvailable
        onTapped: Engine.atuPressed()
    }
    Chip {
        objectName: "tuneGroupMem"
        anchors.verticalCenter: parent.verticalCenter
        visible: Engine.hasTunerMemories
        label: qsTr("MEM")
        Accessible.name: Engine.atuMemories ? qsTr("ATU memories, on") : qsTr("ATU memories, off")
        lit: Engine.atuMemories
        onTapped: Engine.atuMemories = !Engine.atuMemories
    }
}
