import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Android (roadmap 536): the radio was lost while OksaSDR was in the
// background and Android's battery optimization is on for it. Said once the
// app is in front again, never while transmitting and at most once a week
// (MobileEngine::batteryNotice); Setup › App › Battery says the same any time.
// "On some phones": the setting is not always what cut the link, so the text
// does not say it was.
Dialog {
    id: notice
    objectName: "batteryNotice"
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = title.text
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 24 : 400)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
    onClosed: Engine.dismissBatteryNotice()

    Timer {
        interval: 1500
        running: Engine.batteryNotice && !Engine.radioTransmitting && !notice.opened
        onTriggered: notice.open()
    }
    Connections {
        target: Engine
        // Set to Unrestricted meanwhile: nothing left to say.
        function onBatteryNoticeChanged() { if (!Engine.batteryNotice) notice.close() }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            id: title
            Layout.fillWidth: true
            text: qsTr("The radio was lost in the background")
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(20)
            font.bold: true
            wrapMode: Text.Wrap
        }
        Label {
            objectName: "batteryNoticeText"
            Layout.fillWidth: true
            text: qsTr("Android's battery optimization is on for OksaSDR, and on some phones it stops receive in the background. Settings opens OksaSDR's App info: there Battery › Unrestricted (on some phones: Allow background activity).")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            AppButton {
                objectName: "batteryNoticeLater"
                text: qsTr("Not now")
                Layout.fillWidth: true
                onClicked: notice.close()
            }
            AppButton {
                objectName: "batteryNoticeOpen"
                text: qsTr("Settings")
                Layout.fillWidth: true
                onClicked: { Engine.openBatterySettings(); notice.close() }
            }
        }
    }
}
