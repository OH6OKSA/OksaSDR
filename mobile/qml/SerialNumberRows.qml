import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 8 (Sebastian Schumann DG5CST): the contest serial number {NR}
// sends in the CW memories and the RTTY / PSK macros, one number for both:
// on or off, and the next one (a logged CW, RTTY or PSK QSO keeps it as STX
// and moves on). Off, {NR} sends nothing; the number's row stays, dimmed.
// In both editors (CwMemoryEditor, TextMacroEditor).
ColumnLayout {
    spacing: Theme.spacing
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Serial numbers"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        AppButton {
            objectName: "cwSerialOff"
            text: qsTr("Off"); checked: !Engine.cwSerialOn; focusPolicy: Qt.NoFocus; Layout.preferredWidth: 64
            Accessible.name: qsTr("%1: %2").arg(qsTr("Serial numbers")).arg(text)
            onClicked: Engine.cwSerialOn = false
        }
        AppButton {
            objectName: "cwSerialOn"
            text: qsTr("On"); checked: Engine.cwSerialOn; focusPolicy: Qt.NoFocus; Layout.preferredWidth: 64
            Accessible.name: qsTr("%1: %2").arg(qsTr("Serial numbers")).arg(text)
            onClicked: Engine.cwSerialOn = true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        enabled: Engine.cwSerialOn
        opacity: enabled ? 1.0 : 0.5
        Label { text: qsTr("Next"); color: Theme.text; font.pixelSize: Theme.px(15) }
        AppTextField {
            id: serialField
            objectName: "cwSerialNext"
            Accessible.name: qsTr("Next serial number")
            text: Engine.cwSerialNext
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1; top: 99999 }
            font.pixelSize: Theme.px(17)
            Layout.preferredWidth: 80
            onEditingFinished: if (acceptableInput) Engine.cwSerialNext = parseInt(text)
        }
        AppButton { objectName: "cwSerialDown"; text: "−"; Accessible.name: qsTr("One lower"); focusPolicy: Qt.NoFocus; Layout.preferredWidth: 48; onClicked: Engine.cwSerialNext = Engine.cwSerialNext - 1 }
        AppButton { objectName: "cwSerialUp"; text: "+"; Accessible.name: qsTr("One higher"); focusPolicy: Qt.NoFocus; Layout.preferredWidth: 48; onClicked: Engine.cwSerialNext = Engine.cwSerialNext + 1 }
        AppButton { objectName: "cwSerialReset"; text: qsTr("Reset to 1"); focusPolicy: Qt.NoFocus; Layout.fillWidth: true; onClicked: Engine.cwSerialNext = 1 }
    }
}
