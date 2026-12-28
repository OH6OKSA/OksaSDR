import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A logged contact edited or deleted (roadmap 78, Christoph Steinert
// DM5HF): the app's own log and the shared ADIF file (123); the online
// logbooks it went to are named, as an edit here does not change them.
Dialog {
    id: qsoEdit
    objectName: "logEditDialog"
    // Roadmap 421: its own file, so the Log tab and the Connect page's
    // Logbook (no radio) open the same contact.
    component EditLabel: Label { color: Theme.textDim; font.pixelSize: Theme.px(14) }
    component EditField: AppTextField {
        Layout.fillWidth: true
        font.pixelSize: Theme.px(15)
        inputMethodHints: Qt.ImhNoPredictiveText
    }
    // The keyboard back to the page when it closes (Space is PTT again on an iPad).
    function dropKeyboard() {
        const f = qsoEdit.parent ? qsoEdit.parent.Window.activeFocusItem : null
        if (f && f.cursorPosition !== undefined) f.focus = false
    }
    // Opened by Edit: the screen reader goes in (not modal).
    property bool screenReaderFollows: true
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Edit the contact"))
    property var record: ({})
    property bool confirmDelete: false
    function ask(r) {
        record = r
        confirmDelete = false
        editCall.text = r.CALL || ""
        const d = r.QSO_DATE || ""
        editDate.text = d.length === 8 ? d.slice(0, 4) + "-" + d.slice(4, 6) + "-" + d.slice(6, 8) : d
        const t = r.TIME_ON || ""
        editTime.text = t.length >= 4 ? t.slice(0, 2) + ":" + t.slice(2, 4) : t
        editFreq.text = r.FREQ ? Number(r.FREQ).toFixed(4) : ""
        editMode.text = r.SUBMODE || r.MODE || ""
        editSent.text = r.RST_SENT || ""
        editRcvd.text = r.RST_RCVD || ""
        editName.text = r.NAME || ""
        editComment.text = r.COMMENT || ""
        editTheir.text = r.SIG_INFO || ""
        editMine.text = r.MY_SIG_INFO || ""
        open()
    }
    onClosed: dropKeyboard()
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(480, parent ? parent.width - 24 : 440)
    height: Math.min(implicitHeight, parent ? parent.height - 24 : implicitHeight)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
    contentItem: Flickable {
        implicitHeight: editColumn.implicitHeight
        contentHeight: editColumn.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: editColumn
            width: parent.width
            spacing: Theme.spacing
            // Roadmap 332: Send again on the title's row, while a logging
            // program is set (the WSJT-X UDP one or Logger32).
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Edit the contact")
                    Accessible.role: Accessible.Heading
                    color: Theme.text
                    font.pixelSize: Theme.px(18)
                    font.bold: true
                }
                AppButton {
                    objectName: "logEditSendAgain"
                    visible: (Engine.loggerUdp.host || "") !== "" || (Engine.logger32.host || "") !== ""
                    text: qsTr("Send again")
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.resendQso(qsoEdit.record)
                }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: Theme.spacing
                rowSpacing: 4
                EditLabel { text: qsTr("Call") }
                EditField { id: editCall; objectName: "logEditCall"; Accessible.name: qsTr("Callsign"); font.family: "monospace"; font.capitalization: Font.AllUppercase; inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
                EditLabel { text: qsTr("Date (UTC)") }
                EditField { id: editDate; objectName: "logEditDate"; Accessible.name: qsTr("Date"); placeholderText: "YYYY-MM-DD"; inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText }
                EditLabel { text: qsTr("Time (UTC)") }
                EditField { id: editTime; objectName: "logEditTime"; Accessible.name: qsTr("Time"); placeholderText: "HH:MM"; inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText }
                EditLabel { text: qsTr("MHz") }
                EditField { id: editFreq; objectName: "logEditFreq"; Accessible.name: qsTr("Frequency in MHz"); inputMethodHints: Qt.ImhFormattedNumbersOnly }
                EditLabel { text: qsTr("Mode") }
                EditField { id: editMode; objectName: "logEditMode"; Accessible.name: qsTr("Mode"); inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
                EditLabel { text: qsTr("Sent / Rcvd") }
                RowLayout {
                    Layout.fillWidth: true
                    EditField { id: editSent; objectName: "logEditSent"; Accessible.name: qsTr("Report sent") }
                    EditField { id: editRcvd; objectName: "logEditRcvd"; Accessible.name: qsTr("Report received") }
                }
                EditLabel { text: qsTr("Name") }
                EditField { id: editName; objectName: "logEditName"; Accessible.name: qsTr("Name") }
                EditLabel { text: qsTr("Comment") }
                LongField { id: editComment; Layout.fillWidth: true; font.pixelSize: Theme.px(15); inputMethodHints: Qt.ImhNoPredictiveText; objectName: "logEditComment"; Accessible.name: qsTr("Comment") }
                EditLabel { text: qsTr("Their park") }
                EditField { id: editTheir; objectName: "logEditTheirPark"; Accessible.name: qsTr("Their park reference"); inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
                EditLabel { text: qsTr("My park") }
                EditField { id: editMine; objectName: "logEditMyPark"; Accessible.name: qsTr("My park reference"); inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText }
            }
            // The shared ADIF file follows an edit or a deletion (123).
            Label {
                Layout.fillWidth: true
                visible: !!Engine.sharedAdif.set
                text: qsTr("The shared ADIF file %1 follows: the contact is changed or deleted there too.").arg(Engine.sharedAdif.name || "")
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                readonly property var books: Engine.qsoLogbooks()
                visible: books.length > 0
                text: qsTr("Changes this device's log only; not %1, where it may have gone already.").arg(books.join(", "))
                color: Theme.warning
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "logEditDelete"
                    text: qsoEdit.confirmDelete ? qsTr("Delete it") : qsTr("Delete")
                    checked: qsoEdit.confirmDelete
                    Layout.fillWidth: true
                    onClicked: {
                        if (!qsoEdit.confirmDelete) {
                            qsoEdit.confirmDelete = true
                            return
                        }
                        if (Engine.deleteQso(qsoEdit.record)) qsoEdit.close()
                    }
                }
                AppButton { objectName: "logEditCancel"; text: qsTr("Cancel"); Layout.fillWidth: true; onClicked: qsoEdit.close() }
                AppButton {
                    objectName: "logEditSave"
                    text: qsTr("Save")
                    checked: true
                    primary: true
                    Layout.fillWidth: true
                    onClicked: {
                        const ok = Engine.editQso(qsoEdit.record, {
                            call: editCall.text, date: editDate.text, time: editTime.text, freq: editFreq.text,
                            mode: editMode.text, rstSent: editSent.text, rstRcvd: editRcvd.text, name: editName.text,
                            comment: editComment.text, sigInfo: editTheir.text, mySigInfo: editMine.text
                        })
                        if (ok) qsoEdit.close()
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                visible: qsoEdit.confirmDelete
                text: qsTr("Tap Delete it to remove the contact from this device's log for good.")
                color: Theme.warning
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
        }
    }
}
