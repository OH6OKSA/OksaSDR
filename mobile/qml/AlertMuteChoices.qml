import QtQuick
import AetherMobile

// For how long all alerts are muted (roadmap 563 e, Ian Gilchrist VK1HF):
// under the alert on the display and in Setup › Alert.
Item {
    id: choices
    signal chosen
    // The width comes from the page only: from the buttons too it went round.
    implicitWidth: 200
    implicitHeight: grid.implicitHeight
    Grid {
        id: grid
        spacing: Theme.spacing / 2
        // All in one row, else four and three.
        columns: choices.width >= 7 * Theme.px(52) + 6 * spacing ? 7 : 4
        readonly property real cell: Math.min(Theme.px(80), Math.floor((choices.width - (columns - 1) * spacing) / columns))
        Repeater {
            model: [{ min: 10, name: qsTr("10 min") }, { min: 30, name: qsTr("30 min") }, { min: 60, name: qsTr("1 h") },
                    { min: 120, name: qsTr("2 h") }, { min: 360, name: qsTr("6 h") }, { min: 720, name: qsTr("12 h") },
                    { min: 1440, name: qsTr("24 h") }]
            delegate: AppButton {
                required property var modelData
                objectName: "alertMute_" + modelData.min
                Accessible.name: qsTr("Mute all alerts for %1").arg(modelData.name)
                text: modelData.name
                focusPolicy: Qt.NoFocus
                width: grid.cell
                onClicked: { Engine.muteAlerts(modelData.min); choices.chosen() }
            }
        }
    }
}
