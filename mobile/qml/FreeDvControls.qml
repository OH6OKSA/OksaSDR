import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// FreeDV in the app: RADE digital voice (the slice in DIGU / DIGL, decoded
// speech to the speaker, PTT through the RADE encoder), FreeDV Reporter
// (qso.freedv.org) reporting this station, and the stations it lists; a tap
// on one tunes there, as the desktop's FreeDV Reporter window.
ColumnLayout {
    id: fdv
    spacing: Theme.spacing / 2
    // Read once for all the rows at each update.
    readonly property var stations: Engine.freedvStations
    // The list's two colours, the operator's own (roadmap 570).
    readonly property color txColour: Engine.uiColours.freedvTx || Theme.transmit
    readonly property color hearsColour: Engine.uiColours.freedvHears || Theme.good
    property bool voiceOpen: false

    // The list is fetched only while a FreeDV tab shows; the drawer's and
    // the pinned panel's report apart, each once.
    property bool reportedShown: false
    function reportShown(shown) {
        if (shown !== reportedShown) {
            reportedShown = shown
            Engine.freedvViewer(shown)
        }
    }
    onVisibleChanged: reportShown(visible)
    Component.onCompleted: reportShown(visible)
    Component.onDestruction: reportShown(false)

    // ---- RADE digital voice ----
    Label {
        text: qsTr("RADE digital voice")
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
    }
    Label {
        visible: !Engine.radeAvailable
        Layout.fillWidth: true
        text: qsTr("RADE is not in this build.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        visible: Engine.radeAvailable
        Layout.fillWidth: true
        AppButton {
            objectName: "radeButton"
            text: qsTr("RADE")
            checked: Engine.rade
            enabled: Engine.connectionState === "connected"
            Layout.preferredWidth: 80
            focusPolicy: Qt.NoFocus
            onClicked: Engine.rade = !Engine.rade
        }
        // Roadmap 251 (Wolfgang DJ3CW, Scott W5SLS): RADE's version in its
        // own button, a tap for the other: V2 (FreeDV 3.0) or V1 (FreeDV
        // 2.4 and other apps); they do not hear each other.
        AppButton {
            objectName: "radeVersion"
            text: Engine.radeVersion
            Accessible.name: qsTr("RADE version: %1").arg(Engine.radeVersion)
            Layout.preferredWidth: implicitWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.radeVersion = Engine.radeVersion === "V2" ? "V1" : "V2"
        }
        ColumnLayout {
          Layout.fillWidth: true
          spacing: 2
          Label {
            Layout.fillWidth: true
            text: {
                const r = Engine.radeStatus
                if (!r.active)
                    return Engine.radeVersion === "V2"
                        ? qsTr("RADE V2 (FreeDV 3.0): PTT as usual, DIGU on all bands. Tap for V1 (FreeDV 2.4).")
                        : qsTr("RADE V1 (FreeDV 2.4, other apps): PTT as usual, DIGU / DIGL by band. Tap for V2.")
                let line = r.synced ? qsTr("Synced, SNR %1 dB").arg(r.snr) : qsTr("Listening for RADE %1…").arg(r.version)
                // V2 hears only +/-31 Hz off: which way to tune.
                if (!r.synced && r.mistune > 0)
                    line = qsTr("RADE V2 heard above: tune up ▲")
                else if (!r.synced && r.mistune < 0)
                    line = qsTr("RADE V2 heard below: tune down ▼")
                if (r.callsign)
                    line += " · " + qsTr("last: %1").arg(r.callsign)
                return line
            }
            color: Engine.radeStatus.synced ? Theme.good : Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
          }
          // How well the others hear this station (roadmap 547).
          Label {
            objectName: "freedvHeardBy"
            Layout.fillWidth: true
            visible: text.length > 0
            text: Engine.freedvHeardBy.length === 0 ? "" : qsTr("Heard by %1").arg(Engine.freedvHeardBy.map(
                      h => qsTr("%1 %2 dB").arg(h.call).arg(h.snr) + (h.agoMin > 0 ? ", " + qsTr("%1 min ago").arg(h.agoMin) : "")).join(" · "))
            color: Theme.good
            font.pixelSize: Theme.px(14)
            font.bold: true
            wrapMode: Text.WordWrap
          }
        }
    }

    // The microphone on its way to RADE's encoder (roadmap 571, Stefan
    // DF6VI): RADE takes it past the radio's EQ and the app's own voice
    // chain, so a voice with too much bass is mended here.
    RowLayout {
        visible: Engine.radeAvailable
        Layout.fillWidth: true
        Label { text: qsTr("Microphone"); color: Theme.text; font.pixelSize: Theme.px(15) }
        Label {
            objectName: "radeVoiceNow"
            function db(v) { return v > 0 ? "+" + v : v < 0 ? "−" + -v : "0" }
            readonly property var v: Engine.radeVoice
            Layout.fillWidth: true
            text: v.lowCut === 0 && v.bass === 0 && v.treble === 0
                  ? qsTr("as it comes, for RADE")
                  : (v.lowCut > 0 ? qsTr("Low cut %1 Hz").arg(v.lowCut) : qsTr("Low cut off"))
                    + " · " + qsTr("Bass %1 dB").arg(db(v.bass)) + " · " + qsTr("Treble %1 dB").arg(db(v.treble))
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "radeVoiceChange"
            text: fdv.voiceOpen ? qsTr("Done") : qsTr("Change")
            Accessible.name: qsTr("%1: %2").arg(qsTr("Microphone for RADE")).arg(text)
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: fdv.voiceOpen = !fdv.voiceOpen
        }
    }
    Repeater {
        model: Engine.radeAvailable && fdv.voiceOpen
               ? [{ k: "lowCut", n: qsTr("Low cut"), from: 0, to: 300, step: 10, unit: " Hz" },
                  { k: "bass", n: qsTr("Bass"), from: -12, to: 12, step: 1, unit: " dB" },
                  { k: "treble", n: qsTr("Treble"), from: -12, to: 12, step: 1, unit: " dB" }] : []
        RowLayout {
            id: voiceRow
            required property var modelData
            readonly property int now: Engine.radeVoice[modelData.k] || 0
            function said(v) {
                const n = Math.round(v)
                return modelData.k === "lowCut" ? (n > 0 ? n + " Hz" : qsTr("Off"))
                                                : (n > 0 ? "+" + n : n < 0 ? "−" + -n : "0") + " dB"
            }
            Layout.fillWidth: true
            Label { text: voiceRow.modelData.n; color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.preferredWidth: Theme.px(64) }
            FineSlider {
                id: voiceSlider
                objectName: "radeVoice_" + voiceRow.modelData.k
                Layout.fillWidth: true
                accessibleName: voiceRow.modelData.n
                from: voiceRow.modelData.from
                to: voiceRow.modelData.to
                stepSize: voiceRow.modelData.step
                value: voiceRow.now
                valueText: voiceRow.said(shown)
                onMoved: (v) => Engine.setRadeVoice(voiceRow.modelData.k, Math.round(v))
            }
            Label {
                text: voiceRow.said(voiceSlider.shown)
                color: Theme.text
                font.pixelSize: Theme.px(14)
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: Theme.px(56)
                Accessible.ignored: true
            }
        }
    }
    Label {
        visible: Engine.radeAvailable && fdv.voiceOpen
        Layout.fillWidth: true
        text: qsTr("Only for RADE: its audio does not pass the radio's EQ or eSSB. Mic level is on the TX tab.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- FreeDV Reporter: this station on qso.freedv.org (off by default) ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        Label {
            text: qsTr("Report to FreeDV Reporter")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "freedvReporterOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to FreeDV Reporter")).arg(text)
            text: qsTr("Off")
            checked: !Engine.freedvReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.freedvReporter = false
        }
        AppButton {
            objectName: "freedvReporterOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to FreeDV Reporter")).arg(text)
            text: qsTr("On")
            checked: Engine.freedvReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.freedvReporter = true
        }
    }
    Label {
        objectName: "freedvStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: Engine.freedvStatus
        color: Engine.freedvLive ? Theme.good : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    LongField {
        Accessible.name: qsTr("FreeDV Reporter message")
        objectName: "freedvMessage"
        visible: Engine.freedvReporter
        Layout.fillWidth: true
        placeholderText: qsTr("Message shown there (optional)")
        text: Engine.freedvMessage
        maximumLength: 80
        font.pixelSize: Theme.px(14)
        onEditingFinished: Engine.freedvMessage = text
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("While RADE is on, your callsign, grid, frequency, when you transmit and the stations you hear (callsign and SNR) go to qso.freedv.org, as FreeDV does.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Stations on FreeDV Reporter: transmitting now first, then the
    // most recently on the air ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        spacing: 4
        Label {
            text: qsTr("Stations (%1)").arg(fdv.stations.length)
            Accessible.role: Accessible.Heading
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
        }
        // What the arrows, colours and buttons mean (the user, 2026-12-28).
        AppButton {
            objectName: "freedvGuide"
            Accessible.name: qsTr("What the arrows and colours mean")
            text: "?"
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 34
            onClicked: guide.open()
        }
        Item { Layout.fillWidth: true }
        // Which stations, and in the callsigns' order (roadmap 543).
        Repeater {
            model: [["freq", qsTr("My freq")], ["band", qsTr("This band")], ["all", qsTr("All bands")]]
            AppButton {
                required property var modelData
                objectName: "freedvShow_" + modelData[0]
                Accessible.name: qsTr("%1: %2").arg(qsTr("Stations")).arg(text)
                text: modelData[1]
                checked: Engine.freedvShow === modelData[0]
                fitText: true
                // On the narrowest phone they give way, not the panel's edge.
                Layout.fillWidth: true
                Layout.minimumWidth: 40
                Layout.maximumWidth: Math.ceil(implicitWidth)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.freedvShow = modelData[0]
            }
        }
    }
    // Where the active ones are, and beside it which are listed and in what
    // order (roadmap 589, Larry W9FLA).
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        FreeDvWhere {
            Layout.fillWidth: true
            visible: Engine.freedvActivity.lower !== undefined
            activity: Engine.freedvActivity
        }
        ColumnLayout {
            spacing: 4
            AppButton {
                objectName: "freedvNow"
                Accessible.name: qsTr("Only the stations active now")
                Accessible.description: qsTr("On the air, hearing someone, or on the air within five minutes")
                text: qsTr("Now")
                checked: Engine.freedvNow
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                onClicked: Engine.freedvNow = !Engine.freedvNow
            }
            // Their order, a tap for the next (roadmap 545, Stefan DF6VI).
            AppButton {
                objectName: "freedvOrder"
                readonly property var orders: ({ air: qsTr("On air"), call: qsTr("A–Z"), near: qsTr("Nearest") })
                Accessible.name: qsTr("Order: %1").arg(text)
                text: orders[Engine.freedvOrder] || orders.air
                fitText: true
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                onClicked: Engine.freedvOrder = Engine.freedvOrder === "air" ? "call" : Engine.freedvOrder === "call" ? "near" : "air"
            }
        }
    }
    GuideBox {
        id: guide
        objectName: "freedvGuideBox"
        title: qsTr("FreeDV stations")
        rows: [{ h: qsTr("Where the others are") },
               { m: "◀  ▶", t: qsTr("Lower and Higher: on this band, below and above your frequency.") },
               { m: "▲  ▼", t: qsTr("Higher bands and Lower bands: on the other bands.") },
               { m: "▶ 3", t: qsTr("The number: how many are active. Active is transmitting, hearing someone, or on the air within five minutes. A tap tunes to the nearest one. It never transmits.") },
               { m: "0", none: true, t: qsTr("Nobody active that way.") },
               { m: qsTr("1–4"), c: Engine.uiColours.freedvFew || Theme.good, t: qsTr("A few active stations.") },
               { m: qsTr("5–9"), c: Engine.uiColours.freedvSome || "#f5c518", t: qsTr("Busy.") },
               { m: qsTr("10 +"), c: Engine.uiColours.freedvMany || Theme.transmit, t: qsTr("Very busy.") },
               { h: qsTr("The list") },
               { m: qsTr("Transmits now"), c: fdv.txColour, t: qsTr("Is on the air at this moment.") },
               { m: qsTr("Hears someone"), c: fdv.hearsColour, t: qsTr("Receives a station now; the row tells whom and how well.") },
               { m: qsTr("Now"), t: qsTr("Lists only the active ones.") },
               { m: qsTr("My freq"), t: qsTr("Whom to list: those on your frequency, on this band or on all bands.") },
               { m: qsTr("On air"), t: qsTr("The order. A tap changes it: on air latest, A–Z, nearest.") },
               { h: qsTr("To change a colour, tap it under the arrows.") }]
    }
    // What the rows' colours mean; a tap changes one (roadmap 570).
    ColourLegend {
        visible: fdv.stations.length > 0
        entries: [{ k: "freedvTx", n: qsTr("Transmits now"), c: fdv.txColour },
                  { k: "freedvHears", n: qsTr("Hears someone now"), c: fdv.hearsColour },
                  { k: "freedvFew", n: qsTr("1–4"), c: Engine.uiColours.freedvFew || Theme.good },
                  { k: "freedvSome", n: qsTr("5–9"), c: Engine.uiColours.freedvSome || "#f5c518" },
                  { k: "freedvMany", n: qsTr("10 +"), c: Engine.uiColours.freedvMany || Theme.transmit }]
    }
    Label {
        visible: fdv.stations.length === 0
        Layout.fillWidth: true
        text: Engine.freedvNow ? qsTr("Nobody active here within five minutes. Now off shows the rest.")
              : Engine.freedvShow === "all" ? qsTr("No stations on FreeDV Reporter right now.")
              : Engine.freedvShow === "freq" ? qsTr("No stations on your frequency right now; This band shows more.")
                                             : qsTr("No stations on this band right now; All bands shows the rest.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Repeater {
        // By number, not by the list itself: that made every row anew at each
        // update (twice a second on a busy server), and a press and hold never
        // lasted long enough to open the card.
        model: fdv.stations.length
        delegate: Rectangle {
            id: station
            required property int index
            readonly property var modelData: fdv.stations[index] || ({ callsign: "", mhz: 0 })
            // The station under the finger when it went down: the rows can
            // change places before it is lifted.
            property var held: modelData
            objectName: "freedvRow" + index
            // A right click on a Mac too (RightClick.h, iOS).
            readonly property bool takesRightClick: true
            Layout.fillWidth: true
            implicitHeight: rows.implicitHeight + 12
            radius: Theme.radius
            // Transmitting now in red, hearing someone now in green (or the
            // operator's colours); this station outlined.
            color: modelData.tx ? Qt.alpha(fdv.txColour, 0.25)
                 : modelData.hears ? Qt.alpha(fdv.hearsColour, 0.25) : Qt.alpha(Theme.text, 0.06)
            border.color: modelData.you ? Theme.accent : "transparent"
            border.width: modelData.you ? 1 : 0
            // One button for VoiceOver and TalkBack (a TapHandler gives the
            // row no role or action): the row's lines in one name, with
            // "transmitting" for what only the red says, and a double tap
            // tuning as a tap does.
            Accessible.role: Accessible.Button
            Accessible.name: [modelData.callsign + (modelData.you ? qsTr(", you") : ""),
                              qsTr("%1 MHz").arg(Theme.shortMhz(modelData.mhz)),
                              modelData.tx ? qsTr("transmitting")
                                  : modelData.txAgoMin !== undefined
                                    ? (modelData.txAgoMin < 1 ? qsTr("TX just now") : qsTr("TX %1 min ago").arg(modelData.txAgoMin))
                                  : (modelData.rxOnly ? qsTr("receive only") : ""),
                              modelData.grid || "",
                              modelData.km !== undefined ? Theme.distance(modelData.km) : "",
                              modelData.mode || "",
                              modelData.heard ? qsTr("hears %1 (%2 dB)").arg(modelData.heard).arg(modelData.snr) : "",
                              modelData.message || ""]
                             .filter(s => s && s.length > 0).join(", ")
            Accessible.description: qsTr("Tunes there")
            Accessible.onPressAction: if (Engine.connectionState === "connected") Engine.freedvTune(station.modelData.mhz, station.modelData.mode || "")
            ColumnLayout {
                id: rows
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        Accessible.ignored: true
                        text: station.modelData.callsign + (station.modelData.you ? " " + qsTr("(you)") : "")
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        font.bold: true
                    }
                    Label {
                        Accessible.ignored: true
                        Layout.fillWidth: true
                        text: [station.modelData.grid,
                               station.modelData.km !== undefined ? Theme.distance(station.modelData.km) : ""]
                              .filter(s => s && s.length > 0).join(" · ")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        elide: Text.ElideRight
                    }
                    Label {
                        Accessible.ignored: true
                        text: Theme.shortMhz(station.modelData.mhz)
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        font.family: "monospace"
                    }
                }
                Label {
                    Accessible.ignored: true
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: [station.modelData.tx ? qsTr("TX now")
                               : station.modelData.txAgoMin !== undefined
                                 ? (station.modelData.txAgoMin < 1 ? qsTr("TX just now") : qsTr("TX %1 min ago").arg(station.modelData.txAgoMin))
                               : (station.modelData.rxOnly ? qsTr("receive only") : ""),
                           station.modelData.mode || "",
                           station.modelData.heard ? qsTr("hears %1 (%2 dB)").arg(station.modelData.heard).arg(station.modelData.snr) : "",
                           station.modelData.asked || "",
                           station.modelData.message || ""]
                          .filter(s => s.length > 0).join(" · ")
                    color: station.modelData.tx ? fdv.txColour : station.modelData.hears ? fdv.hearsColour : Theme.textDim
                    font.pixelSize: Theme.px(12)
                    wrapMode: Text.WordWrap
                }
            }
            // A tap tunes there (RADE on for a RADE station).
            TapHandler {
                enabled: Engine.connectionState === "connected"
                onPressedChanged: if (pressed) station.held = station.modelData
                onTapped: Engine.freedvTune(station.held.mhz, station.held.mode || "")
                onLongPressed: askCard.openFor(station)
            }
            // The mouse's right button as a press and hold (as 533).
            TapHandler {
                acceptedButtons: Qt.RightButton
                onPressedChanged: if (pressed) station.held = station.modelData
                onTapped: askCard.openFor(station)
            }
        }
    }

    // A press and hold on a station (roadmap 543): who it is, as the FTx
    // tab's card says it, and Request QSY, as FreeDV's own program has it:
    // the station is asked over the net to this frequency. One that is here
    // already needs no asking: the contact goes into the log from the same
    // place (Sloan Davis N3UPS).
    Popup {
        id: askCard
        objectName: "freedvCard"
        parent: Overlay.overlay
        modal: true
        dim: false
        padding: Theme.spacing
        property var row: ({})
        property string call: ""
        property string blocked: ""
        readonly property var info: Engine.stationInfo.call === call ? Engine.stationInfo : ({})
        readonly property real roomWidth: parent ? parent.width : 0
        onRoomWidthChanged: close()
        onClosed: call = ""
        // On this radio's frequency, and not this station itself.
        readonly property bool here: call.length > 0 && !row.you && Math.abs((row.mhz || 0) - Engine.freedvMhz) < 0.0005
        property var logged: ({})
        // The lookup of a name can hold a contact back for some seconds.
        property bool logging: false
        function checkLogged() {
            logged = call.length > 0 ? Engine.workedInfo(call) : ({})
            if ((logged.nowTime || "").length > 0) logging = false
        }
        function logIt() {
            logging = Engine.logQso({
                call: call, rstSent: "59", rstRcvd: "59", comment: "", grid: row.grid || "",
                freqMhz: Engine.freedvMhz, adifMode: "DIGITALVOICE", adifSubmode: "FREEDV",
                sig: "", sigInfo: "", mySig: Engine.mySig, mySigInfo: Engine.mySig.length > 0 ? Engine.myRef : ""
            })
            Engine.haptic("step")
            checkLogged()
        }
        Connections {
            target: Engine
            enabled: askCard.opened
            function onQsoLogChanged() { askCard.checkLogged() }
        }
        Timer { running: askCard.logging; interval: 9000; onTriggered: { askCard.logging = false; askCard.checkLogged() } }
        function openFor(r) {
            row = r.held; call = row.callsign
            if (call.length === 0) return
            blocked = row.you ? qsTr("This station.") : Engine.freedvAskBlocked(row.sid)
            Engine.haptic("step")
            Engine.lookupStation(call)
            logging = false
            checkLogged()
            const p = r.mapToItem(Overlay.overlay, 0, 0)
            width = Math.min(360, r.width)
            x = p.x + (r.width - width) / 2
            y = Qt.binding(() => p.y + r.height + 4 + height <= Overlay.overlay.height - 8 ? p.y + r.height + 4
                                                                                           : Math.max(8, p.y - height - 4))
            open()
        }
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 1; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                Label { text: askCard.call; color: Theme.text; font.pixelSize: Theme.px(20); font.bold: true; Layout.fillWidth: true }
                Label {
                    text: askCard.row.mhz ? Theme.shortMhz(askCard.row.mhz) + (askCard.row.mode ? " · " + askCard.row.mode : "") : ""
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                }
            }
            Label {
                Layout.fillWidth: true
                text: [askCard.info.name || "", askCard.info.qth || askCard.info.country || ""].filter(s => s.length > 0).join(" · ")
                visible: text.length > 0
                color: Theme.text
                font.pixelSize: Theme.px(14)
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                text: [askCard.row.grid || "", askCard.row.km !== undefined ? Theme.distance(askCard.row.km) : "", askCard.row.asked || ""]
                      .filter(s => s.length > 0).join(" · ")
                visible: text.length > 0
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.WordWrap
            }
            Label {
                objectName: "freedvAskBlocked"
                Layout.fillWidth: true
                visible: text.length > 0 && !askCard.row.you && !askCard.here
                text: askCard.blocked
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.WordWrap
            }
            Label {
                objectName: "freedvCardLogged"
                Layout.fillWidth: true
                visible: askCard.here && text.length > 0
                text: askCard.logging ? qsTr("Logging…")
                      : (askCard.logged.nowTime || "").length > 0
                        ? qsTr("✓ In the log: %1 at %2 UTC").arg(askCard.logged.nowMode).arg(askCard.logged.nowTime) : ""
                color: askCard.logging ? Theme.textDim : Theme.good
                font.pixelSize: Theme.px(13)
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                AppButton {
                    objectName: "freedvCardTune"
                    Layout.fillWidth: true
                    text: qsTr("Tune there")
                    focusPolicy: Qt.NoFocus
                    onClicked: { const r = askCard.row; askCard.close(); Engine.freedvTune(r.mhz, r.mode || "") }
                }
                AppButton {
                    objectName: "freedvCardAsk"
                    Layout.fillWidth: true
                    visible: !askCard.row.you && !askCard.here
                    enabled: askCard.blocked.length === 0
                    text: qsTr("Request QSY to %1").arg(Theme.shortMhz(Engine.freedvMhz))
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    onClicked: { Engine.freedvAsk(askCard.row.sid); askCard.close() }
                }
                AppButton {
                    objectName: "freedvCardLog"
                    Layout.fillWidth: true
                    visible: askCard.here
                    enabled: !askCard.logging
                    text: ((askCard.logged.nowTime || "").length > 0 ? qsTr("Log %1 again") : qsTr("Log %1")).arg(askCard.call)
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    onClicked: askCard.logIt()
                }
            }
        }
    }
}
