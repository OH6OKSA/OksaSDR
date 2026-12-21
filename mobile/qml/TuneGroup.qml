import QtQuick
import AetherMobile

// VOX (475, voice modes), TUNE, ATU and MEM in reach on the main page (roadmap 265): the phone's
// third top row (272), larger devices' top area and an own layout's Tune
// block. They work as the TX tab's: TUNE transmits until pressed again
// (red while it does; with the transmit lock in standby a held press arms
// it), ATU starts the tuner's cycle and shows ✓ once it has tuned, MEM
// turns the tuner's memories on and off (lit while on). ATU and MEM show
// only where the radio has them.
// Roadmap 318 (the user, 2026-12-05: grey TUNE was hard to find beside the
// green ATU ✓ and the blue MEM; the user chose B of four): TUNE at rest in
// PTT's own ready colours, as it transmits like PTT: the dark red face with
// the red edge and white text. In standby (TUNE · SB) and where it cannot
// transmit it stays grey, as PTT does.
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
        // Ready to transmit (TUNE): its own yellow-orange while not lit (377).
        property bool txReady: false
        readonly property bool readyFace: txReady && !lit
        signal tapped()
        signal held()
        implicitWidth: chipText.implicitWidth + 12
        implicitHeight: tg.chipHeight
        radius: 4
        color: lit ? litColor
             : readyFace ? (chipTap.pressed ? Theme.transmit : Theme.tuneReady)
             : (chipTap.pressed ? Theme.buttonFaceDown : Theme.buttonFace)
        // Lit as a checked button: the lit style's edge (roadmap 230).
        border.width: lit && litColor === Theme.buttonFaceOn ? Theme.litEdgeWidth : 0
        border.color: readyFace ? Theme.transmit : Theme.litEdge
        opacity: active ? 1.0 : 0.5
        Accessible.role: Accessible.Button
        Accessible.onPressAction: if (chip.active) chip.tapped()
        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            font.pixelSize: Math.round(Theme.buttonFont * 0.72 * tg.fontScale)
            font.bold: true
            color: chip.lit ? Theme.buttonTextOn : chip.readyFace ? (chipTap.pressed ? "white" : Theme.tuneReadyText) : Theme.buttonText
            Accessible.ignored: true
        }
        TapHandler {
            id: chipTap
            enabled: chip.active
            onTapped: chip.tapped()
            onLongPressed: chip.held()
        }
    }

    // Roadmap 475 (Christoph Steinert DM5HF; agreed on pictures 2026-12-21):
    // VOX on and off in one tap, lit while on; its level and delay stay on
    // the TX tab. Only in the voice modes, where the radio's VOX keys.
    Chip {
        objectName: "tuneGroupVox"
        anchors.verticalCenter: parent.verticalCenter
        visible: ["USB", "LSB", "AM", "SAM", "DSB", "FM", "NFM", "DFM"].indexOf(Engine.mode) >= 0
        label: qsTr("VOX")
        Accessible.name: Engine.phone.voxOn ? qsTr("VOX, on") : qsTr("VOX, off")
        lit: !!Engine.phone.voxOn
        onTapped: Engine.setPhone("voxOn", Engine.phone.voxOn ? 0 : 1)
    }
    Chip {
        objectName: "tuneGroupTune"
        anchors.verticalCenter: parent.verticalCenter
        label: Engine.tuning ? qsTr("TUNE ●") : Engine.txLocked ? qsTr("TUNE · SB") : qsTr("TUNE")
        Accessible.name: Engine.tuning ? qsTr("Tune, transmitting") : Engine.txLocked ? qsTr("Tune, transmit locked, standby") : qsTr("Tune")
        Accessible.description: Engine.txLocked && !Engine.tuning ? qsTr("hold for a second to arm transmit") : ""
        lit: Engine.tuning
        litColor: Theme.transmit
        txReady: Engine.tuneAvailable && !Engine.txLocked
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
