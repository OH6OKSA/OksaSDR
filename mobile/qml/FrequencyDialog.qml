import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Direct frequency entry: "14.074" and "14074" both tune 14.074 MHz, and on
// a transverter band "439.000" (or "439") tunes 439 MHz (Engine.
// frequencyFromEntry reads it against where the radio can tune).
Dialog {
    id: dialog
    objectName: "frequencyDialog"
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Frequency entry"))
    modal: true
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 24)
    // Fits the window (iPhone landscape too): the keys shrink to fit.
    contentHeight: column.implicitHeight
    height: Math.min(contentHeight + 2 * padding, parent.height - 16)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
    // No title bar or standard buttons: they overlapped the entry and keys.
    // Cancel sits next to Tune instead.
    readonly property int keyHeight: Math.max(36, Math.min(64, (parent.height - 16 - 2 * padding - 60 - 5 * Theme.spacing) / 5))

    property string entry: ""

    function digit(d) {
        if (entry.length < 12) entry += d
    }
    function commit() {
        const mhz = Engine.frequencyFromEntry(entry)
        // A typed frequency puts the filter in the middle of the view.
        if (mhz > 0) {
            Engine.tuneToCentred(mhz)
        }
        dialog.close()
    }

    onAboutToShow: entry = ""
    // Typed digits work too on a hardware keyboard.
    onOpened: keyCatcher.forceActiveFocus()

    Item {
        id: keyCatcher
        // The operate page leaves the keyboard focus here (see OperatePage).
        readonly property bool keepsKeyboard: true
        Keys.onPressed: (event) => {
            if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
                dialog.digit(event.text)
            } else if (event.key === Qt.Key_Period || event.key === Qt.Key_Comma) {
                if (dialog.entry.indexOf(".") < 0) dialog.digit(".")
            } else if (event.key === Qt.Key_Backspace) {
                dialog.entry = dialog.entry.slice(0, -1)
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                dialog.commit()
            } else {
                return
            }
            event.accepted = true
        }
    }

    ColumnLayout {
        id: column
        width: dialog.availableWidth
        spacing: Theme.spacing

        // The entry, or the current frequency as a hint until typing starts.
        Label {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            verticalAlignment: Text.AlignVCenter
            text: dialog.entry.length > 0 ? dialog.entry
                                          : Engine.frequencyMhz.toFixed(6) + "  MHz"
            color: dialog.entry.length > 0 ? Theme.text : Theme.textDim
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 20
            font.pixelSize: Theme.px(40)
            font.family: "monospace"
            horizontalAlignment: Text.AlignRight
        }

        // Nothing to tune without a slice (the radio refused one): say so.
        Label {
            Layout.fillWidth: true
            visible: Engine.connectionState === "connected" && Engine.slices.length === 0
            text: qsTr("No slice: the radio has not given this app one, so it cannot tune. "
                       + "Its slices may all be in use by other programs.")
            color: Theme.warning
            wrapMode: Text.Wrap
        }

        GridLayout {
            columns: 3
            Layout.fillWidth: true
            Repeater {
                // Phone order (1 2 3 on top), as the devices' own number pads.
                model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "⌫"]
                delegate: AppButton {
                    required property string modelData
                    text: modelData === "⌫" ? "" : modelData
                    // The delete key draws its arrow and has no text: without
                    // a name a screen reader skips it.
                    Accessible.name: modelData === "⌫" ? qsTr("Delete") : modelData === "." ? qsTr("Point") : modelData
                    font.pixelSize: Theme.px(26)
                    Layout.fillWidth: true
                    Layout.preferredHeight: dialog.keyHeight
                    BackspaceIcon {
                        anchors.centerIn: parent
                        visible: parent.modelData === "⌫"
                    }
                    onClicked: {
                        if (modelData === "⌫") {
                            dialog.entry = dialog.entry.slice(0, -1)
                        } else if (modelData !== "." || dialog.entry.indexOf(".") < 0) {
                            dialog.digit(modelData)
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            AppButton {
                Layout.fillWidth: true
                Layout.preferredHeight: dialog.keyHeight
                text: qsTr("Cancel")
                font.pixelSize: Theme.px(20)
                onClicked: dialog.close()
            }
            AppButton {
                Layout.fillWidth: true
                Layout.preferredHeight: dialog.keyHeight
                text: qsTr("Tune")
                font.pixelSize: Theme.px(24)
                enabled: dialog.entry.length > 0 && Engine.slices.length > 0
                onClicked: dialog.commit()
            }
        }
    }
}
