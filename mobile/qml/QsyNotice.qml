import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Another station on FreeDV Reporter asks this one to its frequency (roadmap
// 543): FreeDV's own program shows the same. The text comes from the other
// station, so it is shown as plain text and nothing tunes by itself.
Dialog {
    id: notice
    objectName: "qsyNotice"
    // Named on its item: Accessible on a Popup itself is refused.
    Component.onCompleted: contentItem.parent.Accessible.name = title.text
    readonly property var asked: Engine.freedvQsy
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(400, parent ? parent.width - 24 : 400)
    // Another station opens this at any time: PTT, the Space bar and the rest
    // keep working under it, and only its own buttons close it.
    modal: false
    focus: false
    closePolicy: Popup.NoAutoClose
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
    onClosed: Engine.freedvQsyDone(false)
    // Reporting stopped or the connection went: the request went with it.
    onAskedChanged: if (!asked.call && opened) close()

    // Never over a transmission: after it.
    Timer {
        interval: 300
        running: !!notice.asked.call && !Engine.radioTransmitting && !notice.opened
        onTriggered: notice.open()
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            id: title
            Layout.fillWidth: true
            text: notice.asked.call ? qsTr("%1 asks you to %2").arg(notice.asked.call)
                                          .arg(Theme.shortMhz(notice.asked.mhz) + (notice.asked.sideband ? " " + notice.asked.sideband : "")) : ""
            textFormat: Text.PlainText
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(20)
            font.bold: true
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            text: notice.asked.message || qsTr("A request to change frequency, over FreeDV Reporter.")
            textFormat: Text.PlainText
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            AppButton {
                objectName: "qsyNoticeStay"
                text: qsTr("Stay here")
                Layout.fillWidth: true
                onClicked: notice.close()
            }
            AppButton {
                objectName: "qsyNoticeTune"
                text: qsTr("Tune there")
                Layout.fillWidth: true
                onClicked: { Engine.freedvQsyDone(true); notice.close() }
            }
        }
    }
}
