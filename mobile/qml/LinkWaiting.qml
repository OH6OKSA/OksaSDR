import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 559: a link (oksasdr://tune?...) was opened, or an alert's Tune
// pressed, with no radio connected: what it asks for, on the start page,
// while a radio is connected to, or until one is chosen or 15 minutes have
// gone. The radio used last is one press away (the user, 2026-12-28).
GridLayout {
    id: lw
    objectName: "linkWaiting"
    readonly property string wish: Engine.linkWaitingText
    readonly property bool connecting: Engine.connectionState === "connecting" || Engine.startConnectWaiting.length > 0
    readonly property bool offered: !connecting && Engine.lastRadioName.length > 0
    // The radio's button beside the text where there is room for both.
    readonly property bool wide: width >= Theme.px(620)
    visible: wish.length > 0
    columns: wide ? 3 : 2
    columnSpacing: 12
    rowSpacing: Theme.spacing / 2
    Label {
        objectName: "linkWaitingText"
        Layout.fillWidth: true
        text: (lw.connecting ? qsTr("Will tune to %1 after the connection.")
                             : qsTr("Will tune to %1. Choose the radio.")).arg(lw.wish)
        textFormat: Text.PlainText
        color: Theme.accent
        font.pixelSize: Theme.px(17)
        wrapMode: Text.Wrap
    }
    AppButton {
        objectName: "linkWaitingLast"
        visible: lw.offered
        text: qsTr("Last used: %1").arg(Engine.lastRadioName)
        Accessible.name: qsTr("Connect to the radio used last, %1").arg(Engine.lastRadioName)
        focusPolicy: Qt.NoFocus
        Layout.row: lw.wide ? 0 : 1
        Layout.column: lw.wide ? 1 : 0
        Layout.columnSpan: lw.wide ? 1 : 2
        Layout.maximumWidth: lw.wide ? lw.width / 2 : lw.width
        Layout.preferredWidth: implicitContentWidth + 24
        onClicked: Engine.connectLinkToLastRadio()
    }
    AppButton {
        objectName: "linkWaitingCancel"
        text: "✕"
        Accessible.name: qsTr("Forget the link")
        focusPolicy: Qt.NoFocus
        Layout.row: 0
        Layout.column: lw.wide ? 2 : 1
        Layout.preferredWidth: Theme.touchTarget
        onClicked: Engine.forgetLink()
    }
}
