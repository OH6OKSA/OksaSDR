import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 244 (Christoph Steinert DM5HF: one log per activation): a new
// log, asked first, from the Log tab's New log… and when a shared ADIF file
// is chosen in Setup › Logging. The log in use is filed away under Setup ›
// Logging › Logs (kept, shared or opened again from there, and counted as
// worked before); the name is offered as the own park and the day.
Dialog {
    id: newLog
    objectName: "logNewDialog"
    // A shared ADIF file just chosen: its name offered, its QSOs the new
    // log's ("" from the Log tab).
    property url fileUrl: ""
    property string fileName: ""
    readonly property bool fromFile: fileName !== ""
    // Named on its item: Accessible on a Popup itself is refused.
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => heading.text)
    function ask() {
        nameField.text = fromFile ? fileName.replace(/\.[^.]*$/, "") : Engine.newLogName()
        open()
    }
    function askForFile(url, name) {
        fileUrl = url
        fileName = name
        ask()
    }
    onClosed: {
        const f = newLog.parent ? newLog.parent.Window.activeFocusItem : null
        if (f && f.cursorPosition !== undefined) f.focus = false
        fileUrl = ""
        fileName = ""
    }
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 24 : 400)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            id: heading
            Layout.fillWidth: true
            text: newLog.fromFile ? qsTr("Start a new log with this file?") : qsTr("Start a new log?")
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(18)
            font.bold: true
            wrapMode: Text.Wrap
        }
        Label {
            objectName: "logNewInfo"
            Layout.fillWidth: true
            readonly property string current: Engine.qsoLogName !== "" ? Engine.qsoLogName : qsTr("this device's log")
            text: (newLog.fromFile
                   ? qsTr("The Log tab then shows this file's QSOs and the ones you log from now on.")
                   : qsTr("The Log tab starts from 0 contacts."))
                  + " "
                  + (Engine.qsoCount > 0
                     ? qsTr("The log so far (%1, %n contact(s)) is kept: Setup › Logging › Logs lists it to share as ADIF or to open again, and worked before still counts it.", "", Engine.qsoCount).arg(current)
                     : qsTr("The log so far has no contacts; it only takes the new name."))
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Name"); color: Theme.textDim; font.pixelSize: Theme.px(14) }
            AppTextField {
                id: nameField
                Keys.onPressed: (event) => { if (Engine.operateKey(event.key, event.modifiers, event.isAutoRepeat)) event.accepted = true }
                objectName: "logNewName"
                Accessible.name: qsTr("New log's name")
                Layout.fillWidth: true
                maximumLength: 60
                font.pixelSize: Theme.px(15)
                inputMethodHints: Qt.ImhNoPredictiveText
                // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
                EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                onAccepted: startButton.clicked()
            }
        }
        Label {
            objectName: "logNewSharedHint"
            Layout.fillWidth: true
            visible: !newLog.fromFile && Engine.sharedAdif.set === true
            text: qsTr("The shared ADIF file stays as it is: for a new file too, choose one in Setup › Logging, and the app asks then whether to start a new log with it.")
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            AppButton {
                objectName: "logNewCancel"
                text: newLog.fromFile ? qsTr("Keep the log") : qsTr("Cancel")
                Layout.fillWidth: true
                onClicked: newLog.close()
            }
            AppButton {
                id: startButton
                objectName: "logNewStart"
                text: qsTr("New log")
                checked: true
                primary: true
                Layout.fillWidth: true
                onClicked: {
                    const name = nameField.text
                    const url = newLog.fileUrl
                    newLog.close()
                    Engine.startNewLog(name, url)
                }
            }
        }
    }
}
