import QtQuick
import QtQuick.Layouts
import AetherMobile

// What the colours of something mean, each on a button in that colour; a tap
// opens the chooser (every colour with a meaning is the operator's to change,
// Default takes it back). entries: [{ k: its key in Engine.uiColours,
// n: what it means, c: the colour now }].
RowLayout {
    id: legend
    property var entries: []
    Layout.fillWidth: true
    spacing: 8
    Repeater {
        model: legend.entries
        AppButton {
            id: one
            required property var modelData
            objectName: "colour_" + modelData.k
            text: modelData.n
            Accessible.name: qsTr("%1 colour: %2").arg(modelData.n).arg(String(modelData.c))
            Accessible.description: qsTr("Opens the colours")
            font.pixelSize: Theme.px(13)
            leftPadding: 12
            rightPadding: 12
            Layout.preferredHeight: Math.max(34, implicitContentHeight + 12)
            Layout.fillWidth: true
            Layout.maximumWidth: Math.ceil(implicitWidth)
            contentItem: Text {
                text: one.text
                font: one.font
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 9
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: Theme.text
            }
            background: Rectangle {
                radius: Theme.radius
                color: Qt.alpha(one.modelData.c, one.down ? 0.5 : 0.3)
                border.color: one.modelData.c
                border.width: 1
            }
            focusPolicy: Qt.NoFocus
            onClicked: chooser.openFor(modelData.k, modelData.n)
        }
    }
    Item { Layout.fillWidth: true }
    ColourPalette { id: chooser }
}
