import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The chooser of a colour that has a meaning (as Setup › FTx's decode
// colours): sixteen colours and the way back to the default. The choice is
// kept by its key in Engine.uiColours.
Popup {
    id: chooser
    property string key: ""
    property string name: ""
    function openFor(k, n) { key = k; name = n; open() }
    function choose(c) { Engine.setUiColour(key, c); close() }
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2
        Label {
            text: chooser.name
            color: Theme.text
            font.pixelSize: Theme.px(15)
            font.bold: true
            Layout.maximumWidth: 4 * 52 + 3 * 6
            wrapMode: Text.Wrap
        }
        GridLayout {
            columns: 4
            columnSpacing: 6
            rowSpacing: 6
            Repeater {
                model: ["#ff6666", "#ff0063", "#ff99c2", "#ff9933", "#ffbf00", "#ffe499", "#ffff00", "#66ff66",
                        "#2e9d6a", "#00ffff", "#99ffff", "#4d9fff", "#b9a6ff", "#ff00ff", "#ffaaff", "#c0c4ca"]
                delegate: AppButton {
                    required property string modelData
                    objectName: "uiColour_" + modelData.slice(1)
                    Accessible.name: modelData
                    Layout.preferredWidth: 52
                    Layout.preferredHeight: 40
                    background: Rectangle { radius: 4; color: modelData; border.color: Theme.textDim; border.width: 1 }
                    focusPolicy: Qt.NoFocus
                    onClicked: chooser.choose(modelData)
                }
            }
        }
        AppButton {
            objectName: "uiColourDefault"
            text: qsTr("Default")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: chooser.choose("")
        }
    }
}
