import QtQuick
import AetherMobile

// Whose display this is, with two radios (roadmap 413 a): "Cabin · FLEX-6700"
// at the spectrum's top left corner; outlined where the page is that radio's.
Rectangle {
    id: tag
    property bool active: false
    objectName: "radioNameTag"
    visible: !!Engine.other && Engine.radioLabel.length > 0
    width: Math.min(name.implicitWidth + 16, parent ? parent.width * 0.4 : 240)
    height: name.implicitHeight + 8
    radius: 5
    color: Theme.dark.surfaceRaised
    opacity: 0.92
    border.width: tag.active ? 1 : 0
    border.color: Theme.dark.accent
    Text {
        id: name
        anchors.centerIn: parent
        width: Math.min(implicitWidth, tag.width - 16)
        elide: Text.ElideRight
        text: Engine.radioModelText.length > 0 && Engine.radioModelText !== Engine.radioLabel
              ? Engine.radioLabel + " · " + Engine.radioModelText : Engine.radioLabel
        color: tag.active ? Theme.dark.text : Theme.dark.textDim
        font.pixelSize: Math.round(Theme.buttonFont * 0.9)
        font.bold: true
    }
}
