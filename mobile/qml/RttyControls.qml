import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The Controls Digi tab (RTTY, PSK31, PSK63), and the panel a tap on the
// text line along the top of the waterfall opens. The mode (the tab only);
// receiving: how (RTTY: the RTTY mode, DIGL, DIGU; PSK: DIGU and a tap on the
// signal), Decode on / off, the text so far, Autotune (RTTY) or AFC (PSK),
// Squelch; operating (the tab only): the call being worked from the calls
// heard, macros as fldigi's (tap sends, press and hold edits), a field to
// type and send, Stop, Log; then RTTY's shift, speed, mark and Reverse, or
// PSK's carrier.
ColumnLayout {
    id: rtty
    spacing: Theme.spacing / 2
    // In the panel its title row holds Decode on / off, and the mode is
    // being received already (the line that opens it shows only then).
    property bool inPanel: false
    readonly property var r: Engine.rtty
    readonly property var k: Engine.psk
    // Olivia (roadmap 453) is received as PSK is: a centre tapped on the
    // display, in DIGU; its own rows below where it differs.
    readonly property bool oliviaMode: Engine.textMode === "Olivia"
    readonly property bool pskMode: Engine.textMode === "PSK31" || Engine.textMode === "PSK63" || oliviaMode
    // Roadmap 327: SSTV, the fourth mode: its own view below the mode row.
    readonly property bool sstvMode: Engine.textMode === "SSTV"
    // Roadmap 468: JS8, its own view below the mode row.
    readonly property bool js8Mode: Engine.textMode === "JS8"

    component Choice: AppButton {
        property string key
        property var value
        objectName: "rtty_" + key + "_" + String(value).replace(".", "_")
        // The row's name is a Label above the buttons, which a screen reader
        // never ties to them: "Shift: 170 Hz", "Baud: 45.45", "Mark: 2125 Hz"
        // (shift and mark in Hz, as the receive line says them).
        Accessible.name: key === "shift" ? qsTr("%1: %2").arg(qsTr("Shift")).arg(value === 0 ? text : qsTr("%1 Hz").arg(text))
                       : key === "baud" ? qsTr("%1: %2").arg(qsTr("Baud")).arg(text)
                       : key === "mark" && value !== 0 ? qsTr("%1: %2").arg(qsTr("Mark")).arg(qsTr("%1 Hz").arg(text))
                       : text
        checked: rtty.r[key] === value
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.preferredHeight: Theme.touchTarget
        leftPadding: 2
        rightPadding: 2
        onClicked: Engine.setRtty(key, value)
    }

    // The keyboard mode: RTTY, or PSK31 / PSK63 (in DIGU, FT8 / FT4 off).
    Label {
        visible: !rtty.inPanel
        text: qsTr("Mode")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
    }
    RowLayout {
        visible: !rtty.inPanel
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: ["RTTY", "PSK31", "PSK63", "Olivia", "JS8", "SSTV"]
            AppButton {
                required property string modelData
                objectName: "textMode" + modelData
                Accessible.name: qsTr("%1: %2").arg(qsTr("Mode")).arg(text)
                text: modelData
                fitText: true  // a pixel smaller where it would be cut (544)
                checked: Engine.textMode === modelData
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 2
                rightPadding: 2
                onClicked: Engine.setTextMode(modelData)
                // Roadmap 466 (Ian Gilchrist VK1HF): a hold on Olivia opens
                // a short guide to its tones and bandwidths.
                onPressAndHold: if (modelData === "Olivia") oliviaGuide.open()
            }
        }
    }
    // Olivia's tones and bandwidth (the user's B, 2026-12-20: right under
    // Mode, as it changes to match the other station): the five most used.
    Label {
        visible: rtty.oliviaMode && !rtty.inPanel
        text: qsTr("Tones / bandwidth")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
    }
    RowLayout {
        visible: rtty.oliviaMode && !rtty.inPanel
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: ["8/250", "8/500", "16/500", "16/1000", "32/1000"]
            AppButton {
                required property string modelData
                objectName: "olivia_" + modelData.replace("/", "_")
                // Roadmap 466: what each is for, inside the button (no new
                // row; longer words did not fit a phone).
                readonly property var hints: ({ "8/250": qsTr("narrow"), "8/500": qsTr("common"), "16/500": qsTr("robust"),
                                                "16/1000": qsTr("fast"), "32/1000": qsTr("weak sig.") })
                text: modelData + "<br><span style='font-size:" + Math.round(Theme.smallFont * 0.8) + "px'>" + hints[modelData] + "</span>"
                Accessible.name: qsTr("Olivia %1: %2 tones in %3 Hz").arg(modelData)
                                 .arg(modelData.split("/")[0]).arg(modelData.split("/")[1])
                checked: rtty.k.mode === "Olivia " + modelData
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 2
                rightPadding: 2
                onClicked: Engine.setPsk("olivia", modelData)
            }
        }
        // Roadmap 466: fldigi's other standard combinations behind More,
        // which shows the one chosen there.
        AppButton {
            id: oliviaMoreButton
            objectName: "oliviaMore"
            readonly property var others: ["4/125", "4/250", "4/500", "4/1000", "4/2000", "8/125", "8/1000", "8/2000",
                                           "16/2000", "32/2000", "64/2000"]
            readonly property string chosen: String(rtty.k.mode || "").replace("Olivia ", "")
            readonly property bool otherChosen: others.indexOf(chosen) >= 0
            text: otherChosen ? chosen : qsTr("More")
            checked: otherChosen
            Accessible.name: qsTr("More Olivia tones and bandwidths")
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 2
            rightPadding: 2
            onClicked: oliviaMore.open()
            Popup {
                id: oliviaMore
                objectName: "oliviaMorePopup"
                // Opens upward, over the row above, so it is never cut off.
                y: -height - 4
                x: parent.width - width
                width: Math.min(340, rtty.width)
                padding: Theme.spacing
                background: Rectangle { color: Theme.surfaceRaised; radius: Theme.radius; border.color: Theme.textDim; border.width: 1; RealPaint {} }
                contentItem: GridLayout {
                    columns: 4
                    rowSpacing: 4
                    columnSpacing: 4
                    Repeater {
                        model: oliviaMoreButton.others
                        AppButton {
                            required property string modelData
                            objectName: "olivia_" + modelData.replace("/", "_")
                            text: modelData
                            Accessible.name: qsTr("Olivia %1: %2 tones in %3 Hz").arg(modelData)
                                             .arg(modelData.split("/")[0]).arg(modelData.split("/")[1])
                            checked: oliviaMoreButton.chosen === modelData
                            focusPolicy: Qt.NoFocus
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.touchTarget
                            leftPadding: 2
                            rightPadding: 2
                            onClicked: {
                                Engine.setPsk("olivia", modelData)
                                oliviaMore.close()
                            }
                        }
                    }
                }
            }
        }
    }
    // Roadmap 466: a hold on Olivia: a short guide to its combinations.
    Popup {
        id: oliviaGuide
        objectName: "oliviaGuide"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(380, parent ? parent.width - 24 : 360)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surfaceRaised; radius: Theme.radius; border.color: Theme.textDim; border.width: 1; RealPaint {} }
        contentItem: Label {
            wrapMode: Text.WordWrap
            color: Theme.text
            font.pixelSize: Theme.smallFont
            text: qsTr("<b>Olivia: tones / bandwidth</b><br>More tones: more robust but slower. More bandwidth: faster.<br>"
                       + "<b>8/500</b> is the one most used; <b>16/500</b> and <b>32/1000</b> for weak signals; "
                       + "<b>8/250</b> where the band is crowded; <b>16/1000</b> faster on a clear band; "
                       + "<b>More</b> has fldigi's other combinations.<br>"
                       + "Use what the other station sends: its trace's width on the waterfall shows the bandwidth.")
        }
    }
    SstvControls {
        visible: rtty.sstvMode && !rtty.inPanel
        Layout.fillWidth: true
    }
    Js8Panel {
        visible: rtty.js8Mode
        inPanel: rtty.inPanel
        Layout.fillWidth: true
    }
    // RTTY and PSK: all below.
    ColumnLayout {
    visible: !rtty.sstvMode && !rtty.js8Mode
    Layout.fillWidth: true
    spacing: rtty.spacing
    // Roadmap 452 (Ian Gilchrist VK1HF): the mode's customary frequency on
    // each band, as the FTx tab's dial-frequency buttons (by the IARU
    // region of the band plan chosen in Setup › App).
    Flow {
        objectName: "textBands"
        visible: !rtty.inPanel
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Engine.textFrequencies(Engine.textMode, Engine.bandPlan)
            delegate: AppButton {
                required property var modelData
                objectName: "textBand_" + modelData.band
                text: modelData.band
                Accessible.name: qsTr("%1 on %2, %3 MHz").arg(Engine.textMode).arg(modelData.band).arg(modelData.mhz.toFixed(3))
                checked: Math.abs(Engine.frequencyMhz - modelData.mhz) < 0.0005 && Engine.textModeActive
                width: Math.max(56, Theme.buttonWidth * 0.8)
                height: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.textTune(modelData.mhz)
            }
        }
    }
    // How RTTY is received: the radio's RTTY mode (lower sideband: the
    // standard, the shown frequency the mark), or AFSK in DIGL (lower
    // sideband) or DIGU (upper sideband, mark and space the other way round,
    // which the decoder follows). DIGL / DIGU stop FT8 / FT4 decoding.
    Label {
        visible: !rtty.inPanel && !rtty.pskMode
        text: qsTr("Receive in")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
    }
    RowLayout {
        visible: !rtty.inPanel && !rtty.pskMode
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: [{ via: "RTTY", label: qsTr("RTTY (LSB)") }, { via: "DIGL", label: qsTr("DIGL") },
                    { via: "DIGU", label: qsTr("DIGU (USB)") }]
            AppButton {
                required property var modelData
                objectName: "rttyVia" + modelData.via
                Accessible.name: qsTr("%1: %2").arg(qsTr("Receive in")).arg(text)
                text: modelData.label
                checked: rtty.r.via === modelData.via
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 2
                rightPadding: 2
                onClicked: Engine.setRttyVia(modelData.via)
            }
        }
    }
    Label {
        visible: !rtty.inPanel
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        text: rtty.oliviaMode
              ? (Engine.pskActive
                 ? qsTr("%1 in %2 (upper sideband): tap the middle of a signal on the display; the decoder finds it within the band's width, and text goes out on the same frequency. Both stations need the same tones and bandwidth.").arg(rtty.k.mode).arg(rtty.k.via)
                 : qsTr("Olivia runs in DIGU (FT8 / FT4 off): choose it again above if the slice left DIGU."))
              : rtty.pskMode
              ? (Engine.pskActive
                 ? qsTr("%1 in %2, as the standard (upper sideband): tap a signal on the display to receive it; AFC follows it, and text goes out on the same frequency.").arg(rtty.k.mode).arg(rtty.k.via)
                 : qsTr("%1 runs in DIGU (FT8 / FT4 off): choose it again above if the slice left DIGU.").arg(rtty.k.mode))
              : rtty.r.via === "DIGU"
              ? qsTr("DIGU: AFSK on the upper sideband, where the mark is the upper tone (mark %1 Hz, space %2 Hz); the decoder follows.").arg(rtty.r.markTone).arg(rtty.r.spaceTone)
              : rtty.r.via === "DIGL"
              ? qsTr("DIGL: AFSK on the lower sideband (mark %1 Hz, space %2 Hz), as the standard.").arg(rtty.r.markTone).arg(rtty.r.spaceTone)
              : rtty.r.via === "RTTY"
              ? qsTr("The radio's RTTY mode: lower sideband, the shown frequency is the mark (the standard).")
              : qsTr("Not receiving RTTY now. RTTY (LSB) is the standard; DIGL and DIGU are for AFSK, as many logging programs send it.")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
        wrapMode: Text.WordWrap
    }
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            // Its long text must not widen the panel (rows of buttons past
            // its edge, and a layout that never settled).
            Layout.preferredWidth: 1
            text: Engine.textTransmitting ? qsTr("Transmitting %1…").arg(Engine.textMode)
                  : !Engine.rttyDecoderEnabled ? qsTr("Decoding is off.")
                  : rtty.oliviaMode
                  ? (!Engine.pskActive ? qsTr("Decoding starts when %1 is chosen above.").arg(rtty.k.mode)
                     : rtty.k.locked ? qsTr("Receiving at %1 Hz (%2 MHz), S/N %3").arg(Math.round(rtty.k.trackedHz))
                                           .arg(rtty.k.carrierMhz.toFixed(6)).arg((rtty.k.snr || 0).toFixed(1))
                     : qsTr("Listening at %1 Hz (%2 MHz): tap the middle of an Olivia signal on the display.").arg(Math.round(rtty.k.trackedHz))
                           .arg(rtty.k.carrierMhz.toFixed(6)))
                  : rtty.pskMode
                  ? (!Engine.pskActive ? qsTr("Decoding starts when %1 is chosen above.").arg(rtty.k.mode)
                     : rtty.k.locked ? qsTr("Receiving at %1 Hz (%2 MHz), quality %3 %").arg(Math.round(rtty.k.trackedHz))
                                           .arg(rtty.k.carrierMhz.toFixed(6)).arg(rtty.k.quality)
                     : qsTr("Listening at %1 Hz (%2 MHz): tap a PSK signal on the display.").arg(Math.round(rtty.k.trackedHz))
                           .arg(rtty.k.carrierMhz.toFixed(6)))
                  : !Engine.rttyActive ? qsTr("Decoding starts when RTTY is chosen above.")
                  : rtty.r.locked ? qsTr("Locked on, SNR %1 dB").arg(rtty.r.snr)
                  : qsTr("Listening in %1 (mark %2 Hz, space %3 Hz): tap the signal on the display, or Autotune.")
                        .arg(rtty.r.via).arg(rtty.r.markTone).arg(rtty.r.spaceTone)
            color: Engine.textTransmitting ? Theme.transmit
                   : (rtty.pskMode ? rtty.k.locked && Engine.pskActive : rtty.r.locked && Engine.rttyActive) ? Theme.accent
                   : Theme.textDim
            font.pixelSize: Theme.smallFont
            wrapMode: Text.WordWrap
        }
        AppButton {
            visible: !rtty.inPanel
            objectName: "rttyDecode"
            text: Engine.rttyDecoderEnabled ? qsTr("Decode on") : qsTr("Decode off")
            checked: Engine.rttyDecoderEnabled
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.rttyDecoderEnabled = !Engine.rttyDecoderEnabled
        }
    }
    // The text so far, the newest kept in sight at the bottom: a fixed
    // height, its width not from the text.
    FontMetrics {
        id: rttyLine
        font.family: "monospace"
        font.pixelSize: Theme.px(14)
    }
    Flickable {
        id: rttyText
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.preferredHeight: 6 * rttyLine.height + 8
        clip: true
        contentWidth: width
        contentHeight: rttyTextLabel.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        readonly property bool overflows: contentHeight > height + 1
        ScrollBar.vertical: AppScrollBar { policy: rttyText.overflows ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        Label {
            id: rttyTextLabel
            width: rttyText.width - 12
            text: Engine.rttyDecodedText.length > 0 ? Engine.rttyDecodedText : qsTr("Nothing decoded yet.")
            color: Engine.rttyDecodedText.length > 0 ? Theme.text : Theme.textDim
            font: rttyLine.font
            wrapMode: Text.WrapAnywhere
            onTextChanged: Qt.callLater(() => rttyText.contentY = Math.max(0, rttyText.contentHeight - rttyText.height))
        }
    }
    // Narrower buttons before a row wider than the tab: RSID and Text at top
    // made it wider than an iPad's pinned column (roadmap 544).
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            visible: !rtty.pskMode
            objectName: "rttyAutotune"
            text: qsTr("Autotune")
            enabled: Engine.rttyActive
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.rttyAutotune()
        }
        // PSK: AFC follows a drifting signal (within 25 Hz of the tap).
        AppButton {
            // Olivia's decoder finds the signal by itself (no AFC to set).
            visible: rtty.pskMode && !rtty.oliviaMode
            objectName: "pskAfc"
            text: qsTr("AFC")
            checked: rtty.k.afc
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.setPsk("afc", !checked)
        }
        // Noise's letters held back between transmissions.
        AppButton {
            objectName: "rttySquelch"
            text: qsTr("Squelch")
            checked: rtty.r.squelch
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.setRtty("squelch", !checked)
        }
        // Roadmap 467 (Ian Gilchrist VK1HF): fldigi's RSID: on, the app
        // listens for the identifier a station sends before its text, goes
        // to its mode and centre and says so on the text line, and sends one
        // before each transmission of its own.
        AppButton {
            objectName: "rttyRsid"
            text: qsTr("RSID")
            checked: !!rtty.r.rsid
            Accessible.name: qsTr("RSID: hear and send fldigi's mode identifier")
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.setRtty("rsid", !checked)
        }
        // Roadmap 465 (Ian Gilchrist VK1HF; the user's A, 2026-12-22): the
        // text line at the spectrum's top, left of RF GAIN, instead of over
        // the waterfall's newest lines (CW's text line too). A phone on its
        // side keeps it between the buttons: its spectrum is too low.
        AppButton {
            objectName: "rttyTextAtTop"
            text: qsTr("Text at top")
            checked: !!rtty.r.textAtTop
            Accessible.name: qsTr("Decoded text at the top of the spectrum")
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.setRtty("textAtTop", !checked)
        }
        Item { Layout.fillWidth: true }
        AppButton {
            objectName: "rttyClear"
            text: qsTr("Clear")
            Layout.preferredHeight: Theme.touchTarget
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: implicitContentWidth + leftPadding + rightPadding
            onClicked: Engine.clearRttyText()
        }
    }
    // ---- Operating (the tab) ----
    // The station being worked: the Log tab's Call (the same call, as on the
    // CW tab); the calls the text holds (after DE, or twice) as buttons, one
    // tap picks; the pick shows first, ✕ clears it.
    RowLayout {
        id: workedRow
        visible: !rtty.inPanel
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("Call")
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
        }
        AppButton {
            visible: Engine.workedCall.length > 0
            objectName: "textWorkedCall"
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
            id: heardCalls
            model: Engine.textCalls.filter(c => c !== Engine.workedCall).slice(0, workedRow.width >= 420 ? 3 : 2)
            delegate: AppButton {
                required property string modelData
                objectName: "textHeard_" + modelData
                text: modelData
                font.family: "monospace"
                focusPolicy: Qt.NoFocus
                Layout.preferredWidth: Math.max(implicitWidth + 12, 76)
                onClicked: Engine.workedCall = modelData
            }
        }
        Label {
            visible: Engine.workedCall.length === 0 && heardCalls.count === 0
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: qsTr("Calls heard show here; or type one on the Log tab.")
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
        }
        Item { Layout.fillWidth: true; visible: Engine.workedCall.length > 0 || heardCalls.count > 0 }
    }
    // Macros (F1-F8 on a keyboard): tap sends, press and hold edits.
    GridLayout {
        visible: !rtty.inPanel
        Layout.fillWidth: true
        columns: 4
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: Engine.textMacros
            delegate: AppButton {
                required property int index
                required property var modelData
                objectName: "textMacro" + index
                text: modelData.label.length > 0 ? modelData.label : "F" + (index + 1)
                enabled: Engine.textModeActive
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 2
                rightPadding: 2
                onClicked: Engine.sendTextMacro(index)
                // Roadmap 229: the hold's edit said to a screen reader.
                Accessible.description: qsTr("hold to edit")
                onPressAndHold: {
                    macroEditor.index = index
                    macroEditor.label = modelData.label
                    macroEditor.text = modelData.text
                    macroEditor.open()
                }
            }
        }
    }
    // Typed text: Send (or Return) sends the line; sent while text is
    // going out, it follows without unkeying. Stop (or Esc) stops at once.
    RowLayout {
        visible: !rtty.inPanel
        Layout.fillWidth: true
        spacing: 4
        LongField {
            id: textToSend
            objectName: "textToSend"
            Accessible.name: qsTr("%1 text to send").arg(Engine.textMode)
            Layout.fillWidth: true
            placeholderText: qsTr("Text to send")
            // RTTY has capitals only; PSK has both cases.
            inputMethodHints: rtty.pskMode ? Qt.ImhNoPredictiveText : Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            font.pixelSize: Theme.px(16)
            // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
            EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
            onAccepted: sendButton.clicked()
            // F1-F8 (or ⌘ / Ctrl with 1-8) and Esc work while typing too.
            Keys.onPressed: (event) => {
                if (event.key >= Qt.Key_F1 && event.key <= Qt.Key_F8) {
                    Engine.sendTextMacro(event.key - Qt.Key_F1)
                    event.accepted = true
                } else if ((event.modifiers & Qt.ControlModifier) && event.key >= Qt.Key_1 && event.key <= Qt.Key_8) {
                    Engine.sendTextMacro(event.key - Qt.Key_1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Escape) {
                    Engine.stopTextTx()
                    event.accepted = true
                }
            }
        }
        AppButton {
            id: sendButton
            objectName: "textSend"
            text: qsTr("Send")
            enabled: Engine.textModeActive && textToSend.text.trim().length > 0
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: {
                if (Engine.sendText(textToSend.text + "\n"))
                    textToSend.text = ""
            }
        }
        AppButton {
            objectName: "textStop"
            text: qsTr("Stop")
            enabled: Engine.textTransmitting
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.stopTextTx()
        }
    }
    // Into the log as RTTY on the signal's mark, or PSK31 / PSK63 on its
    // carrier (599 both ways; the Log tab for anything more).
    AppButton {
        visible: !rtty.inPanel
        objectName: "textLog"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        text: Engine.workedCall.length > 0 ? qsTr("Log %1").arg(Engine.workedCall) : qsTr("Log QSO")
        enabled: Engine.workedCall.length >= 3
        focusPolicy: Qt.NoFocus
        onClicked: {
            if (Engine.logQso({ call: Engine.workedCall, rstSent: "599", rstRcvd: "599", timeOn: Engine.workedCallTimeOn() }))
                Engine.workedCall = ""
        }
    }

    // PSK's carrier by hand (a tap is a finger wide; AFC does the last
    // hertz): 10 Hz a step.
    Label { visible: rtty.pskMode; text: rtty.oliviaMode ? qsTr("Centre") : qsTr("Carrier"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
    RowLayout {
        visible: rtty.pskMode
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            objectName: "pskCarrierDown"
            text: "−10"
            Accessible.name: qsTr("Carrier 10 Hz down")
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.setPsk("carrier", Math.round(rtty.oliviaMode ? rtty.k.carrierHz : rtty.k.trackedHz) - 10)
        }
        // Roadmap 464 (Ian Gilchrist VK1HF): the centre (Olivia) or the
        // carrier (PSK) as a field: a tap types it in hertz.
        AppButton {
            objectName: "pskCarrierField"
            Layout.fillWidth: true
            Layout.preferredWidth: 2
            Layout.preferredHeight: Theme.touchTarget
            // Olivia's centre as set (its decoder's offset shows above).
            text: qsTr("%1 Hz").arg(Math.round(rtty.oliviaMode ? rtty.k.carrierHz : rtty.k.trackedHz))
            Accessible.name: rtty.oliviaMode ? qsTr("Centre %1, tap to type it").arg(text) : qsTr("Carrier %1, tap to type it").arg(text)
            font.pixelSize: Theme.px(16)
            focusPolicy: Qt.NoFocus
            onClicked: hzEditor.ask(rtty.oliviaMode ? qsTr("Olivia's centre") : qsTr("PSK carrier"),
                                    Math.round(rtty.oliviaMode ? rtty.k.carrierHz : rtty.k.trackedHz))
        }
        AppButton {
            objectName: "pskCarrierUp"
            text: "+10"
            Accessible.name: qsTr("Carrier 10 Hz up")
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.setPsk("carrier", Math.round(rtty.oliviaMode ? rtty.k.carrierHz : rtty.k.trackedHz) + 10)
        }
        // Olivia: the decoder keeps to the centre typed (PSK's lock is AFC
        // off, so it needs no button of its own).
        AppButton {
            visible: rtty.oliviaMode
            objectName: "oliviaLock"
            text: qsTr("Lock")
            checked: !!rtty.k.lock
            Accessible.name: qsTr("Keep Olivia's decoder on the centre")
            Layout.preferredHeight: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setPsk("lock", !checked)
        }
    }
    HzEditor {
        id: hzEditor
        from: 200
        to: 3000
        onApplied: (hz) => Engine.setPsk("carrier", hz)
    }
    // As the notch panel: each row's name over it, the buttons sharing the
    // width alike.
    Label { visible: !rtty.pskMode; text: qsTr("Shift"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
    RowLayout {
        visible: !rtty.pskMode
        Layout.fillWidth: true
        spacing: 4
        Choice { key: "shift"; value: 0; text: qsTr("Auto") }
        Choice { key: "shift"; value: 170; text: "170" }
        Choice { key: "shift"; value: 425; text: "425" }
        Choice { key: "shift"; value: 850; text: "850" }
    }
    Label { visible: !rtty.pskMode; text: qsTr("Speed and mark"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
    RowLayout {
        visible: !rtty.pskMode
        Layout.fillWidth: true
        spacing: 4
        Choice { key: "baud"; value: 45.45; text: "45.45" }
        Choice { key: "baud"; value: 50; text: "50" }
        Choice { key: "baud"; value: 75; text: "75" }
        AppButton {
            objectName: "rttyReverse"
            text: qsTr("Reverse")
            checked: rtty.r.reverse
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 2
            rightPadding: 2
            onClicked: Engine.setRtty("reverse", !checked)
        }
    }
    RowLayout {
        visible: !rtty.pskMode
        Layout.fillWidth: true
        spacing: 4
        Choice { key: "mark"; value: 0; text: qsTr("Mark auto") }
        Choice { key: "mark"; value: 2125; text: "2125" }
        Choice { key: "mark"; value: 1275; text: "1275" }
    }
    Label {
        visible: !rtty.inPanel
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        text: (rtty.pskMode
               ? qsTr("Macros and the text field transmit %1 from this slice, which must be the TX slice, at the FTx tab's TX level, on the frequency received (keep the ALC at zero).").arg(rtty.k.mode)
               : qsTr("Macros and the text field transmit RTTY from this slice, which must be the TX slice, at the FTx tab's TX level; the mark always the higher radio frequency."))
              + " " + qsTr("In a macro {CALL} is your call, {HIS} the call being worked, {NAME} its name from the lookup, {RST} 599, {GRID} your locator. The text also runs along the top of the waterfall; a tap on it opens the receive settings over the display.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    }

    // Edits one macro.
    TextMacroEditor {
        id: macroEditor
        objectName: "macroEditor"
    }
}
