import QtQuick
import QtQuick.Controls
import AetherMobile

// Roadmap 470 C (the user chose A and C, 2026-12-22): the Chain… view's
// tag on a tab's first row with room: "IN THE RADIO" (amber) on the TX tab,
// "THIS DEVICE" (blue) on eSSB, in the same words and colours as the view.
Rectangle {
    id: tag
    property string text: ""
    property color tint: Theme.warning
    color: tint
    radius: 3
    implicitWidth: tagText.implicitWidth + 10
    implicitHeight: tagText.implicitHeight + 2
    Accessible.role: Accessible.StaticText
    Accessible.name: text
    Label {
        id: tagText
        anchors.centerIn: parent
        text: tag.text
        color: "#10161c"
        font.bold: true
        font.pixelSize: Math.round(Theme.buttonFont * 0.8)
    }
}
