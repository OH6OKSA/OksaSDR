import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The macros of the mode the radio is in, a tap away from PTT (Tyler
// Akerman K0OTC: the voice keyer at the bottom of the TX tab and the CW
// memories halfway down the CW tab took scrolling past sliders on a phone,
// where a thumb could move one). The keyboard's F-keys' mapping
// (OperateKeys): CW modes send the CW memories M1-M12 (the call being
// worked beside them, {HIS}), RTTY and PSK the Digi tab's macros F1-F8,
// voice modes the voice keyer F1-F12. Buttons only, a tap sends and Stop
// stops; editing stays on the tabs. Not modal and not dimmed, so PTT and
// the display stay in use; open until closed (✕ or the Macros button).
Popup {
    id: macros
    objectName: "macrosPanel"

    // The row the panel sits above (the page's PTT row), and how wide it
    // may grow (the tablet keeps it to the display's side).
    property Item anchorItem
    property real maxWidth: 1e9

    // Which macros: "cw", "text" or "voice"; "" while the mode has none
    // (FT8 / FT4 running, no CWX, no voice keyer).
    readonly property string kind: !Engine.rade && (Engine.digiOwnsTx || (Engine.txSliceInDigu && !Engine.textModeActive)) ? ""
        : Engine.cwMode ? (Engine.cwxAvailable ? "cw" : "")
        : Engine.textModeActive && Engine.textMode !== "SSTV" ? "text"
        : Engine.dvkState !== "unavailable" ? "voice" : ""
    readonly property bool available: kind !== ""
    onAvailableChanged: if (!available) close()
    // Repeat (Robin Bishop, roadmap 33): voice keyer slots and CW memories;
    // the text modes' macros too since roadmap 451 (Ian Gilchrist VK1HF).
    readonly property bool repeatable: kind === "cw" || kind === "voice" || kind === "text"
    onKindChanged: Engine.cancelMacroRepeat("the macros' mode changed")
    readonly property bool repeating: Engine.macroRepeatSlot.length > 0
    // Seconds to the next send while a gap counts down.
    property real now: Date.now()
    Timer {
        interval: 250
        repeat: true
        running: Engine.macroRepeatDueAt > 0
        triggeredOnStart: true
        onTriggered: macros.now = Date.now()
    }
    readonly property int repeatIn: Engine.macroRepeatDueAt > 0
        ? Math.max(0, Math.ceil((Engine.macroRepeatDueAt - now) / 1000)) : 0

    modal: false
    // Opened by the Macros button: the screen reader goes in, as into a
    // modal popup (MobileEngineScreenReader.cpp).
    property bool screenReaderFollows: true
    dim: false
    focus: false
    closePolicy: Popup.NoAutoClose
    padding: Theme.spacing / 2
    x: Theme.spacing
    width: Math.min(maxWidth, parent ? parent.width - 2 * Theme.spacing : 400)
    background: Rectangle {
        color: Theme.surface
        opacity: 0.97
        radius: Theme.radius
        border.color: Theme.accent
        border.width: 1
        RealPaint {}
    }
    readonly property int columns: width >= 700 ? 6 : width > 520 ? 4 : 3
    // Roadmap 304 (Tyler K0OTC: a memory went out at 30 WPM unseen): the CW
    // speed beside the memories, − and + a WPM a tap (held, repeating).
    // speedInHeader: in the title row (X) or a row of its own (Z).
    readonly property bool speedInHeader: true
    component CwSpeed: RowLayout {
        spacing: 4
        AppButton {
            objectName: "macrosCwSlower"
            text: "−"
            focusPolicy: Qt.NoFocus
            enabled: Engine.cwSpeed > 5
            Accessible.name: qsTr("CW slower")
            Layout.preferredWidth: Theme.touchTarget
            Layout.preferredHeight: Theme.touchTarget
            autoRepeat: true
            onClicked: Engine.cwSpeed = Engine.cwSpeed - 1
        }
        Label {
            objectName: "macrosCwSpeed"
            text: qsTr("%1 WPM").arg(Engine.cwSpeed)
            color: Theme.text
            font.pixelSize: 15
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            Accessible.name: qsTr("CW speed %1 words a minute").arg(Engine.cwSpeed)
            Layout.preferredWidth: wpmMetrics.advanceWidth + 4
            TextMetrics { id: wpmMetrics; font.pixelSize: 15; font.bold: true; text: qsTr("%1 WPM").arg(60) }
        }
        AppButton {
            objectName: "macrosCwFaster"
            text: "+"
            focusPolicy: Qt.NoFocus
            enabled: Engine.cwSpeed < 60
            Accessible.name: qsTr("CW faster")
            Layout.preferredWidth: Theme.touchTarget
            Layout.preferredHeight: Theme.touchTarget
            autoRepeat: true
            onClicked: Engine.cwSpeed = Engine.cwSpeed + 1
        }
    }

    // Above the PTT row, placed again as the page or the panel resizes.
    function place() {
        if (anchorItem && parent) {
            y = anchorItem.mapToItem(parent, 0, 0).y - height - Theme.spacing / 2
        }
    }
    onAboutToShow: place()
    onHeightChanged: if (visible) place()
    Connections {
        target: macros.parent
        function onWidthChanged() { macros.place() }
        function onHeightChanged() { macros.place() }
    }

    // A word on a tap that sent nothing (an empty voice keyer slot).
    property string notice: ""
    Timer {
        id: noticeTimer
        interval: 4000
        onTriggered: macros.notice = ""
    }
    function stop() {
        if (kind === "cw") Engine.stopCwx()
        else if (kind === "text") Engine.stopTextTx()
        else Engine.dvkStop()
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Label {
                Layout.fillWidth: true
                text: macros.repeating && Engine.macroRepeatDueAt > 0
                        ? qsTr("%1 again in %2 s").arg(Engine.macroRepeatSlot).arg(macros.repeatIn)
                    : macros.repeating ? qsTr("Sending %1, repeats").arg(Engine.macroRepeatSlot)
                    : macros.kind === "cw" ? (macros.speedInHeader && macros.width < 520 ? qsTr("CW") : qsTr("CW memories"))
                    : macros.kind === "text" ? qsTr("Digi macros")
                    : Engine.dvkState === "playback" ? qsTr("Voice keyer: sending F%1").arg(Engine.dvkActiveId)
                    : Engine.dvkState === "recording" ? qsTr("Voice keyer: recording F%1").arg(Engine.dvkActiveId)
                    : qsTr("Voice keyer")
                color: macros.repeating || Engine.dvkState === "playback" || Engine.dvkState === "recording"
                       ? Theme.warning : Theme.text
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideRight
            }
            CwSpeed {
                visible: macros.kind === "cw" && macros.speedInHeader
            }
            AppButton {
                objectName: "macrosStop"
                text: qsTr("Stop")
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Stop sending")
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                Layout.preferredHeight: Theme.touchTarget
                onClicked: macros.stop()
            }
            AppButton {
                objectName: "macrosClose"
                text: "✕"
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Close the macros")
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget
                onClicked: macros.close()
            }
        }

        RowLayout {
            objectName: "macrosCwSpeedRow"
            visible: macros.kind === "cw" && !macros.speedInHeader
            Layout.fillWidth: true
            Label {
                text: qsTr("Speed")
                color: Theme.text
                font.pixelSize: 15
            }
            Item { Layout.fillWidth: true }
            CwSpeed {}
        }

        // Repeat: the slot tapped next is sent again after each send, the
        // gap between, until PTT, KEY, Stop, any key or another slot.
        RowLayout {
            objectName: "macrosRepeatRow"
            visible: macros.repeatable
            Layout.fillWidth: true
            spacing: 4
            Switch {
                objectName: "macrosRepeat"
                text: qsTr("Repeat")
                focusPolicy: Qt.NoFocus
                checked: Engine.macroRepeat
                onToggled: Engine.macroRepeat = checked
                font.pixelSize: 15
                Accessible.name: qsTr("Repeat the macro")
            }
            Item { Layout.fillWidth: true }
            Label {
                // On a 320 pt screen its room is the buttons' (475 c): with
                // it the row was wider than the panel.
                visible: macros.width >= 330
                text: qsTr("every")
                color: Theme.textDim
                font.pixelSize: 13
            }
            AppButton {
                objectName: "macrosRepeatLess"
                text: "−"
                focusPolicy: Qt.NoFocus
                enabled: Engine.macroRepeatGap > 2
                Accessible.name: qsTr("Shorter gap")
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget
                autoRepeat: true
                onClicked: Engine.macroRepeatGap = Engine.macroRepeatGap - 1
            }
            Label {
                objectName: "macrosRepeatGap"
                text: qsTr("%1 s").arg(Engine.macroRepeatGap)
                color: Theme.text
                font.pixelSize: 15
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                Layout.preferredWidth: gapMetrics.advanceWidth + 4
                TextMetrics { id: gapMetrics; font.pixelSize: 15; font.bold: true; text: qsTr("%1 s").arg(60) }
            }
            AppButton {
                objectName: "macrosRepeatMore"
                text: "+"
                focusPolicy: Qt.NoFocus
                enabled: Engine.macroRepeatGap < 60
                Accessible.name: qsTr("Longer gap")
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget
                autoRepeat: true
                onClicked: Engine.macroRepeatGap = Engine.macroRepeatGap + 1
            }
        }

        // The decoder's latest text, two lines, in the panel itself: the
        // panel covers the strip at the top of the waterfall (on a phone
        // always), and sending memories is when it is read (Tyler, build 152).
        Rectangle {
            id: decodedBox
            readonly property bool text: macros.kind === "text"
            readonly property string stream: text ? Engine.rttyStrip : Engine.cwStrip
            visible: (macros.kind === "cw" && Engine.cwDecoderEnabled && Engine.cwMode)
                     || (text && Engine.textModeActive && Engine.rttyDecoderEnabled)
            Layout.fillWidth: true
            implicitHeight: 2 * decodedFont.height + 8
            color: "#cc000000"
            radius: 4
            clip: true
            objectName: "macrosDecoded"
            TextMetrics { id: decodedChar; font: decodedLine.font; text: "M" }
            FontMetrics { id: decodedFont; font: decodedLine.font }
            Label {
                id: decodedLine
                anchors.fill: parent
                anchors.margins: 4
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                readonly property int columns: Math.max(8, Math.floor(width / Math.max(1, decodedChar.advanceWidth)))
                // The last two lines' worth, newest at the bottom right.
                text: {
                    const flat = decodedBox.stream.replace(/\s+/g, " ")
                    return flat.length > 0 ? flat.slice(-2 * columns)
                        : (decodedBox.text ? qsTr("%1: nothing decoded yet").arg(Engine.textMode) : qsTr("CW: nothing decoded yet"))
                }
                color: decodedBox.stream.length > 0 ? "#ffffff" : Theme.dark.textDim
                font.family: "monospace"
                font.pixelSize: 15
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 2
                verticalAlignment: Text.AlignBottom
            }
        }

        // CW: the call being worked, as on the CW tab ({HIS} in the
        // memories): the pick, then the calls the decoder heard.
        RowLayout {
            id: workedRow
            Layout.fillWidth: true
            visible: macros.kind === "cw"
                     && (Engine.workedCall.length > 0 || (Engine.cwDecoderEnabled && heardRepeater.count > 0))
            spacing: 4
            Label { text: qsTr("Call"); color: Theme.textDim; font.pixelSize: 12 }
            AppButton {
                visible: Engine.workedCall.length > 0
                text: Engine.workedCall + "  ✕"
                Accessible.name: qsTr("%1, clear the worked call").arg(Engine.workedCall)
                font.family: "monospace"
                font.bold: true
                checked: true
                primary: true
                focusPolicy: Qt.NoFocus
                Layout.preferredWidth: Math.max(implicitWidth + 12, 76)
                onClicked: Engine.workedCall = ""
            }
            Repeater {
                id: heardRepeater
                model: macros.kind === "cw" && Engine.cwDecoderEnabled
                       ? Engine.cwCalls.filter(c => c !== Engine.workedCall).slice(0, workedRow.width >= 420 ? 3 : 2)
                       : []
                delegate: AppButton {
                    required property string modelData
                    text: modelData
                    font.family: "monospace"
                    focusPolicy: Qt.NoFocus
                    Layout.preferredWidth: Math.max(implicitWidth + 12, 76)
                    onClicked: Engine.workedCall = modelData
                }
            }
            Item { Layout.fillWidth: true }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: macros.columns
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: macros.kind === "cw" ? Engine.cwMemories
                     : macros.kind === "text" ? Engine.textMacros
                     : macros.kind === "voice" ? Engine.dvkSlots : []
                delegate: MacroButton {
                    required property int index
                    required property var modelData
                    readonly property bool voiceActive: macros.kind === "voice"
                        && Engine.dvkActiveId === modelData.id && Engine.dvkState !== "idle"
                    objectName: "macro" + index
                    // Roadmap 415: a voice slot's name or a CW memory's text
                    // in up to two lines, F1 / M1 in the corner.
                    corner: macros.kind === "cw" ? "M" + (index + 1) : macros.kind === "voice" ? "F" + modelData.id : ""
                    name: macros.kind === "cw" ? (Engine.cwSerialOn ? modelData.replace("{NR}", Engine.cwSerialText) : modelData)
                        : macros.kind === "voice" ? modelData.name : ""
                    plain: macros.kind === "text" ? (modelData.label.length > 0 ? modelData.label : "F" + (index + 1))
                         : corner + (macros.kind === "voice" && modelData.seconds > 0 ? "  " + modelData.seconds.toFixed(1) + " s" : "")
                    checked: voiceActive
                    warn: macros.repeating && Engine.macroRepeatSlot
                          === (macros.kind === "cw" ? "M" + (index + 1) : macros.kind === "voice" ? "F" + modelData.id
                               : macros.kind === "text" ? "F" + (index + 1) : "")
                    opacity: macros.kind !== "voice" || modelData.seconds > 0 || voiceActive ? 1.0 : 0.6
                    focusPolicy: Qt.NoFocus
                    leftPadding: 2
                    rightPadding: 2
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    // Roadmap 229: the hold said to a screen reader (recording
                    // a voice slot is there only).
                    Accessible.description: macros.kind === "voice" ? qsTr("hold to record, rename or clear") : qsTr("hold to edit")
                    // Roadmap 139: a hold edits here, as on the CW, Digi and
                    // TX tabs (without it Qt took the hold as a tap and sent
                    // the macro: Rob VA3MET's F400).
                    onPressAndHold: {
                        console.info("macros: hold to edit", macros.kind, index + 1)
                        if (macros.kind === "cw") {
                            panelCwEditor.index = index
                            panelCwEditor.text = modelData
                            panelCwEditor.open()
                        } else if (macros.kind === "text") {
                            panelTextEditor.index = index
                            panelTextEditor.label = modelData.label
                            panelTextEditor.text = modelData.text
                            panelTextEditor.open()
                        } else if (macros.kind === "voice") {
                            panelDvkMenu.openFor(modelData)
                        }
                    }
                    onClicked: {
                        if (macros.kind === "cw") {
                            Engine.sendCwMemory(index)
                        } else if (macros.kind === "text") {
                            Engine.sendTextMacro(index)
                        } else if (Engine.dvkState === "recording") {
                            Engine.dvkRecord(modelData.id)
                        } else if (Engine.dvkState === "preview") {
                            Engine.dvkPreview(modelData.id)
                        } else if (modelData.seconds > 0 || Engine.dvkState === "playback") {
                            Engine.dvkPlay(modelData.id)
                        } else {
                            macros.notice = qsTr("F%1 is empty: press and hold it to record.").arg(modelData.id)
                            noticeTimer.restart()
                        }
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: macros.notice.length > 0 ? macros.notice
                : macros.kind === "voice" ? qsTr("Tap plays; press and hold to record or rename.")
                : qsTr("Tap sends; press and hold to edit.")
            color: macros.notice.length > 0 ? Theme.warning : Theme.textDim
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }

    // The editors a hold opens (roadmap 139), the same as the tabs'.
    CwMemoryEditor { id: panelCwEditor; objectName: "panelCwEditor" }
    TextMacroEditor { id: panelTextEditor; objectName: "panelTextEditor" }
    DvkSlotMenu { id: panelDvkMenu; objectName: "panelDvkMenu" }
}
