import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import AetherMobile

// Roadmap 557 (Larry Averbeck W9FLA), Windows and Linux: the Controls panel
// in a window of its own, beside the main one or on another screen. As the
// floating panel, only the frame: the page's one ControlsPanel lives in
// `slot` while this shows. Not on the Mac, which runs the iPad app: one
// window there.
Window {
    id: cw
    objectName: "controlsWindow"
    property var freqDialog
    readonly property alias slot: slotItem
    signal dockRequested()
    signal closeRequested()

    title: qsTr("Controls · OksaSDR")
    color: Theme.surface
    flags: Qt.Window
    // Wide enough for the pop-ups the tabs open (440 at most).
    minimumWidth: 470
    minimumHeight: 480

    property bool ready: false
    Component.onCompleted: {
        const g = Engine.controlsWindowRect()
        width = Math.max(minimumWidth, g.w)
        height = Math.max(minimumHeight, g.h)
        if (g.placed) {
            x = g.x
            y = g.y
        }
        visible = true
        ready = true
    }
    function keep() { if (ready && visibility === Window.Windowed) saver.restart() }
    onXChanged: keep()
    onYChanged: keep()
    onWidthChanged: keep()
    onHeightChanged: keep()
    Timer {
        id: saver
        interval: 400
        onTriggered: Engine.setControlsWindowRect(cw.x, cw.y, cw.width, cw.height)
    }
    // Its own close button hides the controls. Never refused: a window that
    // refuses to close also stops the app from quitting. With the main
    // window gone it is the app that ends: open again at the next start.
    onClosing: if (transientParent && transientParent.visible) Qt.callLater(cw.closeRequested)

    // The keyboard works here as on the page: Space PTT, the arrows, the
    // F-keys; a key held when the window loses the keyboard lets go.
    FocusScope {
        id: face
        anchors.fill: parent
        focus: true
        OperateKeys {
            id: windowKeys
            page: face
            freqDialog: cw.freqDialog
        }
        Keys.onPressed: (event) => { if (windowKeys.press(event)) event.accepted = true }
        Keys.onReleased: (event) => { if (windowKeys.release(event)) event.accepted = true }
        onActiveFocusChanged: windowKeys.pageFocusChanged(activeFocus)

        WhatIsThis {}   // the main window's is not over this one
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6
            AppButton {
                objectName: "dockWindow"
                text: qsTr("Dock")
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Dock controls")
                Layout.alignment: Qt.AlignRight
                Layout.preferredHeight: 36
                Layout.preferredWidth: Math.max(90, implicitWidth)
                onClicked: cw.dockRequested()
            }
            Item {
                id: slotItem
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }
    }
}
