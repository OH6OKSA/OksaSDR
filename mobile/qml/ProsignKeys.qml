import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Roadmap 255 (b), Ian Gilchrist VK1HF: the prosigns as keys, so they need
// not be remembered. The radio's keyer sends each from one character
// (= BT, + AR, ( KN, & BK, > SK). SK is > since early 2025: FlexRadio
// moved CWX to the WinKeyer table, where $ is SX (...-..-, heard as V U:
// Ian on the air, beta 127) and > is SK (...-.-). With live typing on, a key sends its
// prosign at once; otherwise its character goes into the text at the
// cursor. The keys keep the text field's focus and keyboard.
RowLayout {
    id: keys
    property Item target: null
    property bool live: false
    spacing: Theme.spacing / 2
    Repeater {
        model: [{ name: "BT", ch: "=" }, { name: "AR", ch: "+" }, { name: "KN", ch: "(" },
                { name: "BK", ch: "&" }, { name: "SK", ch: ">" }]
        delegate: AppButton {
            required property var modelData
            objectName: "prosign_" + modelData.name
            readonly property bool keepsTextFocus: true
            text: modelData.name
            Accessible.name: qsTr("Prosign %1").arg(modelData.name)
            Accessible.description: keys.live ? qsTr("sends it now") : qsTr("puts %1 in the text").arg(modelData.ch)
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            // Roadmap 309 (Ian VK1HF, iPad 13" upright, the pinned panel): at
            // most as wide as the name, narrower when the row has less room,
            // so five keys never push their panel wider than its column.
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.maximumWidth: implicitWidth
            onClicked: {
                if (keys.live) {
                    Engine.sendCwxChar(modelData.ch)
                } else if (keys.target) {
                    keys.target.insert(keys.target.cursorPosition, modelData.ch)
                }
            }
        }
    }
}
