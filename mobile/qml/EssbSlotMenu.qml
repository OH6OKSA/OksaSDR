import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 450: an eSSB recording's rename, its settings back on the tab,
// and clear (the Recordings box's press and hold).
Popup {
    id: essbMenu
    property int slotIndex: 0
    property string slotLetter: "A"
    property string slotName: ""
    property int slotSeconds: 0
    function openFor(slot) {
        slotIndex = slot.index
        slotLetter = slot.letter
        slotName = slot.name
        slotSeconds = slot.seconds
        nameField.text = slot.name
        open()
    }
    anchors.centerIn: Overlay.overlay
    // No wider than the window (as the voice keyer's slot menu, 395).
    width: Math.min(implicitWidth, Theme.windowWidth - 2 * Theme.spacing)
    modal: true
    margins: Theme.spacing
    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
    contentItem: PanelContent {
        // The length here too: a named slot shows its name instead.
        title: (essbMenu.slotName.length > 0 ? qsTr("%1  %2").arg(essbMenu.slotLetter).arg(essbMenu.slotName) : essbMenu.slotLetter)
               + qsTr(" · %1 s").arg(essbMenu.slotSeconds)
        panel: essbMenu
        rowSpacing: Theme.spacing / 2
        Label {
            Layout.preferredWidth: Math.min(320, Theme.windowWidth - 2 * Theme.spacing - 2 * essbMenu.padding)
            wrapMode: Text.Wrap
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            text: qsTr("What the eSSB chain sent, kept on this device with the settings it was made with. "
                       + "Recording and listening do not transmit.")
        }
        RowLayout {
            AppTextField {
                id: nameField
                objectName: "essbSlotName"
                Accessible.name: qsTr("Recording name")
                Layout.fillWidth: true
                placeholderText: qsTr("Name")
                maximumLength: 24
                onAccepted: { Engine.essbRename(essbMenu.slotIndex, text); essbMenu.close() }
            }
            AppButton {
                objectName: "essbSlotRename"
                text: qsTr("Rename")
                onClicked: { Engine.essbRename(essbMenu.slotIndex, nameField.text); essbMenu.close() }
            }
        }
        // Roadmap 489 (Joe Word N9VX): kept under its name in Saved
        // recordings (the Saved button), apart from A-D.
        AppButton {
            objectName: "essbSlotSave"
            Layout.fillWidth: true
            text: qsTr("Save to Saved recordings")
            Accessible.name: qsTr("Save recording %1 to Saved recordings").arg(essbMenu.slotLetter)
            onClicked: { Engine.essbSave(essbMenu.slotIndex); essbMenu.close() }
        }
        AppButton {
            objectName: "essbSlotUseSettings"
            Layout.fillWidth: true
            text: qsTr("Use these settings")
            Accessible.name: qsTr("Set the eSSB chain as it was for recording %1").arg(essbMenu.slotLetter)
            onClicked: { Engine.essbUseSettings(essbMenu.slotIndex); essbMenu.close() }
        }
        AppButton {
            objectName: "essbSlotClear"
            Layout.fillWidth: true
            text: qsTr("Clear")
            Accessible.name: qsTr("Clear recording %1").arg(essbMenu.slotLetter)
            onClicked: { Engine.essbClear(essbMenu.slotIndex); essbMenu.close() }
        }
    }
}
