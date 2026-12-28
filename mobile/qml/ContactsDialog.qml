import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 332 (Christoph Steinert DM5HF): every contact of the log,
// newest first, a search by call; a tap opens it in the edit dialog.
Dialog {
    id: allQsos
    // Roadmap 421: the Connect page opens it as Logbook, no radio needed.
    property string heading: qsTr("All contacts")
    objectName: "logAllDialog"
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => allQsos.heading)
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(640, parent ? parent.width - 24 : 600)
    height: parent ? parent.height - 24 : 600
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
    onClosed: qsoEdit.dropKeyboard()
    // Each time from the whole log, not the last search.
    onAboutToShow: allSearch.text = ""
    contentItem: ColumnLayout {
        spacing: Theme.spacing
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("%1 (%2)").arg(allQsos.heading).arg(Engine.qsoCount)
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(18)
                font.bold: true
            }
            AppButton { objectName: "logAllClose"; text: qsTr("Close"); focusPolicy: Qt.NoFocus; onClicked: allQsos.close() }
        }
        AppTextField {
            id: allSearch
            objectName: "logAllSearch"
            Layout.fillWidth: true
            placeholderText: qsTr("Search call")
            Accessible.name: qsTr("Search call")
            font.pixelSize: Theme.px(16)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
        }
        ListView {
            id: allList
            objectName: "logAllList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            // Again when the log changes (an edit, a delete, a new one).
            model: { Engine.qsoCount; return allQsos.opened ? Engine.allQsos(allSearch.text) : [] }
            ScrollBar.vertical: AppScrollBar { }
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                objectName: "logAllRow" + index
                width: allList.width
                readonly property string d: modelData.QSO_DATE || ""
                readonly property string t: modelData.TIME_ON || ""
                text: (d.length === 8 ? d.slice(0, 4) + "-" + d.slice(4, 6) + "-" + d.slice(6, 8) : d) + "  "
                      + (t.length >= 4 ? t.slice(0, 2) + ":" + t.slice(2, 4) : t) + "  " + modelData.CALL + "  "
                      + (modelData.BAND || "") + " " + (modelData.SUBMODE || modelData.MODE || "")
                font.pixelSize: Theme.px(15)
                Accessible.description: qsTr("Opens the contact to edit or delete")
                onClicked: qsoEdit.ask(Engine.qsoFull(modelData))
            }
        }
        // Roadmap 421 + 422 (Eddie K3CU: he shares the log to his main logger
        // and then empties it): under the list, on the Log tab and from the
        // Connect page alike.
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing / 2
            AppButton {
                objectName: "logAllShare"
                text: qsTr("Share ADIF")
                Layout.fillWidth: true
                enabled: Engine.qsoCount > 0
                focusPolicy: Qt.NoFocus
                onClicked: Engine.shareQsoLog()
            }
            AppButton {
                objectName: "logAllNew"
                text: qsTr("New log…")
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: newLogDialog.ask()
            }
            AppButton {
                objectName: "logAllDeleteAll"
                text: qsTr("Delete all…")
                Layout.fillWidth: true
                enabled: Engine.qsoCount > 0 && !Engine.qsoLogBusy
                focusPolicy: Qt.NoFocus
                onClicked: deleteAll.open()
            }
        }
    }
    QsoEditDialog { id: qsoEdit }
    NewLogDialog { id: newLogDialog }
    DeleteAllDialog { id: deleteAll }
}
