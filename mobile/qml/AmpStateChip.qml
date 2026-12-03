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
    readonly property var a: Engine.amp
    readonly property bool reading: !!a && a.state === "connected"
    readonly property string mode: !reading ? ""
        : (a.fault || a.ifaceError) ? "FAULT" : a.operate === "OPERATE" ? "OPERATE"
        : a.operate === "STANDBY" ? "STANDBY" : ""   // a KPA500 / KPA1500 switched off ("POWER OFF"): no state colour
    readonly property string word: mode === "OPERATE" ? qsTr("OPER") : mode === "STANDBY" ? qsTr("STBY")
                                  : mode === "FAULT" ? qsTr("FAULT") : ""
    TextMetrics { id: fullMetrics; font: label.font; text: chip.name + " " + chip.word }
    readonly property string shown: word.length > 0 && fullMetrics.advanceWidth + 10 <= roomWidth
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
    color: mode === "OPERATE" ? Theme.transmitTag : mode === "STANDBY" ? "#00cc66"
         : mode === "FAULT" ? "#ff9800" : "transparent"   // orange in both themes (the user, 2026-12-03: B)

    Text {
        id: label
        Accessible.ignored: true
        anchors.centerIn: parent
        text: chip.shown
        font.pixelSize: chip.fontPx
        font.bold: true
        color: chip.mode === "OPERATE" ? "white" : chip.mode ? "#101010" : chip.lightFace ? Theme.accent : "#3fb6ff"
    }
    Accessible.role: Accessible.Button
    Accessible.name: chip.mode === "OPERATE" ? qsTr("Amplifier: operate") : chip.mode === "STANDBY" ? qsTr("Amplifier: standby")
                   : chip.mode === "FAULT" ? qsTr("Amplifier: fault") : qsTr("Amplifier")
    Accessible.description: qsTr("Opens the amplifier's modes")
    Accessible.onPressAction: modes.open()
    // A finger's room around the small chip; it takes the tap from the
    // meter's own (which opens the meter's choices).
    TapHandler {
        margin: 10
        gesturePolicy: TapHandler.ReleaseWithinBounds
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onTapped: modes.open()
    }

    Popup {
        id: modes
        objectName: "ampModes"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 2 * Theme.spacing : 360, 380)
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised }
        readonly property bool control: !!chip.a && !!chip.a.control
        readonly property bool canCommand: control && chip.reading && !Engine.radioTransmitting && !chip.a.pending
        property string asking: ""
        onClosed: asking = ""
        function send(what) {
            const kpa = chip.a.model === "KPA1500", kpa500 = chip.a.model === "KPA500"
            if (what === "reset") {
                kpa500 ? Engine.kpa500ClearFault() : kpa ? Engine.kpaClearFault() : Engine.ampResetError()
            } else {
                const on = what === "operate"
                kpa500 ? Engine.kpa500SetOperate(on) : kpa ? Engine.kpaSetOperate(on) : Engine.ampSetOperate(on)
            }
            close()
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2
            Label {
                Layout.fillWidth: true
                // As the Amp tab names it ("RF2K-S Shack"), with its mode; while
                // a change waits for its Yes, the question in its place.
                text: modes.asking === "operate" ? qsTr("Put the amplifier in OPERATE?")
                    : modes.asking === "standby" ? qsTr("Put the amplifier in STANDBY?")
                    : modes.asking === "reset" ? qsTr("Reset the amplifier's fault?")
                    : chip.a ? qsTr("%1: %2").arg((chip.a.device || chip.a.model || "RF2K-S") + (chip.a.name ? " " + chip.a.name : ""))
                                             .arg(chip.a.operate || "–") : qsTr("Amplifier")
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(16)
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                visible: chip.mode === "FAULT"
                text: chip.a ? (chip.a.fault || chip.a.ifaceError || "") : ""
                color: Theme.warning
                font.pixelSize: Theme.px(14)
                wrapMode: Text.WordWrap
            }
            // One row: Standby / Operate as the Amp tab's pair (the other one
            // asks first, its question in the title and No / Yes in this
            // row's place); read only, the reason in their place. No rows
            // added for a state (the user, 2026-12-03).
            RowLayout {
                Layout.fillWidth: true
                visible: modes.control
                AppButton {
                    objectName: "ampModesStandby"
                    visible: modes.asking === ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    // The chip's colours: the mode it is in, at a glance.
                    faceOn: "#00cc66"
                    textOn: "#101010"
                    text: qsTr("Standby")
                    checked: chip.a && chip.a.operate === "STANDBY"
                    enabled: modes.canCommand
                    onClicked: if (!checked) modes.asking = "standby"
                }
                AppButton {
                    objectName: "ampModesOperate"
                    visible: modes.asking === ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    faceOn: Theme.transmitTag
                    textOn: "white"
                    text: qsTr("Operate")
                    checked: chip.a && chip.a.operate === "OPERATE"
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
            // Reset (after a fault, with control) and the Amp tab share a row:
            // two halves, not a row more.
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "ampModesReset"
                    visible: chip.mode === "FAULT" && modes.control && modes.asking === ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Reset fault")
                    // The fault's orange, as the chip: a look, not a state
                    // (primary: a screen reader is not told it is selected).
                    primary: true
                    checked: true
                    faceOn: "#ff9800"
                    textOn: "#101010"
                    enabled: modes.canCommand
                    onClicked: modes.asking = "reset"
                }
                AppButton {
                    objectName: "ampModesTab"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Amp tab ›")
                    onClicked: {
                        modes.close()
                        Engine.controlsSectionRequested("Amp", true)
                    }
                }
            }
        }
    }
}
