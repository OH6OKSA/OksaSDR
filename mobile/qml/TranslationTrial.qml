import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// In a trial build of the live translation only (OKSASDR_TRIAL): the server
// at home its languages come from, changed without a new build.
RowLayout {
    readonly property var t: Engine.translation
    spacing: 6
    Label { text: qsTr("Trial: languages from"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
    AppTextField {
        id: field
        objectName: "translateAddress"
        Accessible.name: qsTr("Address the languages come from")
        Layout.preferredWidth: Math.ceil(21 * font.pixelSize * 0.62) + leftPadding + rightPadding
        font.pixelSize: Theme.px(15)
        // (the keyboard for numbers has no ":")
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        text: parent.t.address
        // One that is not at home goes back to the old one.
        onEditingFinished: {
            parent.t.address = text
            text = Qt.binding(() => parent.t.address)
        }
        onAccepted: focus = false
    }
}
