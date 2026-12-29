import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Setup › Transmit, this device's part (roadmap 131): the learned PTT key,
// moved here from the TX tab. Not in CW, where the key is the CW key.
ColumnLayout {
    spacing: Theme.spacing / 2
    // A learned PTT key (roadmap 121, Rob Metallo VA3MET's UNIWA F400, whose
    // side key sends F2): the next key or combination pressed after Learn
    // becomes PTT (Option + Space; modifiers alone, Control + Option),
    // held as long as the key (Tap on / off: a press toggles), wherever the
    // keyboard is; it no longer acts as itself. Space stays PTT beside it,
    // unless switched off (the page's next row, roadmap 209).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("PTT key"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.preferredWidth: Theme.px(64) }
        Label {
            objectName: "pttKeyName"
            Layout.fillWidth: true
            text: Engine.pttKeyLearning ? qsTr("Press keys now…")
                  : Engine.pttKey !== 0 ? Engine.pttKeyName : qsTr("None")
            color: Engine.pttKeyLearning ? Theme.warning : Theme.text
            font.pixelSize: Theme.px(15)
            elide: Text.ElideRight
        }
        AppButton {
            objectName: "pttKeyLearn"
            text: Engine.pttKeyLearning ? qsTr("Cancel") : qsTr("Learn")
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.pttKeyLearning ? Engine.cancelPttKeyLearn() : Engine.learnPttKey()
        }
        AppButton {
            objectName: "pttKeyClear"
            visible: Engine.pttKey !== 0 && !Engine.pttKeyLearning
            text: qsTr("Clear")
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearPttKey()
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("For a button that types a key, as a keyboard does (a phone's side key, a foot switch, some Bluetooth buttons): tap Learn, then press it. Nothing happens? It may belong to PTT button below. A combination works too: hold the modifiers, such as Option, then press a key, or let go of the modifiers alone. Held, it keys as PTT; it no longer does what the key did before. Space is PTT beside it (below).")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // A Bluetooth push-to-talk button that is not a keyboard (roadmap 567,
    // Sloan Davis N3UPS's PTT-Z).
    RowLayout {
        id: buttonRow
        readonly property var b: Engine.pttButton
        readonly property bool looking: b.state === "searching" || b.state === "asking"
        visible: Engine.pttButtonAvailable
        Layout.fillWidth: true
        Label { text: qsTr("PTT button"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.preferredWidth: Theme.px(64); wrapMode: Text.WordWrap }
        Label {
            objectName: "pttButtonState"
            Layout.fillWidth: true
            text: {
                const b = buttonRow.b
                switch (b.state) {
                case "asking": return qsTr("Waiting for the Bluetooth permission…")
                case "searching": return qsTr("Press the button now…")
                case "notFound": return qsTr("None found")
                case "denied": return b.found ? qsTr("%1: Bluetooth is not allowed for OksaSDR").arg(b.name) : qsTr("Bluetooth is not allowed for OksaSDR")
                case "off": return b.found ? qsTr("%1: Bluetooth is off").arg(b.name) : qsTr("Bluetooth is off")
                case "connecting": return qsTr("%1, connecting…").arg(b.name)
                case "waiting": return qsTr("%1, not connected").arg(b.name)
                case "connected":
                    return (b.pressed ? qsTr("%1, pressed") : qsTr("%1, connected")).arg(b.name)
                           + (b.battery >= 0 ? qsTr(", battery %1 %").arg(b.battery) : "")
                }
                return qsTr("None")
            }
            color: buttonRow.looking ? Theme.warning : buttonRow.b.state === "connected" ? Theme.good : Theme.text
            font.pixelSize: Theme.px(15)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "pttButtonFind"
            text: buttonRow.looking ? qsTr("Cancel") : buttonRow.b.found ? qsTr("Forget") : qsTr("Find")
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: buttonRow.looking ? Engine.cancelPttButton() : buttonRow.b.found ? Engine.forgetPttButton() : Engine.findPttButton()
        }
    }
    // Two can be kept (a small button and a hand microphone, say): the one in
    // use is lit, a tap takes the other.
    Flow {
        visible: Engine.pttButtonAvailable && !buttonRow.looking && buttonRow.b.found
        Layout.fillWidth: true
        Layout.leftMargin: Theme.px(64) + buttonRow.spacing
        spacing: Theme.spacing
        Repeater {
            model: buttonRow.b.kept.length > 1 ? buttonRow.b.kept : []
            delegate: AppButton {
                required property int index
                required property var modelData
                objectName: "pttButtonUse_" + index
                text: modelData.name
                checked: modelData.used
                width: Math.max(Theme.buttonWidth, implicitWidth)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.usePttButton(index)
            }
        }
        AppButton {
            objectName: "pttButtonAnother"
            visible: buttonRow.b.kept.length === 1
            text: qsTr("Find another")
            width: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.findPttButton()
        }
        Label {
            objectName: "pttButtonNote"
            visible: text.length > 0
            text: buttonRow.b.note
            color: Theme.warning
            font.pixelSize: Theme.px(13)
            height: Theme.touchTarget
            verticalAlignment: Text.AlignVCenter
        }
    }
    Label {
        visible: Engine.pttButtonAvailable
        Layout.fillWidth: true
        text: qsTr("For a Bluetooth push-to-talk button or a hand microphone with a PTT: PTT-Z, Focket PTT-Z01, PRYME BT-PTT-Z and others. Tap Find, then press its PTT. After that hold it to transmit. If its link is lost, the transmission ends at once. Find another keeps a second one too; a tap on a name takes that one into use.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

}
