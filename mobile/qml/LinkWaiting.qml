import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 559: a link (oksasdr://tune?...) was opened with no radio
// connected: what it asks for, on the start page, until a radio is chosen
// (then it is tuned) or 15 minutes have gone.
RowLayout {
    id: lw
    objectName: "linkWaiting"
    readonly property string wish: Engine.linkWaitingText
    visible: wish.length > 0
    spacing: 12
    Label {
        objectName: "linkWaitingText"
        Layout.fillWidth: true
        text: (Engine.connectionState === "connecting" ? qsTr("From a link: %1. Tuned after the connection.")
                                                       : qsTr("From a link: %1. Choose the radio.")).arg(lw.wish)
        textFormat: Text.PlainText
        color: Theme.accent
        font.pixelSize: Theme.px(17)
        wrapMode: Text.Wrap
    }
    AppButton {
        objectName: "linkWaitingCancel"
        text: "✕"
        Accessible.name: qsTr("Forget the link")
        focusPolicy: Qt.NoFocus
        Layout.preferredWidth: Theme.touchTarget
        onClicked: Engine.cancelLink()
    }
}
