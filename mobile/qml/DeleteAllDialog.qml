import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 422 (Eddie K3CU: he shares the log into his main logger and then
// empties it): every contact deleted at once, asked first with the count,
// Share ADIF offered before it. Opened from the contacts list (Log tab's
// All contacts…, the Connect page's Logbook).
Dialog {
    id: dlg
    objectName: "deleteAllDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 2 * Theme.spacing : 400)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Delete all contacts"))
    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            Layout.fillWidth: true
            text: qsTr("Delete all %n contact(s)?", "", Engine.qsoCount)
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(18)
            font.bold: true
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.fillWidth: true
            text: (Engine.sharedAdif.set === true
                   ? qsTr("This device's log and the shared ADIF file (%1) are emptied, with no undo in the app.").arg(Engine.sharedAdif.name || qsTr("the shared ADIF file"))
                   : qsTr("This device's log is emptied, with no undo in the app."))
                  + " " + qsTr("The online logbooks keep their copies. Share the ADIF first to keep a file of it.")
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing / 2
            AppButton {
                objectName: "deleteAllShare"
                text: qsTr("Share ADIF")
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: Engine.shareQsoLog()
            }
            AppButton {
                objectName: "deleteAllCancel"
                text: qsTr("Cancel")
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: dlg.close()
            }
            AppButton {
                objectName: "deleteAllConfirm"
                text: qsTr("Delete all")
                warn: true
                Layout.fillWidth: true
                enabled: !Engine.qsoLogBusy
                focusPolicy: Qt.NoFocus
                onClicked: if (Engine.deleteAllQsos()) dlg.close()
            }
        }
    }
}
