import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A voice keyer slot's record, listen, rename and clear (roadmap 139: the
// TX tab's and the Macros panel's press and hold open the same).
Popup {
    id: dvkMenu
    property int slotId: 1
    property string slotName: ""
    function openFor(slot) {
        slotId = slot.id
        slotName = slot.name
        nameField.text = slot.name
        open()
    }
    anchors.centerIn: Overlay.overlay
    // No wider than the window (roadmap 395: on a 343 pt phone at 115 %
    // text the popup ran past the right edge, Rename cut to "Renar").
    width: Math.min(implicitWidth, Theme.windowWidth - 2 * Theme.spacing)
    modal: true
    margins: Theme.spacing
    // Above the window's unsafe bottom (Android's navigation bar or a
    // OnePlus taskbar; the home indicator), as the pages keep: a tall
    // panel scrolls instead of going under it.
    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
    contentItem: PanelContent {
        title: qsTr("F%1  %2").arg(dvkMenu.slotId).arg(dvkMenu.slotName)
        panel: dvkMenu
        rowSpacing: Theme.spacing / 2
        Label {
            // Its width set from the window, not the popup's (that would
            // loop), so its wrapped height counts in the popup's.
            Layout.preferredWidth: Math.min(320, Theme.windowWidth - 2 * Theme.spacing - 2 * dvkMenu.padding)
            wrapMode: Text.Wrap
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            text: Engine.dvkOnRadio
                  ? qsTr("Record speaks into this device's microphone; the radio keeps up to 10 s. "
                         + "Recording and listening do not transmit.")
                  : qsTr("Record speaks into this device's microphone; this device keeps up to 30 s "
                         + "(the radio's own voice keyer needs SmartSDR+). Recording and listening do not transmit.")
        }
        // While recording, the seconds left in the Record button itself
        // (roadmap 393, Ian Gilchrist VK1HF: "I just ran out of time
        // recording my CQ"): 30 s on this device, the radio's 10 s.
        Timer {
            id: recClock
            property real startedAt: 0
            property int left: 0
            readonly property int maxSeconds: Engine.dvkOnRadio ? 10 : 30
            interval: 250
            repeat: true
            triggeredOnStart: true
            running: Engine.dvkState === "recording" && dvkMenu.visible
            onRunningChanged: if (!running) startedAt = 0
            onTriggered: {
                if (startedAt === 0) startedAt = Date.now()
                left = Math.max(0, Math.ceil(maxSeconds - (Date.now() - startedAt) / 1000))
            }
        }
        RowLayout {
            AppButton {
                objectName: "dvkRecord"
                text: Engine.dvkState === "recording" ? qsTr("Stop · %1 s").arg(recClock.left) : qsTr("Record")
                Accessible.name: Engine.dvkState === "recording" ? qsTr("Stop recording, %1 seconds left").arg(recClock.left) : qsTr("Record")
                Layout.fillWidth: true
                onClicked: Engine.dvkRecord(dvkMenu.slotId)
            }
            AppButton {
                // The radio's slot, or the app's own clip once recorded.
                readonly property var slot: Engine.dvkSlots[dvkMenu.slotId - 1]
                visible: Engine.dvkOnRadio || (!!slot && slot.seconds > 0)
                enabled: Engine.dvkState === "idle" || Engine.dvkState === "preview"
                text: Engine.dvkState === "preview" ? qsTr("Stop") : qsTr("Listen")
                Layout.fillWidth: true
                onClicked: Engine.dvkPreview(dvkMenu.slotId)
            }
        }
        RowLayout {
            AppTextField {
                id: nameField
                Accessible.name: qsTr("Voice keyer slot name")
                Layout.fillWidth: true
                placeholderText: qsTr("Name")
            }
            AppButton {
                text: qsTr("Rename")
                onClicked: Engine.dvkRename(dvkMenu.slotId, nameField.text)
            }
        }
        AppButton {
            text: qsTr("Clear")
            leftPadding: 16
            rightPadding: 16
            onClicked: Engine.dvkClear(dvkMenu.slotId)
        }
    }
}
