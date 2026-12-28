import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// An amplifier reading's name on a meter, filled with the amplifier's state
// (roadmap 202), in the colours amplifiers' own lamps use (the user,
// 2026-12-03): Operate red, Standby green, Fault orange. Where the meter's
// header has room the state's word is in it too ("Amp Power OPER"); on a
// small phone the colour and the name ("Amp"), and a fault's "!" (green and
// orange are alike in brightness, and to red-green colour-blind eyes).
// A tap on it (not on the rest of the meter, which still chooses what the
// meter shows) opens the amplifier's modes: Standby / Operate, Reset after a
// fault, and the Amp tab for the rest.
Rectangle {
    id: chip
    objectName: "ampStateChip"
    property string name: "Amp"
    property real fontPx: 12
    // How wide the chip may be: the header's room beside the value.
    property real roomWidth: 200
    property bool lightFace: false
    // The amplifier the meters read, in MeterView.qml's order: an RF2K-S set
    // up in Radio Setup, else a KPA1500, else a KPA500, else a PGXL the radio
    // reports. Not the RF2K-S alone: Sergio LU7YS's KPA500 left the name
    // uncoloured in Operate and Standby alike (build 230, 2026-12-03).
    // Only on a face that shows an Amp reading (the gauge sets it): every
    // meter face has this chip, and an inactive one reads no amplifier, so
    // it does not follow each of its readings (roadmap 310: Larry Averbeck
    // W9FLA's PGXL from beta 130, 8 chips on each meter packet).
    property bool active: true
    readonly property string ampKind: !active ? "" : !!Engine.amp.set ? "rf2k" : !!Engine.kpa.set ? "kpa"
                                    : !!Engine.kpa500.set ? "kpa500" : !!Engine.lux.set ? "lux" : !!Engine.pgxl.present ? "pgxl" : "rf2k"
    readonly property var a: ampKind === "" ? null : ampKind === "kpa" ? Engine.kpa : ampKind === "kpa500" ? Engine.kpa500
                           : ampKind === "lux" ? Engine.lux
                           : ampKind === "pgxl" ? Engine.pgxl : Engine.amp
    // As the meter's own reading is live (MeterView.ampLive).
    readonly property bool reading: !!a && (ampKind === "pgxl" ? !!a.metersLive : a.state === "connected")
    // OPERATE / STANDBY / POWER OFF as the Amp tab shows it; a PGXL reports
    // a yes / no.
    readonly property string operateWord: !a ? "" : ampKind === "pgxl" ? (a.operate ? "OPERATE" : "STANDBY")
                                                                     : (a.operate || "")
    // A fault's text: an RF2K-S's error or interface error, a KPA1500's or
    // KPA500's fault code, a PGXL's alert.
    readonly property string faultText: !a ? "" : ampKind === "pgxl" ? (a.alert || "")
                                                                  : (a.fault || a.ifaceError || "")
    readonly property string mode: !reading ? ""
        : faultText.length > 0 ? "FAULT" : operateWord === "OPERATE" ? "OPERATE"
        : operateWord === "STANDBY" ? "STANDBY" : ""   // a KPA500 / KPA1500 switched off ("POWER OFF"): no state colour
    // Roadmap 400: a Power Genius XL in FlexRadio's colours (Standby yellow,
    // Operate green, red while keyed); the others in the lamp colours.
    readonly property bool flexColours: ampKind === "pgxl"
    readonly property bool keyed: flexColours && mode === "OPERATE" && Engine.radioTransmitting
    readonly property string word: mode === "OPERATE" ? qsTr("OPER") : mode === "STANDBY" ? qsTr("STBY")
                                  : mode === "FAULT" ? qsTr("FAULT") : ""
    TextMetrics { id: fullMetrics; font: label.font; text: chip.name + " " + chip.word }
    // Roadmap 495 (Larry Averbeck): by colour alone unless the user asks
    // for the word (Radio Setup › App); a fault always says so.
    readonly property bool wordWanted: mode === "FAULT" || !Engine.meterStateColourOnly
    readonly property string shown: wordWanted && word.length > 0 && fullMetrics.advanceWidth + 10 <= roomWidth
                                    ? name + " " + word : mode === "FAULT" ? name + " !" : name
    implicitWidth: label.implicitWidth + (mode ? 10 : 0)
    implicitHeight: Math.round(fontPx * 1.4)
    radius: 3
    // White text 4.85 : 1 on the red; dark text 8.9 on the green and 8.8 on
    // the orange. Red is dark and green light, so the two differ in
    // brightness too (2.3 : 1), not only in hue. On a dark meter each chip
    // is 3.3 : 1 or more against its ground; on a light one the chip's word
    // carries it (no dark edge: it made the fault's colour look brown, the user
    // 2026-12-03).
    color: mode === "OPERATE" ? (!flexColours ? Theme.stateOperate : keyed ? Theme.flexKeyed : Theme.flexOperate)
         : mode === "STANDBY" ? (flexColours ? Theme.flexStandby : Theme.stateStandby)
         : mode === "FAULT" ? Theme.stateFault : "transparent"   // orange in both themes (the user, 2026-12-03: B)

    Text {
        id: label
        Accessible.ignored: true
        anchors.centerIn: parent
        text: chip.shown
        font.pixelSize: chip.fontPx
        font.bold: true
        color: chip.mode === "OPERATE" && (!chip.flexColours || chip.keyed) ? "white"
             : chip.mode ? "#101010" : chip.lightFace ? Theme.accent : "#3fb6ff"
    }
    Accessible.role: Accessible.Button
    Accessible.name: chip.mode === "OPERATE" ? qsTr("Amplifier: operate") : chip.mode === "STANDBY" ? qsTr("Amplifier: standby")
                   : chip.mode === "FAULT" ? qsTr("Amplifier: fault") : qsTr("Amplifier")
    Accessible.description: qsTr("Opens the amplifier's modes")
    Accessible.onPressAction: chip.openModes()
    // A finger's room around the small chip; it takes the tap from the
    // meter's own (which opens the meter's choices).
    TapHandler {
        margin: 10
        gesturePolicy: TapHandler.ReleaseWithinBounds
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onTapped: chip.openModes()
    }

    // The modes popup, made only when it opens (roadmap 310): this chip is
    // on every meter face (8 of them) and each closed popup's bindings ran
    // with every amplifier reading, its "is the radio transmitting" with every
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
                objectName: "ampModes"
                parent: Overlay.overlay
                anchors.centerIn: parent
                width: Math.min(parent ? parent.width - 2 * Theme.spacing : 360, 380)
                modal: true
                padding: Theme.spacing
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
                readonly property bool control: !!chip.a && !!chip.a.control
                readonly property bool canCommand: control && chip.reading && !Engine.radioTransmitting && !chip.a.pending
                property string asking: ""
                onClosed: {
                    asking = ""
                    Qt.callLater(() => { modesLoader.active = false })
                }
                function send(what) {
                    const k = chip.ampKind
                    if (what === "reset") {
                        k === "kpa500" ? Engine.kpa500ClearFault() : k === "kpa" ? Engine.kpaClearFault() : Engine.ampResetError()
                    } else {
                        const on = what === "operate"
                        k === "kpa500" ? Engine.kpa500SetOperate(on) : k === "kpa" ? Engine.kpaSetOperate(on)
                            : k === "lux" ? Engine.luxSetOperate(on)
                            : k === "pgxl" ? Engine.pgxlSetOperate(on) : Engine.ampSetOperate(on)
                    }
                    close()
                }
                contentItem: ColumnLayout {
                    spacing: Theme.spacing / 2
                    // The title (or the question while one waits) and the Amp tab in
                    // its row's free room (roadmap 285: no row of its own).
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            // The model ("KPA1500", "RF2K-S Shack") and its mode: one
                            // line beside Amp tab on the smallest phone (the maker's
                            // name wrapped it to two).
                            text: modes.asking === "operate" ? qsTr("Put the amplifier in OPERATE?")
                                : modes.asking === "standby" ? qsTr("Put the amplifier in STANDBY?")
                                : modes.asking === "reset" ? qsTr("Reset the amplifier's fault?")
                                : chip.a ? qsTr("%1: %2").arg((chip.ampKind === "rf2k" ? (chip.a.device || "RF2K-S")
                                                               : chip.ampKind === "pgxl" ? "PGXL" : chip.a.model)
                                                              + (chip.a.name ? " " + chip.a.name : ""))
                                                         .arg(chip.operateWord || "–") : qsTr("Amplifier")
                            wrapMode: Text.WordWrap
                            Accessible.role: Accessible.Heading
                            color: Theme.text
                            font.pixelSize: Theme.px(16)
                            font.bold: true
                        }
                        AppButton {
                            objectName: "ampModesTab"
                            visible: modes.asking === ""
                            text: qsTr("Amp tab ›")
                            onClicked: {
                                modes.close()
                                Engine.controlsSectionRequested("Amp", true)
                            }
                        }
                    }
                    // The fault and, with control, Reset fault beside it (a PGXL has
                    // no reset of its own here: its alert clears itself).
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
                            objectName: "ampModesReset"
                            visible: modes.control && chip.ampKind !== "pgxl"
                            text: qsTr("Reset fault")
                            // The fault's orange, as the chip: a look, not a state
                            // (primary: a screen reader is not told it is selected).
                            primary: true
                            checked: true
                            faceOn: Theme.stateFault
                            textOn: "#101010"
                            enabled: modes.canCommand
                            onClicked: modes.asking = "reset"
                        }
                    }
                    // Standby / Operate as the Amp tab's pair (the other one asks
                    // first, its question in the title and No / Yes in this row's
                    // place); read only, the reason in their place.
                    RowLayout {
                        Layout.fillWidth: true
                        visible: modes.control
                        AppButton {
                            objectName: "ampModesStandby"
                            visible: modes.asking === ""
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            faceOn: chip.flexColours ? Theme.flexStandby : Theme.stateStandby
                            textOn: "#101010"
                            text: qsTr("Standby")
                            checked: chip.operateWord === "STANDBY"
                            enabled: modes.canCommand
                            onClicked: if (!checked) modes.asking = "standby"
                        }
                        AppButton {
                            objectName: "ampModesOperate"
                            visible: modes.asking === ""
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            faceOn: chip.flexColours ? Theme.flexOperate : Theme.stateOperate
                            textOn: chip.flexColours ? "#101010" : "white"
                            text: qsTr("Operate")
                            checked: chip.operateWord === "OPERATE"
                            enabled: modes.canCommand
                            onClicked: if (!checked) modes.asking = "operate"
                        }
                        AppButton {
                            objectName: "ampModesNo"
                            visible: modes.asking !== ""
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("No")
                            onClicked: modes.asking = ""
                        }
                        AppButton {
                            objectName: "ampModesYes"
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
                        text: qsTr("Read only: Control is in Radio Setup › Amp.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(14)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
