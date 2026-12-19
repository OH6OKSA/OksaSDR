import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// CW: straight key (hold), CWX text via the radio's keyer, speed, pitch,
// break-in and the receive decoder. Shared by the tablet panel and drawer.
ColumnLayout {
    id: cw
    spacing: Theme.spacing / 2
    implicitWidth: 200

    // The callsign {CALL} stands for: the radio's own, set in Radio Setup.
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.connectionState === "connected"
        Label {
            text: qsTr("Callsign")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
        }
        Label {
            Layout.fillWidth: true
            text: Engine.callsign.length > 0 ? Engine.callsign : qsTr("not set (Setup → Radio)")
            color: Engine.callsign.length > 0 ? Theme.text : Theme.warning
            font.pixelSize: Theme.px(17)
            font.bold: true
        }
    }

    // The key and the keyboard's paddles are set seldom: Setup › Phone/CW
    // (roadmap 131), its first part; the radio's Iambic and Swap there too.
    AppButton {
        objectName: "openCwKeying"
        Layout.fillWidth: true
        text: Engine.cwPaddles ? qsTr("Keying: paddles…") : qsTr("Keying: straight key…")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.openSetup(2)
    }

    // The station being worked, for the memories' {HIS} and the Log tab's
    // Call field (the same call): the calls the decoder heard (after DE, or
    // twice) as buttons, one tap picks; the pick shows first, ✕ clears it.
    RowLayout {
        id: workedRow
        Layout.fillWidth: true
        visible: Engine.workedCall.length > 0 || (Engine.cwDecoderEnabled && heardRepeater.count > 0)
        spacing: 4
        Label {
            text: qsTr("Call")
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
        }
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
            model: Engine.cwDecoderEnabled
                   ? Engine.cwCalls.filter(c => c !== Engine.workedCall).slice(0, workedRow.width >= 420 ? 3 : 2)
                   : []
            delegate: AppButton {
                required property string modelData
                objectName: "cwWorked_" + modelData
                text: modelData
                font.family: "monospace"
                focusPolicy: Qt.NoFocus
                Layout.preferredWidth: Math.max(implicitWidth + 12, 76)
                onClicked: Engine.workedCall = modelData
            }
        }
        Item { Layout.fillWidth: true }
    }

    // Memories M1-M12: tap sends (CWX), press and hold edits; F1-F12 on a
    // keyboard send them too. {CALL} = the radio's callsign, {HIS} = the
    // call being worked (above). The straight key is the KEY button in PTT's
    // place.
    GridLayout {
        Layout.fillWidth: true
        visible: Engine.cwxAvailable
        columns: width > 520 ? 4 : 3
        columnSpacing: Theme.spacing / 2
        rowSpacing: Theme.spacing / 2
        Repeater {
            model: Engine.cwMemories
            delegate: MacroButton {
                required property int index
                required property string modelData
                objectName: "cwMemory_" + index
                // Roadmap 8: the serial number in place of {NR} while it is on.
                // Roadmap 415: the text in up to two lines, M1 in the corner.
                corner: "M" + (index + 1)
                name: Engine.cwSerialOn ? modelData.replace("{NR}", Engine.cwSerialText) : modelData
                plain: corner
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.sendCwMemory(index)
                // The edit is on a hold only: a screen reader says so (roadmap
                // 229; VoiceOver's double tap and hold passes the hold on).
                Accessible.description: qsTr("hold to edit")
                onPressAndHold: {
                    memoryEditor.index = index
                    memoryEditor.text = modelData
                    memoryEditor.open()
                }
            }
        }
    }

    // CWX: text sent by the radio's keyer at the set speed. Live sends each
    // character as it is typed (the desktop's live mode); otherwise Send (or
    // Return) sends the line. Stop, or Esc on a keyboard, aborts.
    // One row where the field's hint fits beside the buttons, else the field
    // over them (a narrow panel cut the hint to "CW text to s…").
    GridLayout {
        id: cwxRow
        Layout.fillWidth: true
        visible: Engine.cwxAvailable
        readonly property bool oneRow: width >= cwxHint.advanceWidth + 32 + liveButton.implicitWidth
                                                + send.implicitWidth + stopButton.implicitWidth + 3 * columnSpacing
        columns: oneRow ? 4 : 3
        TextMetrics {
            id: cwxHint
            font: cwxText.font
            text: qsTr("Type: each letter goes now")
        }
        TextField {
            id: cwxText
            objectName: "cwxText"
            Accessible.name: qsTr("CW text to send")
            property string sentText: ""
            // Roadmap 411 (Ian Gilchrist VK1HF, as fldigi: "when characters
            // are actually sent, they change color ... Blue to Red"): Send
            // leaves the text in the field while the radio keys it, the
            // letters waiting in the operator's queued colour and those keyed
            // in the sent colour (Setup › Phone/CW); done, the sent part goes.
            // Live: every typed letter waits, then turns as it is keyed.
            property int sendingLen: 0
            readonly property int queuedLen: liveButton.checked ? text.length : sendingLen
            readonly property bool colouring: Engine.cwxTxText.length > 0 || (liveButton.checked && text.length > 0)
            readonly property int sentLen: Math.max(0, Math.min(queuedLen,
                                           Engine.cwxTxSent - (Engine.cwxTxText.length - queuedLen)))
            clip: colouring
            color: colouring ? Engine.cwxQueuedColour : palette.text
            function esc(t) { return t.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
            // Roadmap 448 (Ian Gilchrist VK1HF, Android: "I was trying to go
            // back before some text was sent to fix an error..but it goes all
            // out of whack"): the keyboard's word being composed at the
            // cursor (an Android keyboard composes the word it edits, even
            // with predictive text off) shows in the field but is not in its
            // text yet, so a layer of the text alone slid apart from the field
            // after the cursor. The layer is the field's shown text: the
            // composed word goes in at the cursor, in the colour of where it
            // is (waiting inside the queued part, normal after it).
            function overlayText(t, pre, cursor, sent, queued) {
                const at = Math.max(0, Math.min(cursor, t.length))
                const shown = t.substring(0, at) + pre + t.substring(at)
                const sentC = String(Engine.cwxSentColour), clearC = "#00000000", normalC = String(palette.text)
                const colourOf = (i) => i < sent ? sentC : i < queued ? clearC : normalC
                let out = "", run = "", runC = ""
                for (let j = 0; j < shown.length; ++j) {
                    const c = j < at ? colourOf(j)
                            : j < at + pre.length ? (at >= queued ? normalC : clearC)
                            : colourOf(j - pre.length)
                    if (c !== runC && run.length) {
                        out += "<font color='" + runC + "'>" + esc(run) + "</font>"
                        run = ""
                    }
                    runC = c
                    run += shown[j]
                }
                if (run.length) {
                    out += "<font color='" + runC + "'>" + esc(run) + "</font>"
                }
                return out
            }
            Text {
                id: sentOverlay
                visible: cwxText.colouring
                // Read again whenever the shown text, the cursor (the field
                // scrolls with it) or the width changes (roadmap 448).
                readonly property rect first: cwxText.displayText.length >= 0 && cwxText.cursorRectangle.x > -1e9
                                              && cwxText.width >= 0
                                              ? cwxText.positionToRectangle(0) : Qt.rect(0, 0, 0, 0)
                // positionToRectangle is in the text's own coordinates,
                // inside the field's padding.
                x: cwxText.leftPadding + first.x
                y: cwxText.topPadding + first.y
                height: first.height
                verticalAlignment: Text.AlignVCenter
                font: cwxText.font
                textFormat: Text.StyledText
                // Keyed | waiting (the field's own colour shows) | typed
                // after Send, not yet sent (the normal colour).
                text: cwxText.overlayText(cwxText.text, cwxText.preeditText, cwxText.cursorPosition,
                                          cwxText.sentLen, cwxText.queuedLen)
                Accessible.ignored: true
            }
            Connections {
                target: Engine
                // The radio has keyed it all (or Stop): the sent part leaves
                // the field, what was typed after it stays.
                function onCwxTxChanged() {
                    if (Engine.cwxTxText.length === 0 && !liveButton.checked && cwxText.sendingLen > 0) {
                        cwxText.text = cwxText.text.substring(cwxText.sendingLen).replace(/^\s+/, "")
                        cwxText.sendingLen = 0
                    }
                }
            }
            Layout.fillWidth: true
            Layout.columnSpan: cwxRow.oneRow ? 1 : 3
            placeholderText: liveButton.checked ? qsTr("Type: each letter goes now") : qsTr("CW text to send")
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            font.pixelSize: Theme.px(16)
            // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
            EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
            onAccepted: {
                if (liveButton.checked) {
                    Engine.sendCwxChar(" ")
                    text = ""
                    sentText = ""
                } else {
                    send.clicked()
                }
            }
            // Live: only what was added at the end goes; edits before it
            // cannot be unsent.
            onTextEdited: {
                if (!liveButton.checked) {
                    // Edited into the text being keyed: the colours follow
                    // what is left of it (411).
                    if (sendingLen > text.length) {
                        sendingLen = text.length
                    }
                    return
                }
                if (text.startsWith(sentText) && text.length > sentText.length) {
                    const added = text.substring(sentText.length)
                    for (let i = 0; i < added.length; ++i) {
                        Engine.sendCwxChar(added[i])
                    }
                }
                sentText = text
            }
            // The keyboard's F-keys (or ⌘ / Ctrl with 1-9, 0) and Esc work
            // while typing too.
            Keys.onPressed: (event) => {
                if (event.key >= Qt.Key_F1 && event.key <= Qt.Key_F12) {
                    Engine.sendCwMemory(event.key - Qt.Key_F1)
                    event.accepted = true
                } else if ((event.modifiers & Qt.ControlModifier) && event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
                    Engine.sendCwMemory(event.key === Qt.Key_0 ? 9 : event.key - Qt.Key_1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Escape) {
                    Engine.stopCwx()
                    event.accepted = true
                }
            }
        }
        AppButton {
            id: liveButton
            objectName: "cwxLive"
            text: qsTr("Live")
            checkable: true
            Layout.fillWidth: !cwxRow.oneRow
            onToggled: {
                cwxText.text = ""
                cwxText.sentText = ""
                cwxText.sendingLen = 0
            }
        }
        AppButton {
            id: send
            objectName: "cwxSend"
            visible: !liveButton.checked
            text: qsTr("Send")
            // Something typed after what is being sent (411).
            enabled: cwxText.text.length > cwxText.sendingLen
            Layout.fillWidth: !cwxRow.oneRow
            onClicked: {
                // What was typed after the text being keyed goes on after it;
                // the field keeps it all until the radio is done (411).
                if (Engine.sendCwx(cwxText.text.substring(cwxText.sendingLen))) {
                    cwxText.sendingLen = cwxText.text.length
                }
            }
        }
        AppButton {
            id: stopButton
            text: qsTr("Stop")
            Layout.fillWidth: !cwxRow.oneRow
            onClicked: Engine.stopCwx()
        }
    }

    ProsignKeys {
        Layout.fillWidth: true
        visible: Engine.cwxAvailable
        target: cwxText
        live: liveButton.checked
    }

    Label { text: qsTr("Speed  %1 WPM").arg(Engine.cwSpeed); color: Theme.textDim; font.pixelSize: Theme.px(15) }
    FineSlider {
        accessibleName: qsTr("CW speed")
        valueText: qsTr("%1 WPM").arg(Engine.cwSpeed)
        Layout.fillWidth: true
        from: 5
        to: 60
        stepSize: 1
        value: Engine.cwSpeed
        onMoved: (v) => Engine.cwSpeed = Math.round(v)
    }
    // Roadmap 256: Farnsworth for sent text: the letters at Speed, the gaps
    // for this overall speed; the right end (Speed) is off.
    readonly property bool farnsworthOn: Engine.cwFarnsworthWpm > 0 && Engine.cwFarnsworthWpm < Engine.cwSpeed
    Label {
        visible: Engine.cwxAvailable
        text: farnsworthOn ? qsTr("Farnsworth  %1 WPM overall").arg(Engine.cwFarnsworthWpm) : qsTr("Farnsworth  Off")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    FineSlider {
        visible: Engine.cwxAvailable
        objectName: "cwFarnsworth"
        accessibleName: qsTr("CW Farnsworth overall speed")
        valueText: farnsworthOn ? qsTr("%1 WPM").arg(Engine.cwFarnsworthWpm) : qsTr("Off")
        Layout.fillWidth: true
        from: 3
        to: Math.max(4, Engine.cwSpeed)
        stepSize: 1
        value: farnsworthOn ? Engine.cwFarnsworthWpm : Engine.cwSpeed
        onMoved: (v) => Engine.cwFarnsworthWpm = Math.round(v) >= Engine.cwSpeed ? 0 : Math.round(v)
    }
    Label { text: qsTr("Pitch  %1 Hz").arg(Engine.cwPitch); color: Theme.textDim; font.pixelSize: Theme.px(15) }
    FineSlider {
        accessibleName: qsTr("CW pitch")
        valueText: qsTr("%1 Hz").arg(Engine.cwPitch)
        Layout.fillWidth: true
        from: 300
        to: 1000
        stepSize: 10
        value: Engine.cwPitch
        onMoved: (v) => Engine.cwPitch = Math.round(v)
    }
    // Sidetone: its own level, so a high receive volume does not make the
    // key deafening (Tyler K0OTC).
    Label { text: qsTr("Sidetone  %1").arg(Engine.cwSidetoneGain); color: Theme.textDim; font.pixelSize: Theme.px(15) }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            objectName: "cwSidetone"
            text: qsTr("On")
            Accessible.name: qsTr("On, sidetone")
            checked: Engine.cwSidetone
            Layout.preferredWidth: 64
            focusPolicy: Qt.NoFocus
            onClicked: Engine.cwSidetone = !Engine.cwSidetone
        }
        FineSlider {
            accessibleName: qsTr("Sidetone level")
            Layout.fillWidth: true
            from: 0
            to: 100
            stepSize: 1
            value: Engine.cwSidetoneGain
            onMoved: (v) => Engine.cwSidetoneGain = Math.round(v)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            text: qsTr("Break-in")
            checked: Engine.cwBreakIn
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.cwBreakIn = !Engine.cwBreakIn
        }
        AppButton {
            objectName: "cwDecoder"
            text: qsTr("Decoder")
            checked: Engine.cwDecoderEnabled
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.cwDecoderEnabled = !Engine.cwDecoderEnabled
        }
        // Now: the CW signal being heard to the pitch (the decoder's pitch,
        // else the display's peak in the passband), as the desktop's Zero
        // Beat.
        AppButton {
            objectName: "cwAutotune"
            text: qsTr("Autotune")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            enabled: Engine.cwMode
            onClicked: Engine.requestCwAutotune()
        }
    }
    // Roadmap 419 (Ian Gilchrist VK1HF): how long the radio stays on air
    // after the last element, kept over speed changes (semi break-in).
    Label {
        visible: Engine.cwBreakIn
        text: qsTr("Break-in delay  %1 ms").arg(Engine.cwBreakInDelay)
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    FineSlider {
        visible: Engine.cwBreakIn
        objectName: "cwBreakInDelay"
        accessibleName: qsTr("Break-in delay")
        valueText: qsTr("%1 ms").arg(Engine.cwBreakInDelay)
        Layout.fillWidth: true
        from: 0
        to: 1000
        stepSize: 10
        value: Engine.cwBreakInDelay
        onMoved: (v) => Engine.cwBreakInDelay = Math.round(v / 10) * 10
    }

    // Decoder sensitivity (the desktop's Sens): higher shows only letters
    // decoded with confidence, so band noise stays out.
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.cwDecoderEnabled
        Label { text: qsTr("Sens"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.preferredWidth: 64 }
        AppSlider {
            id: sensSlider
            Accessible.name: qsTr("CW decoder sensitivity")
            Accessible.onIncreaseAction: { increase(); moved() }
            Accessible.onDecreaseAction: { decrease(); moved() }
            Layout.fillWidth: true
            from: 0; to: 100; stepSize: 5
            onMoved: Engine.cwDecoderSensitivity = Math.round(value)
            Binding on value { when: !sensSlider.pressed; value: Engine.cwDecoderSensitivity }
        }
        Label {
            text: Math.round(sensSlider.value)
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            Layout.preferredWidth: 28
            horizontalAlignment: Text.AlignRight
        }
    }

    // Decoded text (CW modes only).
    Rectangle {
        Layout.fillWidth: true
        visible: Engine.cwDecoderEnabled
        implicitHeight: 130
        radius: Theme.radius
        color: Theme.background
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 6
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: Engine.cwMode ? (Engine.cwDecoderStats.length > 0 ? Engine.cwDecoderStats : qsTr("Listening…"))
                                        : qsTr("Decoder runs in CW mode")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    Layout.fillWidth: true
                }
                AppButton {
                    text: qsTr("Clear")
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.clearCwDecoded()
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Roadmap 328: the last 600 characters, bottom-aligned and
                // clipped (the whole 2000, wrapped and left-elided, laid out
                // again for every letter took a Tab A9's GUI thread to 99 %).
                text: Engine.cwDecodedTail
                color: Theme.text
                font.family: "monospace"
                font.pixelSize: Theme.px(14)
                wrapMode: Text.WrapAnywhere
                verticalAlignment: Text.AlignBottom
                clip: true
            }
        }
    }

    // Edits one memory.
    CwMemoryEditor {
        id: memoryEditor
        objectName: "memoryEditor"
    }
}
