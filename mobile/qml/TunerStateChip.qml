import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A Tuner meter's name filled with the tuner's state (roadmap 284), in the
// amplifier's colours (202; the user, 2026-12-03: "värikoodit kuten
// ampillakin"): in line red (a Tuner Genius XL's Operate, a KAT500's Auto or
// Manual), Standby green, tuning red with its word, a fault orange, and
// Bypass a colour of its own. The tuner the meters read: a TGXL the radio
// reports, else a KAT500, else an amplifier's own ATU (roadmap 285: an
// RF2K-S's, read only, its API cannot set it; a KPA1500's In line /
// Bypass). A tap on it opens the tuner's own modes (TGXL: Standby / Bypass /
// Operate; KAT500: Auto / Manual / Bypass; KPA1500: In line / Bypass), each
// asked first, with Control on (Radio Setup › Amp), and the Amp tab.
Rectangle {
    id: chip
    objectName: "tunerStateChip"
    property string name: "Tuner"
    property real fontPx: 12
    property real roomWidth: 200
    property bool lightFace: false
    // In MeterView's order for "Tuner SWR".
    // Only on a face that shows a Tuner reading (the gauge sets it), as the
    // amplifier's chip (roadmap 310).
    property bool active: true
    readonly property string tunerKind: !active ? "" : !!Engine.tgxl.present ? "tgxl" : !!Engine.kat500.set ? "kat500"
                                      : !!Engine.amp.set ? "rf2k" : !!Engine.kpa.set ? "kpa" : ""
    readonly property bool tgxl: tunerKind === "tgxl"
    readonly property var t: tunerKind === "tgxl" ? Engine.tgxl : tunerKind === "kat500" ? Engine.kat500
                           : tunerKind === "rf2k" ? Engine.amp : tunerKind === "kpa" ? Engine.kpa : null
    readonly property bool reading: !t ? false : tgxl ? true
        : tunerKind === "kat500" ? (t.state === "connected" && t.power === true) : t.state === "connected"
    // An amplifier's fault stays on its Amp name.
    readonly property string faultText: !t ? "" : tgxl ? (t.alert || "") : tunerKind === "kat500" ? (t.fault || "") : ""
    // OPERATE / BYPASS / STANDBY / TUNING (TGXL), AUTO / MANUAL / BYPASS /
    // TUNING (KAT500, an RF2K-S's tuner; OFF gives no colour), IN LINE /
    // BYPASS / TUNING (a KPA1500's ATU): the word the popup's title shows.
    readonly property string stateWord: !t ? "" : tgxl
        ? (t.tuning ? "TUNING" : !t.operate ? "STANDBY" : t.bypass ? "BYPASS" : "OPERATE")
        : tunerKind === "kat500"
        ? (t.tuning ? "TUNING" : (t.mode === "BYPASS" || t.bypassed === true) ? "BYPASS" : (t.mode || ""))
        : tunerKind === "rf2k"
        ? (["AUTO", "MANUAL", "BYPASS", "TUNING"].indexOf(t.tuner) >= 0 ? t.tuner : "")
        : (t.tuning ? "TUNING" : t.atu === "INLINE" ? "IN LINE" : t.atu === "BYPASS" ? "BYPASS" : "")
    readonly property string mode: !reading || stateWord === "" ? ""
        : faultText.length > 0 ? "FAULT" : stateWord === "STANDBY" ? "STANDBY"
        : stateWord === "BYPASS" ? "BYPASS" : stateWord === "TUNING" ? "TUNING" : "INLINE"
    readonly property string word: mode === "FAULT" ? qsTr("FAULT") : mode === "STANDBY" ? qsTr("STBY")
        : mode === "BYPASS" ? qsTr("BYP") : mode === "TUNING" ? qsTr("TUNE")
        : stateWord === "OPERATE" ? qsTr("OPER") : stateWord === "AUTO" ? qsTr("AUTO") : stateWord === "MANUAL" ? qsTr("MAN")
        : stateWord === "IN LINE" ? qsTr("IN") : ""
    TextMetrics { id: fullMetrics; font: label.font; text: chip.name + " " + chip.word }
    // Roadmap 495: OPER and STBY by colour alone unless asked for; BYPASS,
    // TUNING, AUTO, MAN and a fault say what the colour does not.
    readonly property bool wordWanted: !Engine.meterStateColourOnly || (word !== qsTr("OPER") && word !== qsTr("STBY"))
    readonly property string shown: wordWanted && word.length > 0 && fullMetrics.advanceWidth + 10 <= roomWidth
                                    ? name + " " + word : mode === "FAULT" ? name + " !" : name
    implicitWidth: label.implicitWidth + (mode ? 10 : 0)
    implicitHeight: Math.round(fontPx * 1.4)
    radius: 3
    // Roadmap 400: a Tuner Genius XL in FlexRadio's colours (in line green,
    // red while it tunes, Standby yellow; Bypass keeps its blue).
    readonly property bool flexColours: tgxl
    color: mode === "INLINE" ? (flexColours ? Theme.flexOperate : Theme.stateOperate)
         : mode === "TUNING" ? (flexColours ? Theme.flexKeyed : Theme.stateOperate)
         : mode === "STANDBY" ? (flexColours ? Theme.flexStandby : Theme.stateStandby)
         : mode === "BYPASS" ? Theme.stateBypass : mode === "FAULT" ? Theme.stateFault : "transparent"

    Text {
        id: label
        Accessible.ignored: true
        anchors.centerIn: parent
        text: chip.shown
        font.pixelSize: chip.fontPx
        font.bold: true
        color: chip.mode === "INLINE" && chip.flexColours ? "#101010"
             : chip.mode === "INLINE" || chip.mode === "TUNING" || chip.mode === "BYPASS" ? "white"
             : chip.mode ? "#101010" : chip.lightFace ? Theme.accent : "#3fb6ff"
    }
    Accessible.role: Accessible.Button
    Accessible.name: chip.mode ? qsTr("Tuner: %1").arg(chip.mode === "FAULT" ? qsTr("fault") : chip.stateWord.toLowerCase())
                               : qsTr("Tuner")
    Accessible.description: qsTr("Opens the tuner's modes")
    Accessible.onPressAction: chip.openModes()
    TapHandler {
        margin: 10
        gesturePolicy: TapHandler.ReleaseWithinBounds
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onTapped: chip.openModes()
    }

    // The modes popup, made only when it opens (roadmap 310): this chip is
    // on every meter face (8 of them) and each closed popup's bindings ran
    // with every tuner reading, its "is the radio transmitting" with every
    // meter packet (Larry Averbeck W9FLA's PGXL and TGXL from beta 130).
    function openModes() {
        modesLoader.active = true
        modesLoader.item.open()
    }
    Loader {
        id: modesLoader
        active: false
        sourceComponent: Component {
            Popup {
                id: modes
                objectName: "tunerModes"
                parent: Overlay.overlay
                anchors.centerIn: parent
                width: Math.min(parent ? parent.width - 2 * Theme.spacing : 360, 380)
                modal: true
                padding: Theme.spacing
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
                // An RF2K-S's tuner is read only (its API cannot set it).
                readonly property bool control: !!chip.t && !!chip.t.control && chip.tunerKind !== "rf2k"
                readonly property bool canCommand: control && chip.reading && !Engine.radioTransmitting && !chip.t.pending
                                                   && !chip.t.tuning && (chip.tunerKind !== "kat500" || (!chip.t.tune && !chip.t.busy))
                property string asking: ""
                onClosed: {
                    asking = ""
                    Qt.callLater(() => { modesLoader.active = false })
                }
                // The modes as the Amp tab lists them, in its order.
                readonly property var choices: chip.tunerKind === "kpa"
                    ? [{ id: "inline", text: qsTr("In line"), on: chip.stateWord === "IN LINE", face: Theme.stateOperate, ink: "white" },
                       { id: "bypass", text: qsTr("Bypass"), on: chip.stateWord === "BYPASS", face: Theme.stateBypass, ink: "white" }]
                    : chip.tgxl
                    ? [{ id: "standby", text: qsTr("Standby"), on: chip.stateWord === "STANDBY", face: Theme.flexStandby, ink: "#101010" },
                       { id: "bypass", text: qsTr("Bypass"), on: chip.stateWord === "BYPASS", face: Theme.stateBypass, ink: "white" },
                       { id: "operate", text: qsTr("Operate"), on: chip.stateWord === "OPERATE", face: Theme.flexOperate, ink: "#101010" }]
                    : [{ id: "auto", text: qsTr("Auto"), on: chip.stateWord === "AUTO", face: Theme.stateOperate, ink: "white" },
                       { id: "manual", text: qsTr("Manual"), on: chip.stateWord === "MANUAL", face: Theme.stateOperate, ink: "white" },
                       { id: "bypass", text: qsTr("Bypass"), on: chip.stateWord === "BYPASS", face: Theme.stateBypass, ink: "white" }]
                function question(what) {
                    return what === "reset" ? qsTr("Clear the tuner's fault?")
                        : chip.tunerKind === "kpa" ? (what === "inline" ? qsTr("Put the amplifier's ATU in line?")
                                                                        : qsTr("Bypass the amplifier's ATU?"))
                        : chip.tgxl ? (what === "bypass" ? qsTr("Bypass the Tuner Genius XL?")
                                       : what === "standby" ? qsTr("Put the Tuner Genius XL in STANDBY?")
                                       : qsTr("Put the Tuner Genius XL in OPERATE?"))
                        : qsTr("Put the tuner in %1?").arg(what.toUpperCase())
                }
                function send(what) {
                    if (chip.tunerKind === "kpa") {
                        Engine.kpaSetAtu(what === "inline")
                    } else if (chip.tgxl) {
                        if (what === "standby") Engine.tgxlSetOperate(false)
                        else { Engine.tgxlSetOperate(true); Engine.tgxlSetBypass(what === "bypass") }
                    } else if (what === "reset") {
                        Engine.kat500ClearFault()
                    } else {
                        Engine.kat500SetMode(what)
                    }
                    close()
                }
                contentItem: ColumnLayout {
                    spacing: Theme.spacing / 2
                    // The title (or the question while one waits) and the Amp tab in
                    // its row's free room: no row of its own.
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: modes.asking !== "" ? modes.question(modes.asking)
                                : qsTr("%1: %2").arg(chip.tgxl ? "TGXL" : chip.tunerKind === "kat500" ? "KAT500"
                                                     : chip.tunerKind === "kpa" ? qsTr("KPA1500 ATU")
                                                     : qsTr("%1 tuner").arg(chip.t && chip.t.device ? chip.t.device : "RF2K-S"))
                                                .arg(chip.stateWord || "–")
                            wrapMode: Text.WordWrap
                            Accessible.role: Accessible.Heading
                            color: Theme.text
                            font.pixelSize: Theme.px(16)
                            font.bold: true
                        }
                        AppButton {
                            objectName: "tunerModesTab"
                            visible: modes.asking === ""
                            text: qsTr("Amp tab ›")
                            onClicked: {
                                modes.close()
                                Engine.controlsSectionRequested("Amp", true)
                            }
                        }
                    }
                    // The fault and, for a KAT500 with control, its clear beside it.
                    RowLayout {
                        Layout.fillWidth: true
                        visible: chip.mode === "FAULT" && modes.asking === ""
                        Label {
                            Layout.fillWidth: true
                            text: chip.faultText
                            color: Theme.warning
                            font.pixelSize: Theme.px(14)
                            wrapMode: Text.WordWrap
                        }
                        AppButton {
                            objectName: "tunerModesReset"
                            visible: chip.tunerKind === "kat500" && modes.control
                            text: qsTr("Reset fault")
                            primary: true
                            checked: true
                            faceOn: Theme.stateFault
                            textOn: "#101010"
                            enabled: modes.control && chip.reading && !Engine.radioTransmitting
                            onClicked: modes.asking = "reset"
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: modes.control
                        Repeater {
                            model: modes.asking === "" ? modes.choices : []
                            AppButton {
                                required property var modelData
                                objectName: "tunerModes_" + modelData.id
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                text: modelData.text
                                checked: modelData.on
                                faceOn: modelData.face
                                textOn: modelData.ink
                                enabled: modes.canCommand
                                onClicked: if (!checked) modes.asking = modelData.id
                            }
                        }
                        AppButton {
                            objectName: "tunerModesNo"
                            visible: modes.asking !== ""
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("No")
                            onClicked: modes.asking = ""
                        }
                        AppButton {
                            objectName: "tunerModesYes"
                            visible: modes.asking !== ""
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("Yes")
                            primary: true
                            onClicked: modes.send(modes.asking)
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.touchTarget
                        visible: !modes.control
                        verticalAlignment: Text.AlignVCenter
                        text: chip.tunerKind === "rf2k" ? qsTr("Read only: the RF2K-S's tuner is set on the amplifier.")
                                                        : qsTr("Read only: Control is in Radio Setup › Amp.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(14)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
