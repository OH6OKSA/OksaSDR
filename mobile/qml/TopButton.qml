import QtQuick
import QtQuick.Controls
import AetherMobile

// The top row's buttons: a ToolButton's size in the app's button colours
// (the Basic style's light grey looked disabled next to the dark buttons).
ToolButton {
    id: control
    focusPolicy: Qt.NoFocus
    // Opens another view, so it works while asking what the controls do too.
    property bool opensView: false
    contentItem: Text {
        text: control.text
        font: control.font
        color: Theme.buttonText
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        opacity: control.enabled ? 1.0 : 0.4
    }
    background: Rectangle {
        implicitWidth: 40
        implicitHeight: 40
        radius: 4
        color: control.down ? Theme.buttonFaceDown : control.checked ? Theme.buttonFaceOn : Theme.buttonFace
        RealLight { pic: (Theme.rim ? "rim" : "key") + (control.down ? "-down" : "-up"); pad: Theme.rim ? 8 : 6; edge: Theme.rim ? 44 : 40 }
    }
}
