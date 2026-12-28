import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The radio takes one station at a time (multiFLEX off, or a one-client
// licence over SmartLink) and another is on it: the connect waits, as
// the desktop's Connected stations dialog asks before going on.
Popup {
    id: conflictDialog
    objectName: "stationConflict"
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => conflictDialog.c.full ? qsTr("All station slots are in use") : qsTr("Another station is on the radio"))
    readonly property var c: Engine.stationConflict
    visible: !!c.open
    modal: true
    closePolicy: Popup.CloseOnEscape
    anchors.centerIn: Overlay.overlay
    width: Math.min(480, Theme.windowWidth - 2 * Theme.spacing)
    margins: Theme.spacing
    // Above the window's unsafe bottom (Android's navigation bar or a
    // OnePlus taskbar; the home indicator), as the pages keep: a tall
    // panel scrolls instead of going under it.
    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
    // Esc, or the popup going away any other way while asked: cancel.
    onClosed: if (Engine.stationConflict.open) Engine.resolveStationConflict(0)
    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            Layout.fillWidth: true
            text: conflictDialog.c.full ? qsTr("All station slots are in use") : qsTr("Another station is on the radio")
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.bold: true
            font.pixelSize: Math.round(Theme.buttonFont * 1.6)
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            text: (conflictDialog.c.full
                   ? qsTr("%1 has no station slot left. These stations are on it:")
                   : conflictDialog.c.wan
                   ? qsTr("%1 takes one station at a time over SmartLink, and this one is on it:")
                   : qsTr("%1 takes one station at a time (multiFLEX is off), and this one is on it:"))
                  .arg(conflictDialog.c.radio || qsTr("The radio"))
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Repeater {
            model: conflictDialog.c.clients || []
            delegate: ColumnLayout {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                Label {
                    Layout.fillWidth: true
                    text: ([modelData.program, modelData.station].filter(t => !!t).join(" — ") || qsTr("A station"))
                          + (modelData.txMhz > 0 ? qsTr(", TX %1 MHz").arg(Number(modelData.txMhz).toFixed(3)) : "")
                    color: Theme.text
                    font.bold: true
                    wrapMode: Text.Wrap
                }
                AppButton {
                    objectName: "stationConflictDisconnect" + index
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    text: qsTr("Disconnect it and connect")
                    // Every row's button reads the same: the name says which.
                    readonly property string who: [modelData.program, modelData.station].filter(t => !!t).join(" — ")
                    Accessible.name: who ? qsTr("Disconnect %1 and connect").arg(who) : text
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.resolveStationConflict(modelData.handle)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: conflictDialog.c.full
                  ? qsTr("Disconnecting ends that station's session on the radio. Several devices of yours tell apart by their names: Radio Setup › Radio › This station's name.")
                  : qsTr("Disconnecting ends that station's session on the radio. To share the radio instead, turn multiFLEX on in SmartSDR's Radio Setup.")
            color: Theme.textDim
            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "stationConflictCancel"
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchTarget
            text: qsTr("Cancel")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.resolveStationConflict(0)
        }
    }
}
