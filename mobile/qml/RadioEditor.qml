import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A radio of the start page's lists, opened from its ✎: the user's name for
// it, its address on the keypad (one saved by address), its station buttons
// (roadmap 413) and removing it, asked again on the button. A SmartLink
// favourite has no address here: its account gives it.
Dialog {
    id: editor
    objectName: "radioEditor"
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Radio"))
    property int index: -1
    property bool favourite: false
    property string address: ""
    property string radioName: ""
    // Its station buttons' key: the address it had when it was opened, moved
    // to the new one by the engine as the change is saved.
    property string station: ""
    property bool removing: false
    signal addressTapped()

    function edit(i, radio) {
        index = i
        favourite = false
        address = radio.address || ""
        station = Engine.savedStationKey(address)
        radioName = radio.radio || ""
        nameField.text = radio.name || ""
        removing = false
        open()
    }
    function editFavourite(i, radio) {
        index = i
        favourite = true
        address = ""
        station = "smartlink:" + radio.serial
        radioName = radio.name || ""
        nameField.text = radio.alias || ""
        removing = false
        open()
    }
    function save() {
        if (favourite) {
            Engine.renameSmartLinkFavourite(index, nameField.text)
            close()
        } else if (Engine.editSavedRadio(index, address, nameField.text)) {
            close()
        }
    }

    parent: Overlay.overlay
    modal: true
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(420, parent.width - 24)
    height: Math.min(implicitHeight, parent.height - 24)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
    Timer { id: removeTimer; interval: 3000; onTriggered: editor.removing = false }

    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label { text: qsTr("Radio"); Accessible.role: Accessible.Heading; color: Theme.text; font.pixelSize: Theme.px(20); font.bold: true }
        // The fields scroll where the window is lower than they are (a phone
        // on its side); the buttons under them stay.
        PageScroll {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: fields.implicitHeight
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                id: fields
                width: parent.width
                spacing: Theme.spacing
                Label { text: qsTr("Name"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                AppTextField {
                    id: nameField
                    objectName: "radioEditorName"
                    Accessible.name: qsTr("Name for this radio")
                    Layout.fillWidth: true
                    font.pixelSize: Theme.px(18)
                    placeholderText: editor.radioName.length > 0 ? editor.radioName : qsTr("e.g. Mike's FLEX")
                    inputMethodHints: Qt.ImhNoPredictiveText
                    maximumLength: editor.favourite ? 24 : 40
                }
                Label { visible: !editor.favourite; text: qsTr("IP address or host name"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                AppButton {
                    objectName: "radioEditorAddress"
                    visible: !editor.favourite
                    text: editor.address
                    font.pixelSize: Theme.px(18)
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: editor.addressTapped()
                }
                StationButtonsEditor {
                    Layout.fillWidth: true
                    radio: editor.station
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            AppButton {
                objectName: "radioEditorRemove"
                text: editor.removing ? qsTr("Remove it?") : qsTr("Remove")
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: {
                    if (editor.removing) {
                        if (editor.favourite) Engine.removeSmartLinkFavourite(editor.index)
                        else Engine.removeSavedRadio(editor.index)
                        editor.close()
                    } else {
                        editor.removing = true
                        removeTimer.restart()
                    }
                }
            }
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Cancel")
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: editor.close()
            }
            AppButton {
                objectName: "radioEditorSave"
                text: qsTr("Save")
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: editor.save()
            }
        }
    }
}
