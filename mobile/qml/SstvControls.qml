import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import AetherMobile

// Roadmap 327: SSTV on the Digi tab (Mode › SSTV), after RTTY and PSK: the
// picture as it comes (or one from the gallery), its mode, line and the
// tuning error, the mode to take (Auto or one), the pictures kept, and the
// pictures to send from eight slots, as the voice keyer's.
ColumnLayout {
    id: sstvView
    spacing: Theme.spacing / 2
    readonly property var s: Engine.sstv
    // A kept picture shown instead of the live one ("" the live one).
    property string viewing: ""
    property string viewingFile: ""
    // Seconds sent of the picture going out.
    property int sentSeconds: 0
    Timer {
        interval: 1000
        repeat: true
        running: !!sstvView.s.sending && sstvView.visible
        triggeredOnStart: true
        onTriggered: sstvView.sentSeconds = Math.max(0, Math.round((Date.now() - (sstvView.s.txStartMs || Date.now())) / 1000))
    }
    // The slot being loaded or set up.
    property int slotIndex: 0

    // What is happening, and Decode on / off (the Digi tab's own switch).
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "sstvStatus"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: sstvView.s.sending
                  ? qsTr("Sending %1 · %2 / %3 s").arg(sstvView.s.txModeName || "").arg(sstvView.sentSeconds).arg(sstvView.s.txSeconds || 0)
                  : !Engine.rttyDecoderEnabled ? qsTr("Decoding is off.")
                  : !sstvView.s.active ? qsTr("SSTV is received in USB, LSB, DIGU, DIGL or FM, with FT8 / FT4 and RADE off.")
                  : sstvView.s.receiving
                  ? qsTr("%1 · line %2 / %3 · %4 Hz%5").arg(sstvView.s.modeName).arg(sstvView.s.line || 0).arg(sstvView.s.lines || 0)
                        .arg((sstvView.s.offsetHz > 0 ? "+" : "") + (sstvView.s.offsetHz || 0))
                        .arg(sstvView.s.vis ? "" : qsTr(" · joined late"))
                  : qsTr("Listening for SSTV (%1).").arg(sstvView.s.lock ? sstvView.s.lock : qsTr("any mode"))
            color: sstvView.s.sending ? Theme.transmit : sstvView.s.receiving ? Theme.accent : Theme.textDim
            font.pixelSize: Theme.smallFont
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "sstvModeLock"
            text: sstvView.s.lock ? sstvView.s.lock : qsTr("Auto")
            Accessible.name: qsTr("%1: %2").arg(qsTr("SSTV mode")).arg(text)
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 10
            rightPadding: 10
            onClicked: lockChooser.open()
        }
        AppButton {
            objectName: "sstvDecode"
            text: Engine.rttyDecoderEnabled ? qsTr("Decode on") : qsTr("Decode off")
            checked: Engine.rttyDecoderEnabled
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.rttyDecoderEnabled = !Engine.rttyDecoderEnabled
        }
    }

    // The picture: the one coming in, or a kept one; its own shape, the
    // panel's width.
    Rectangle {
        id: frame
        objectName: "sstvPicture"
        Layout.fillWidth: true
        readonly property real aspect: (sstvView.s.height || 256) / (sstvView.s.width || 320)
        Layout.preferredHeight: Math.round(width * aspect)
        color: "black"
        radius: 2
        Image {
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            cache: false
            smooth: true
            source: sstvView.viewing.length > 0 ? sstvView.viewing
                    : sstvView.s.sending && sstvView.s.txUrl ? sstvView.s.txUrl
                    : "image://sstv/live/" + (sstvView.s.version || 0)
        }
        // The line being drawn.
        Rectangle {
            visible: sstvView.viewing.length === 0 && !!sstvView.s.receiving && (sstvView.s.lines || 0) > 0
            x: 0
            width: parent.width
            height: 2
            y: Math.min(parent.height - 2, parent.height * (sstvView.s.line || 0) / Math.max(1, sstvView.s.lines || 1))
            color: Theme.accent
        }
        Label {
            visible: sstvView.viewing.length === 0 && !sstvView.s.receiving && !sstvView.s.sending && !sstvView.s.lastFile
            anchors.centerIn: parent
            text: qsTr("No picture yet")
            color: Theme.textDim
        }
    }
    // A kept picture: share, delete, or back to the live one; else Stop
    // ends the picture coming in where it is.
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: sstvView.viewing.length > 0 ? sstvView.viewingInfo : qsTr("Kept: %1").arg(Engine.sstvGallery.length)
            color: Theme.textDim
            font.pixelSize: Theme.smallFont
            elide: Text.ElideRight
        }
        AppButton {
            visible: !!sstvView.s.sending
            objectName: "sstvTxStop"
            text: qsTr("Stop")
            Accessible.name: qsTr("Stop sending")
            warn: true
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.sstvTxStop()
        }
        AppButton {
            visible: sstvView.viewing.length === 0 && !!sstvView.s.receiving && !sstvView.s.sending
            objectName: "sstvStop"
            text: qsTr("Stop")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.sstvStop()
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvShare"
            text: qsTr("Share")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.shareSstvPicture(sstvView.viewingFile)
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvDelete"
            text: qsTr("Delete")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: {
                if (Engine.deleteSstvPicture(sstvView.viewingFile)) {
                    sstvView.viewing = ""
                    sstvView.viewingFile = ""
                }
            }
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvLive"
            text: qsTr("Live")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: {
                sstvView.viewing = ""
                sstvView.viewingFile = ""
            }
        }
    }
    property string viewingInfo: ""
    // The pictures kept, newest first: a tap shows one above.
    ListView {
        id: gallery
        objectName: "sstvGallery"
        visible: Engine.sstvGallery.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: 60
        orientation: ListView.Horizontal
        spacing: 4
        clip: true
        model: Engine.sstvGallery
        delegate: Rectangle {
            required property var modelData
            width: Math.round(height * 4 / 3)
            height: gallery.height
            color: "black"
            border.width: sstvView.viewingFile === modelData.file ? 2 : 0
            border.color: Theme.accent
            Image {
                anchors.fill: parent
                anchors.margins: 2
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.height: 120
                source: modelData.url
            }
            TapHandler {
                onTapped: {
                    sstvView.viewing = modelData.url
                    sstvView.viewingFile = modelData.file
                    sstvView.viewingInfo = "%1 · %2 · %3 MHz%4".arg(modelData.mode).arg(modelData.utc).arg(modelData.mhz)
                                           .arg(modelData.partial ? qsTr(" · partial") : "")
                }
            }
        }
    }

    // Sending (step 2 of 327): eight pictures in slots, as the voice keyer's
    // (a press sends, hold to load or name), the mode and the text put on
    // the picture.
    Label {
        Layout.topMargin: Theme.spacing / 2
        text: qsTr("Send")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 4
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: Engine.sstvSlots
            delegate: AppButton {
                required property int index
                required property var modelData
                readonly property bool hasPicture: !!modelData.file
                objectName: "sstvSlot" + (index + 1)
                text: modelData.name ? modelData.name : "F" + (index + 1)
                Accessible.name: hasPicture ? qsTr("Send F%1 %2").arg(index + 1).arg(modelData.name || "")
                                            : qsTr("F%1: no picture; tap to load one").arg(index + 1)
                Accessible.description: qsTr("Hold for its picture, camera, name or clear")
                muted: !hasPicture
                checked: !!sstvView.s.sending && sstvView.s.txSlot === index
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                onClicked: hasPicture ? Engine.sendSstvSlot(index) : sstvView.loadPicture(index, false)
                onPressAndHold: {
                    sstvView.slotIndex = index
                    slotMenu.open()
                }
            }
        }
    }
    // What the two below are (the user, 2026-12-07: "Mitä martin m1 ja
    // call tarkoittaa"): the mode with its length over the mode, and over
    // the text field what goes on the picture, {CALL} and the other macros
    // filled in (or why one cannot be).
    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 4
        rowSpacing: 2
        Label {
            id: modeCaption
            readonly property var mode: Engine.sstvModes.find(m => m.id === Engine.sstvTxMode)
            text: mode ? qsTr("Mode · %1").arg(sstvView.lengthText(mode.seconds)) : qsTr("Mode")
            color: Theme.textDim
            font.pixelSize: Theme.smallFont
        }
        Label {
            id: textPreview
            // Follows the field as it is typed, the call worked ({HIS}) and
            // the own call and locator.
            readonly property var p: {
                Engine.workedCall; Engine.callsign; Engine.myGrid
                return Engine.sstvTextPreview(txTextField.text)
            }
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: p.error ? p.error
                          : p.text ? qsTr("On the picture: %1").arg(p.text)
                                   : qsTr("No text on the picture")
            color: p.error ? Theme.warning : Theme.textDim
            font.pixelSize: Theme.smallFont
        }
        Label {
            id: cwIdCaption
            text: qsTr("CW ID")
            color: Theme.textDim
            font.pixelSize: Theme.smallFont
        }
        AppButton {
            objectName: "sstvTxMode"
            readonly property var mode: Engine.sstvModes.find(m => m.id === Engine.sstvTxMode)
            // As wide as its name or its caption, whichever is wider: the
            // column stays put while the text is typed.
            Layout.preferredWidth: Math.max(implicitWidth, modeCaption.implicitWidth)
            text: mode ? mode.name : Engine.sstvTxMode
            Accessible.name: qsTr("%1: %2").arg(qsTr("Send in")).arg(text)
            Accessible.description: mode ? qsTr("%1 seconds").arg(mode.seconds) : ""
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: txModeChooser.open()
        }
        LongField {
            id: txTextField
            objectName: "sstvTxText"
            Accessible.name: qsTr("Text on the picture")
            Layout.fillWidth: true
            placeholderText: qsTr("Text on the picture, e.g. {CALL}")
            font.pixelSize: Theme.px(15)
            text: Engine.sstvTxText
            inputMethodHints: Qt.ImhNoPredictiveText
            onEditingFinished: Engine.sstvTxText = text
        }
        // Roadmap 405 (Charles Reiche N3CRT): "DE" and the call in Morse
        // after the picture, as MMSSTV's CW ID; its speed in the button.
        AppButton {
            objectName: "sstvCwId"
            Layout.preferredWidth: Math.max(implicitWidth, cwIdCaption.implicitWidth)
            Layout.preferredHeight: Theme.touchTarget
            text: Engine.sstvCwId ? qsTr("%1 WPM").arg(Engine.sstvCwIdWpm) : qsTr("Off")
            checked: Engine.sstvCwId
            Accessible.name: qsTr("%1: %2").arg(qsTr("CW ID after the picture")).arg(text)
            leftPadding: 10
            rightPadding: 10
            focusPolicy: Qt.NoFocus
            onClicked: cwIdPopup.open()
        }
    }

    // The CW ID: on or off, its speed and tone, and what it sends.
    Popup {
        id: cwIdPopup
        objectName: "sstvCwIdPopup"
        anchors.centerIn: Overlay.overlay
        modal: true
        margins: Theme.spacing
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: PanelContent {
            title: qsTr("CW ID after the picture")
            panel: cwIdPopup
            rowSpacing: Theme.spacing / 2
            Label {
                Layout.preferredWidth: 300
                text: Engine.callsign.length > 0
                      ? qsTr("Sends “DE %1” in Morse after the picture, in the same transmission.").arg(Engine.callsign)
                      : qsTr("Set your callsign in Setup › Radio first.")
                color: Engine.callsign.length > 0 ? Theme.textDim : Theme.warning
                font.pixelSize: Theme.smallFont
                wrapMode: Text.Wrap
            }
            RowLayout {
                spacing: 4
                Repeater {
                    model: [{ on: false, label: qsTr("Off") }, { on: true, label: qsTr("On") }]
                    delegate: AppButton {
                        required property var modelData
                        objectName: "sstvCwId" + (modelData.on ? "On" : "Off")
                        text: modelData.label
                        checked: Engine.sstvCwId === modelData.on
                        Layout.preferredWidth: 72
                        focusPolicy: Qt.NoFocus
                        onClicked: Engine.sstvCwId = modelData.on
                    }
                }
            }
            Label { text: qsTr("Speed (WPM)"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
            RowLayout {
                spacing: 4
                Repeater {
                    model: [15, 20, 25, 30]
                    delegate: AppButton {
                        required property int modelData
                        objectName: "sstvCwIdWpm" + modelData
                        text: modelData
                        checked: Engine.sstvCwIdWpm === modelData
                        Layout.preferredWidth: 56
                        focusPolicy: Qt.NoFocus
                        onClicked: Engine.sstvCwIdWpm = modelData
                    }
                }
            }
            Label { text: qsTr("Tone (Hz)"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
            RowLayout {
                spacing: 4
                Repeater {
                    model: [800, 1000, 1200, 1500]
                    delegate: AppButton {
                        required property int modelData
                        objectName: "sstvCwIdHz" + modelData
                        text: modelData
                        checked: Engine.sstvCwIdHz === modelData
                        Layout.preferredWidth: 56
                        focusPolicy: Qt.NoFocus
                        onClicked: Engine.sstvCwIdHz = modelData
                    }
                }
            }
        }
    }

    ChooserPopup {
        id: lockChooser
        objectName: "sstvLockChooser"
        title: qsTr("SSTV mode")
        options: [qsTr("Auto")].concat(Engine.sstvModes.map(m => m.id))
        current: sstvView.s.lock ? sstvView.s.lock : qsTr("Auto")
        onPicked: (name) => Engine.setSstvLock(name === qsTr("Auto") ? "" : name)
    }

    // A slot's picture: the device's photo picker or camera where it has
    // one (iOS; Android's own picker), else the file dialog.
    // A mode's length: "36 s", "1:54".
    function lengthText(seconds) {
        if (seconds < 60)
            return qsTr("%1 s").arg(seconds)
        const s = seconds % 60
        return "%1:%2".arg(Math.floor(seconds / 60)).arg(s < 10 ? "0" + s : s)
    }
    function loadPicture(index, camera) {
        sstvView.slotIndex = index
        if (!Engine.pickSstvSlotPicture(index, camera) && !camera) {
            pictureDialog.open()
        }
    }
    FileDialog {
        id: pictureDialog
        title: qsTr("A picture for F%1").arg(sstvView.slotIndex + 1)
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Pictures (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"), qsTr("All files (*)")]
        onAccepted: Engine.setSstvSlotPicture(sstvView.slotIndex, selectedFile)
    }
    ChooserPopup {
        id: txModeChooser
        objectName: "sstvTxModeChooser"
        title: qsTr("Send in")
        options: Engine.sstvModes.map(m => m.id)
        current: Engine.sstvTxMode
        onPicked: (name) => Engine.sstvTxMode = name
    }
    // A slot's picture, camera, name and clear (as the voice keyer's slots).
    Popup {
        id: slotMenu
        objectName: "sstvSlotMenu"
        readonly property var slot: Engine.sstvSlots[sstvView.slotIndex] || ({})
        anchors.centerIn: Overlay.overlay
        modal: true
        margins: Theme.spacing
        bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        onOpened: slotName.text = slot.name || ""
        contentItem: PanelContent {
            title: qsTr("F%1  %2").arg(sstvView.slotIndex + 1).arg(slotMenu.slot.name || "")
            panel: slotMenu
            rowSpacing: Theme.spacing / 2
            Rectangle {
                Layout.preferredWidth: 240
                Layout.preferredHeight: 180
                color: "black"
                Image {
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectFit
                    source: slotMenu.slot.url || ""
                    cache: false
                }
                Label {
                    visible: !slotMenu.slot.file
                    anchors.centerIn: parent
                    text: qsTr("No picture")
                    color: Theme.textDim
                }
            }
            RowLayout {
                AppButton {
                    objectName: "sstvSlotPicture"
                    text: qsTr("Picture…")
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    onClicked: {
                        slotMenu.close()
                        sstvView.loadPicture(sstvView.slotIndex, false)
                    }
                }
                AppButton {
                    objectName: "sstvSlotCamera"
                    visible: Engine.sstvCamera
                    text: qsTr("Camera…")
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    onClicked: {
                        slotMenu.close()
                        sstvView.loadPicture(sstvView.slotIndex, true)
                    }
                }
            }
            RowLayout {
                AppTextField {
                    id: slotName
                    objectName: "sstvSlotName"
                    Accessible.name: qsTr("Name")
                    placeholderText: qsTr("Name")
                    font.pixelSize: Theme.px(15)
                    Layout.fillWidth: true
                    maximumLength: 16
                    onAccepted: Engine.setSstvSlotName(sstvView.slotIndex, text)
                }
                AppButton {
                    text: qsTr("Save")
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.setSstvSlotName(sstvView.slotIndex, slotName.text)
                }
                AppButton {
                    objectName: "sstvSlotClear"
                    text: qsTr("Clear")
                    enabled: !!slotMenu.slot.file || !!slotMenu.slot.name
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        Engine.clearSstvSlot(sstvView.slotIndex)
                        slotName.text = ""
                    }
                }
            }
        }
    }
}
