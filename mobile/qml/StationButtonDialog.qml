import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// One station button (roadmap 413): its name and the web address it opens,
// or the other buttons it presses one after another and whether it then
// waits for the radio. MobileEngineStation.cpp has the rules.
Dialog {
    id: dialog
    objectName: "stationDialog"
    property string radio
    // The radio's buttons with an address, for a chain to choose from.
    property var others: []
    property string buttonId: ""
    property bool chain: false
    property var steps: []
    property int pause: 3
    property string error: ""
    property bool removing: false

    function edit(b) {
        buttonId = b ? b.id : ""
        chain = b !== null && !!b.steps
        steps = b && b.steps ? b.steps.filter(s => others.some(o => o.id === s)) : []
        pause = b && b.steps ? b.pause : 3
        waitSwitch.checked = b && b.steps ? !!b.wait : true
        askSwitch.checked = b !== null && !!b.ask
        nameField.text = b ? b.name : ""
        addressField.text = b && !b.steps ? Engine.stationAddress(b.id) : ""
        error = ""
        removing = false
        open()
    }
    function toggleStep(id) {
        steps = steps.indexOf(id) >= 0 ? steps.filter(s => s !== id) : steps.concat([id])
    }
    // What a refused Save told is over once something is changed.
    onStepsChanged: error = ""
    onChainChanged: error = ""
    function save() {
        const v = { name: nameField.text, ask: askSwitch.checked }
        if (chain) {
            v.steps = steps
            v.pause = pause
            v.wait = waitSwitch.checked
        } else {
            v.address = addressField.text
        }
        error = Engine.saveStationButton(radio, buttonId, v)
        if (error.length === 0) close()
    }

    // Named on its item: Accessible on a Popup itself is refused.
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Station button"))
    parent: Overlay.overlay
    modal: true
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(420, parent.width - 24)
    height: Math.min(implicitHeight, parent.height - 24)
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
    Timer { id: removeTimer; interval: 3000; onTriggered: dialog.removing = false }
    onClosed: addressField.text = ""

    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label { text: qsTr("Station button"); Accessible.role: Accessible.Heading; color: Theme.text; font.pixelSize: Theme.px(20); font.bold: true }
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
                    objectName: "stationName"
                    Accessible.name: qsTr("Name of the button")
                    Layout.fillWidth: true
                    font.pixelSize: Theme.px(18)
                    placeholderText: dialog.chain ? qsTr("e.g. Start station") : qsTr("e.g. Radio on")
                    inputMethodHints: Qt.ImhNoPredictiveText
                    maximumLength: 24
                    onTextEdited: dialog.error = ""
                }
                // A chain needs something to press: offered once there is.
                Flow {
                    visible: dialog.chain || dialog.others.some(b => b.id !== dialog.buttonId)
                    Layout.fillWidth: true
                    spacing: Theme.spacing / 2
                    AppButton {
                        objectName: "stationKindAddress"
                        text: qsTr("Opens an address")
                        checked: !dialog.chain
                        leftPadding: 12
                        rightPadding: 12
                        height: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        onClicked: dialog.chain = false
                    }
                    AppButton {
                        objectName: "stationKindChain"
                        text: qsTr("Presses other buttons")
                        checked: dialog.chain
                        leftPadding: 12
                        rightPadding: 12
                        height: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        onClicked: dialog.chain = true
                    }
                }
                Label { visible: !dialog.chain; text: qsTr("Web address"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                LongField {
                    id: addressField
                    objectName: "stationAddress"
                    visible: !dialog.chain
                    Accessible.name: qsTr("Web address the button opens")
                    Layout.fillWidth: true
                    font.pixelSize: Theme.px(18)
                    placeholderText: "https://"
                    inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
                    maximumLength: 1000
                    onTextChanged: dialog.error = ""
                }
                Label {
                    visible: !dialog.chain
                    Layout.fillWidth: true
                    text: qsTr("Opened each time you press the button. https, or http on your own network. It is kept in this device's secure store and goes nowhere else.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    wrapMode: Text.Wrap
                }
                Label { visible: dialog.chain; text: qsTr("Tap them in the order to press"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                Flow {
                    visible: dialog.chain
                    Layout.fillWidth: true
                    spacing: Theme.spacing / 2
                    Repeater {
                        model: dialog.others.filter(b => b.id !== dialog.buttonId)
                        delegate: AppButton {
                            required property int index
                            required property var modelData
                            readonly property int place: dialog.steps.indexOf(modelData.id)
                            objectName: "stationStep" + index
                            text: (place >= 0 ? (place + 1) + "  " : "") + modelData.name
                            checked: place >= 0
                            leftPadding: 12
                            rightPadding: 12
                            height: Theme.touchTarget
                            focusPolicy: Qt.NoFocus
                            onClicked: dialog.toggleStep(modelData.id)
                        }
                    }
                }
                RowLayout {
                    visible: dialog.chain
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Label { text: qsTr("Pause between them"); color: Theme.text; font.pixelSize: Theme.px(16); wrapMode: Text.Wrap; Layout.fillWidth: true }
                    AppButton {
                        objectName: "stationPauseLess"
                        text: "−"
                        Accessible.name: qsTr("Shorter pause")
                        Layout.preferredWidth: Theme.touchTarget
                        Layout.preferredHeight: Theme.touchTarget
                        autoRepeat: true
                        focusPolicy: Qt.NoFocus
                        onClicked: dialog.pause = Math.max(0, dialog.pause - 1)
                    }
                    Label { text: qsTr("%1 s").arg(dialog.pause); color: Theme.text; font.pixelSize: Theme.px(16); horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 40 }
                    AppButton {
                        objectName: "stationPauseMore"
                        text: "+"
                        Accessible.name: qsTr("Longer pause")
                        Layout.preferredWidth: Theme.touchTarget
                        Layout.preferredHeight: Theme.touchTarget
                        autoRepeat: true
                        focusPolicy: Qt.NoFocus
                        onClicked: dialog.pause = Math.min(60, dialog.pause + 1)
                    }
                }
                RowLayout {
                    visible: dialog.chain
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Label { text: qsTr("Then wait for the radio, 5 minutes at most"); color: Theme.text; font.pixelSize: Theme.px(16); wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Switch { id: waitSwitch; objectName: "stationWait"; Accessible.name: qsTr("Then wait for the radio") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Label { text: qsTr("Ask first"); color: Theme.text; font.pixelSize: Theme.px(16); wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Switch { id: askSwitch; objectName: "stationAskFirst"; Accessible.name: qsTr("Ask first") }
                }
            }
        }
        Label {
            objectName: "stationError"
            visible: text.length > 0
            Layout.fillWidth: true
            text: dialog.error
            color: Theme.warning
            font.pixelSize: Theme.px(14)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            AppButton {
                objectName: "stationRemove"
                visible: dialog.buttonId.length > 0
                text: dialog.removing ? qsTr("Remove it?") : qsTr("Remove")
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: {
                    if (dialog.removing) {
                        Engine.removeStationButton(dialog.radio, dialog.buttonId)
                        dialog.close()
                    } else {
                        dialog.removing = true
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
                onClicked: dialog.close()
            }
            AppButton {
                objectName: "stationSave"
                text: qsTr("Save")
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: dialog.save()
            }
        }
    }
}
