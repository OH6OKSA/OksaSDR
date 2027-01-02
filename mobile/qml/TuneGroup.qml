import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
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
    // A 320 pt phone on its side: less room around the words, so that MEM
    // stays on the screen (475 e). looseWidth is the width without it, from
    // the words alone, so the choice never swings.
    property bool tight: false
    readonly property int chipPad: tight ? 4 : 12
    readonly property real looseWidth: [voxChip, tuneChip, atuChip, memChip].reduce(
        (w, c) => c.visible ? w + (w > 0 ? spacing : 0) + c.looseWidth : w, 0)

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
        readonly property real looseWidth: chipText.implicitWidth + 12
        implicitWidth: chipText.implicitWidth + tg.chipPad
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
        RealLight { pic: chipTap.pressed ? "key-down" : chip.lit || chip.readyFace ? "key-lit" : "key-up" }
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
        id: voxChip
        objectName: "tuneGroupVox"
        anchors.verticalCenter: parent.verticalCenter
        visible: ["USB", "LSB", "AM", "SAM", "DSB", "FM", "NFM", "DFM"].indexOf(Engine.mode) >= 0
        label: qsTr("VOX")
        Accessible.name: Engine.phone.voxOn ? qsTr("VOX, on") : qsTr("VOX, off")
        Accessible.description: qsTr("hold for VOX level and delay")
        lit: !!Engine.phone.voxOn
        onTapped: Engine.setPhone("voxOn", Engine.phone.voxOn ? 0 : 1)
        // The user, 2026-12-21: with VOX on the page its settings belong
        // behind it: a hold opens VOX, its level and delay, as on the TX tab.
        onHeld: voxPanel.open()

        Popup {
            id: voxPanel
            objectName: "voxPanel"
            parent: voxChip
            y: voxChip.height + 4
            x: Math.round((voxChip.width - width) / 2)
            // Kept inside the window, whatever the chip's place.
            margins: Theme.spacing
            width: Math.min(Theme.px(380), (Overlay.overlay ? Overlay.overlay.width : 400) - 2 * Theme.spacing)
            padding: Theme.spacing
            modal: true
            dim: false
            background: Rectangle {
                color: Theme.surface
                border.color: Theme.surfaceRaised
                radius: Theme.radius
                RealPaint {}
            }
            contentItem: ColumnLayout {
                spacing: Theme.spacing / 2
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("VOX")
                        Accessible.role: Accessible.Heading
                        color: Theme.text
                        font.bold: true
                        font.pixelSize: Theme.px(16)
                        Layout.fillWidth: true
                    }
                    AppButton { objectName: "voxPanelClose"; text: qsTr("Close"); onClicked: voxPanel.close() }
                }
                // The TX tab's two rows: VOX on / off with its level, then the delay.
                RowLayout {
                    Layout.fillWidth: true
                    AppButton {
                        objectName: "voxPanelOn"
                        text: qsTr("VOX")
                        checked: !!Engine.phone.voxOn
                        Layout.preferredWidth: 64
                        onClicked: Engine.setPhone("voxOn", checked ? 0 : 1)
                    }
                    FineSlider {
                        id: voxLevelSlider
                        objectName: "voxPanelLevel"
                        accessibleName: qsTr("VOX level")
                        Layout.fillWidth: true
                        from: 0; to: 100; stepSize: 1
                        liveDrag: false
                        value: Engine.phone.voxLevel || 0
                        onMoved: (v) => Engine.setPhone("voxLevel", Math.round(v))
                    }
                    Label {
                        text: Math.round(voxLevelSlider.shown)
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        Layout.preferredWidth: 28
                        horizontalAlignment: Text.AlignRight
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("Delay")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(15)
                        Layout.preferredWidth: 64
                    }
                    FineSlider {
                        id: voxDelaySlider
                        objectName: "voxPanelDelay"
                        accessibleName: qsTr("VOX delay")
                        Layout.fillWidth: true
                        from: 0; to: 100; stepSize: 1
                        liveDrag: false
                        value: Engine.phone.voxDelay || 0
                        onMoved: (v) => Engine.setPhone("voxDelay", Math.round(v))
                    }
                    Label {
                        text: Math.round(voxDelaySlider.shown)
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        Layout.preferredWidth: 28
                        horizontalAlignment: Text.AlignRight
                    }
                }
                Label {
                    visible: Engine.usingDeviceMicrophone && !!Engine.phone.voxOn
                    Layout.fillWidth: true
                    text: Engine.voxHoldsMicrophone
                          ? qsTr("VOX keeps this device's microphone open and sends it to the radio, whose VOX keys on speech: use a headset, as sound from the speaker would key it too.")
                          : qsTr("In standby (SB) VOX cannot key: the microphone opens once transmit is unlocked (OA).")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    wrapMode: Text.Wrap
                }
            }
        }
    }
    Chip {
        id: tuneChip
        objectName: "tuneGroupTune"
        anchors.verticalCenter: parent.verticalCenter
        label: Engine.tuning ? qsTr("TUNE ●") : Engine.txLocked ? qsTr("TUNE · SB") : qsTr("TUNE")
        Accessible.name: Engine.tuning ? qsTr("Tune, transmitting") : Engine.txLocked ? qsTr("Tune, transmit locked, standby") : qsTr("Tune")
        Accessible.description: Engine.txLocked && !Engine.tuning ? qsTr("hold for a second to unlock transmit") : ""
        lit: Engine.tuning
        litColor: Theme.transmit
        txReady: Engine.tuneAvailable && !Engine.txLocked
        active: Engine.tuneAvailable || Engine.tuning
        onTapped: Engine.toggleTune()
        // Transmit lock in standby: held for a second, it arms (as the TX tab).
        onHeld: Engine.txLocked ? Engine.armTransmit() : Engine.toggleTune()
    }
    Chip {
        id: atuChip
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
        id: memChip
        objectName: "tuneGroupMem"
        anchors.verticalCenter: parent.verticalCenter
        visible: Engine.hasTunerMemories
        label: qsTr("MEM")
        Accessible.name: Engine.atuMemories ? qsTr("ATU memories, on") : qsTr("ATU memories, off")
        lit: Engine.atuMemories
        onTapped: Engine.atuMemories = !Engine.atuMemories
    }
}
