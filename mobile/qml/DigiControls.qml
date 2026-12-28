import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// FT8 and FT4 on this device: decode the receiver slot by slot, call CQ or
// tap a decode to answer it; the app runs the QSO (reports, RR73 / 73) and
// logs it. Transmit audio goes to the radio in DIGU, past the mic chain.
ColumnLayout {
    id: digi
    spacing: Theme.spacing / 2

    readonly property var qso: Engine.digi
    // Roadmap 485: the space-weather line's data is fetched only while an
    // FTx tab shows (the drawer's and the pinned panel's report apart).
    property bool swShown: false
    function reportSw(shown) {
        if (shown !== swShown) {
            swShown = shown
            Engine.spaceWeatherViewer(shown)
        }
    }
    onVisibleChanged: reportSw(visible)
    Component.onCompleted: { reportSw(visible); syncShown() }
    Component.onDestruction: reportSw(false)
    readonly property real slotSeconds: qso.slotSeconds || 15
    property real slotPos: 0
    // The slot now an odd one (counted from the minute; FT4 too), for the bar.
    property bool slotOdd: false

    // The drawer's view height (ControlsPanel gives it to a tab shown on its
    // own; 0 in the tablet's pinned panel). With List only (Michael Whaley's
    // option B) the tab fills it: the main buttons stay at the top, the
    // settings fold under More, and only the decode list scrolls, with a
    // bar that shows it does.
    property real viewHeight: 0
    // Scroll as chosen; until it is, a phone shows List only (roadmap 193,
    // the user's choice (a): Michael Walker VA3MW looked for a full screen
    // of decodes and the way was hard to find), a tablet the whole tab.
    readonly property bool listScroll: Engine.digiListScrollChosen ? Engine.digiListScroll : Theme.phoneLayout
    readonly property bool wantList: listScroll && viewHeight > 0
    property bool settingsOpen: false
    readonly property bool settingsShown: !wantList || settingsOpen
    // List only means the list (roadmap 169, the user: "eihän list only
    // tilassa näy normaalisti kaikki nuo painikkeet"): while decoding runs
    // only the slot, the CQ row with More and the QSO's state stay above
    // it. Decode, FT8 / FT4 and the bands are needed to start, so they show
    // until decoding runs; the Show choices go under More with the
    // settings. Before, the fixed part took 373 pt of a phone's 529 and
    // left the list four rows.
    // Nor while decoding is on for a TX slice outside DIGU / DIGL (Decode
    // pressed in LSB): Decode and the bands then say so and mend it.
    readonly property bool setupShown: settingsShown || !Engine.digiOwnsTx
    // Where the view is too low for the main buttons and four rows (a
    // phone on its side, the drawer at half height), the whole tab scrolls
    // as before. Decided from the view's height alone: judged from where
    // the list starts, the page's scroll bar coming and going moved that
    // (rows wrap), which flipped the choice, which moved the bar again, and
    // the app hung.
    readonly property real listRows: 4 * 34
    // The CQ row, the QSO's state and four rows fit from about 260 (it was
    // 520 for the whole fixed part: a 764 pt phone's 489 never reached it,
    // so List only scrolled the whole tab there and did nothing).
    readonly property bool useList: wantList && viewHeight >= 260
    // The height the tab is to have while the list fills the view (0: its
    // own height). ControlsPanel gives it, and the list takes what is over.
    readonly property real viewFill: useList ? viewHeight : 0

    Timer {
        interval: 200
        repeat: true
        running: digi.visible && Engine.digiRunning
        onTriggered: {
            const t = Date.now() / 1000
            digi.slotPos = t % digi.slotSeconds
            digi.slotOdd = Math.floor(t / digi.slotSeconds) % 2 === 1
        }
    }
    // Answer CQ or Keep CQ running: the presence limit counts down in the
    // status box (a touch anywhere starts it again).
    readonly property bool automatic: Engine.digiAutoAnswer || (Engine.digiAutoCq && qso.state === "cq")
    property int presenceLeft: 0
    Timer {
        interval: 1000
        repeat: true
        triggeredOnStart: true
        running: digi.visible && digi.automatic
        onTriggered: digi.presenceLeft = Engine.digiPresenceLeft()
    }

    RowLayout {
        visible: digi.setupShown
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            objectName: "digiDecode"
            text: Engine.digiRunning ? qsTr("Decoding") : qsTr("Decode")
            checked: Engine.digiRunning
            enabled: Engine.connectionState === "connected"
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiRunning = !Engine.digiRunning
        }
        Repeater {
            model: ["FT8", "FT4"]
            delegate: AppButton {
                required property string modelData
                text: modelData
                checked: Engine.digiProtocol === modelData
                Layout.preferredWidth: 64
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiProtocol = modelData
            }
        }
    }

    // A decoding slice on another band than its panadapter (roadmap 92):
    // the radio gives it noise or another slice's audio there. The app gives
    // a slice moved to another band a panadapter of its own; this shows what
    // was left that way (no panadapter free, tuned there by a drag, another
    // program).
    readonly property string offBandSlices: {
        if (!Engine.digiRunning) return ""
        const letters = []
        for (const s of Engine.slices) {
            if (s.offBand && (s.mode === "DIGU" || s.mode === "DIGL" || s.tx)) letters.push(s.letter)
        }
        return letters.join(", ")
    }
    Rectangle {
        objectName: "digiOffBand"
        Layout.fillWidth: true
        visible: digi.offBandSlices !== ""
        implicitHeight: offBandText.implicitHeight + 12
        radius: 6
        color: "#7a1a1d"
        border.color: "#ff5a5f"
        Label {
            id: offBandText
            anchors.fill: parent
            anchors.margins: 6
            text: qsTr("Slice %1 is on another band than its panadapter: the radio does not receive it there. Tune it back, or give that band a panadapter of its own (+ Pan).")
                  .arg(digi.offBandSlices)
            color: "#ffffff"
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
    }
    // The protocol's dial frequency on each band (DIGU).
    Flow {
        visible: digi.setupShown
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Engine.digiFrequencies
            delegate: AppButton {
                required property var modelData
                text: modelData.band
                checked: Math.abs(Engine.frequencyMhz - modelData.mhz) < 0.0005 && Engine.mode === "DIGU"
                width: Math.max(56, Theme.buttonWidth * 0.8)
                height: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiTune(modelData.mhz)
            }
        }
    }

    // Roadmap 485 (Vesa Laulumaa OH6HPS): space weather in one line, on from
    // FTx › More: local K now/before (near Kiruna), Kp, MUF near/toward the
    // equator, the age; in a disturbance what it means for the radio (the
    // line wraps for it). A hold shows the sources.
    Label {
        objectName: "spaceWeatherLine"
        visible: Engine.spaceWeatherOn
        Layout.fillWidth: true
        textFormat: Text.StyledText
        text: Engine.spaceWeather.text ? Engine.spaceWeather.text : qsTr("Space weather: reading…")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
        Accessible.name: qsTr("Space weather: %1").arg(text.replace(/<[^>]*>/g, ""))
        TapHandler {
            onLongPressed: Engine.showSpaceWeatherSources()
        }
    }
    // The slot: where in it we are, and whether the next one is ours.
    ProgressBar {
        id: slotBar
        objectName: "digiSlotBar"
        Layout.fillWidth: true
        visible: Engine.digiRunning
        from: 0
        to: digi.slotSeconds
        value: digi.slotPos
        // Roadmap 362 (the user, 2026-12-12, "kuten wsjt-x"): red while the
        // slot is a transmit one, ours with a QSO or CQ going, or while the
        // radio transmits, as WSJT-X's progress bar turns red in its
        // transmit period (widgets/mainwindow.cpp guiUpdate).
        readonly property bool txSlot: !!digi.qso.transmitting || Engine.transmitting
                                       || (!!digi.qso.state && digi.qso.state !== "idle"
                                           && (digi.qso.parity === "odd") === digi.slotOdd)
        // Only then: the bar keeps its own colour otherwise.
        Binding on palette.dark {
            when: slotBar.txSlot
            value: Theme.transmit
            restoreMode: Binding.RestoreBindingOrValue
        }
    }

    // The row's labels in the buttons' type, and how much of that fits: with
    // More the row has five buttons, which a 320 pt pinned panel cut to
    // "Answer…" and "Keep…". The type gives way a little instead.
    TextMetrics {
        id: cqRowText
        font.pixelSize: Theme.buttonFont
        text: cqButton.text + qsTr("Keep CQ") + qsTr("Answer CQ") + qsTr("Halt TX") + (digi.wantList ? qsTr("More") : "")
              + (digi.wantList && !digi.setupShown ? qsTr("Clear") : "")
    }
    // Only with More in the row (List only): without it the row is as it
    // always was.
    readonly property int cqRowFont: !wantList ? Theme.buttonFont : Math.round(Theme.buttonFont
        * Math.max(0.7, Math.min(1, (width - (digi.wantList && !digi.setupShown ? 5 * 4 + 6 * 12 : 4 * 4 + 5 * 12)) / Math.max(1, cqRowText.advanceWidth))))
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            id: cqButton
            objectName: "digiCq"
            // With More in the row, as wide as its own label asks: a short
            // one then does not take a long one's room.
            Layout.preferredWidth: digi.wantList ? implicitContentWidth + 12 : -1
            font.pixelSize: digi.cqRowFont
            // The direction in the button itself: CQ DX (Kurt DL5EAG).
            readonly property string cqText: Engine.digiCqDirectable && Engine.digiCqTarget.length > 0
                                             ? qsTr("CQ %1").arg(Engine.digiCqTarget) : qsTr("CQ")
            text: Engine.txLocked ? qsTr("%1 · SB").arg(cqText) : cqText
            Accessible.name: Engine.txLocked ? qsTr("%1, transmit locked, standby").arg(cqText) : cqText
            // Roadmap 229: arming the lock is on a hold only.
            Accessible.description: Engine.txLocked ? qsTr("hold for a second to unlock transmit") : ""
            checked: digi.qso.state === "cq"
            // A Hound never calls CQ: it calls the Fox.
            enabled: Engine.transmitAvailable && !Engine.digiHound
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiCallCq()
            // Transmit lock in standby: held for a second, it arms (a held
            // press skips clicked, so unlocked it acts as a tap).
            onPressAndHold: Engine.txLocked ? Engine.armTransmit() : Engine.digiCallCq()
        }
        // Keep CQ: back to CQ after each QSO our CQ brought. Beside CQ: in
        // the slot row a narrow panel cut it to "Keep …".
        AppButton {
            objectName: "digiAutoCq"
            // With More in the row, as wide as its own label asks: a short
            // one then does not take a long one's room.
            Layout.preferredWidth: digi.wantList ? implicitContentWidth + 12 : -1
            text: qsTr("Keep CQ")
            font.pixelSize: digi.cqRowFont
            fitText: true  // a pixel smaller where it would be cut (544)
            checked: Engine.digiAutoCq
            enabled: !Engine.digiHound
            // The visible word first (WCAG 2.5.3, roadmap 233), what it does after.
            Accessible.name: text
            Accessible.description: (checked && Qt.platform.os !== "ios" ? qsTr("selected") + ", " : "") + qsTr("calls CQ again after each QSO")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiAutoCq = !Engine.digiAutoCq
        }
        // Answer CQ (Kurt DL5EAG): the app answers CQs by itself, its calls
        // per station set under More (2-20), then another; Halt TX ends it.
        AppButton {
            objectName: "digiAutoAnswer"
            // With More in the row, as wide as its own label asks: a short
            // one then does not take a long one's room.
            Layout.preferredWidth: digi.wantList ? implicitContentWidth + 12 : -1
            text: qsTr("Answer CQ")
            font.pixelSize: digi.cqRowFont
            fitText: true  // a pixel smaller where it would be cut (544)
            checked: Engine.digiAutoAnswer
            enabled: (Engine.transmitAvailable || Engine.digiAutoAnswer) && !Engine.digiHound
            Accessible.name: text
            Accessible.description: (checked && Qt.platform.os !== "ios" ? qsTr("selected") + ", " : "") + (Engine.digiAutoAnswer ? qsTr("stops answering CQs by itself") : qsTr("answers CQs by itself"))
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiAutoAnswer = !Engine.digiAutoAnswer
        }
        AppButton {
            objectName: "digiHalt"
            // With More in the row, as wide as its own label asks: a short
            // one then does not take a long one's room.
            Layout.preferredWidth: digi.wantList ? implicitContentWidth + 12 : -1
            text: qsTr("Halt TX")
            font.pixelSize: digi.cqRowFont
            fitText: true  // a pixel smaller where it would be cut (544)
            // Also while a spotted station is waited for (roadmap 224).
            enabled: digi.qso.state !== "idle" || digi.qso.transmitting || Engine.digiAutoAnswer || !!digi.qso.waitFor
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiHalt()
        }
        // List only: the settings below fold away; More shows them.
        AppButton {
            objectName: "digiMore"
            // With More in the row, as wide as its own label asks: a short
            // one then does not take a long one's room.
            Layout.preferredWidth: digi.wantList ? implicitContentWidth + 12 : -1
            visible: digi.wantList
            text: qsTr("More")
            font.pixelSize: digi.cqRowFont
            checked: digi.settingsOpen
            Accessible.name: text
            Accessible.description: digi.settingsOpen ? qsTr("hides the FTx settings") : qsTr("shows the FTx settings")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: digi.settingsOpen = !digi.settingsOpen
        }
        // Clear at the end of this row on every device and in every scroll
        // mode (roadmap 387 B, Eddie K3CU; roadmap 420, Ranjith Unnikrishnan
        // VU2OY: his iPad had it at the Decode row's end, his iPhone here).
        AppButton {
            objectName: "digiClearRow"
            Layout.preferredWidth: implicitContentWidth + 12
            text: qsTr("Clear")
            Accessible.name: qsTr("Clear the decode list")
            font.pixelSize: digi.cqRowFont
            enabled: Engine.digiDecodes.length > 0
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearDigiDecodes()
        }
    }
    // How the tab scrolls in the drawer: all of it, or the decode list only
    // under the fixed main buttons.
    RowLayout {
        visible: digi.viewHeight > 0 && digi.settingsShown
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("Scroll")
            color: Theme.textDim
        }
        AppButton {
            objectName: "digiScrollTab"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Scroll")).arg(text)
            text: qsTr("Whole tab")
            checked: !digi.listScroll
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiListScroll = false
        }
        AppButton {
            objectName: "digiScrollList"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Scroll")).arg(text)
            text: qsTr("List only")
            checked: digi.listScroll
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: {
                Engine.digiListScroll = true
                digi.settingsOpen = false
            }
        }
    }
    // Hound (roadmap 10 a): working a DXpedition's Fox in FT8 DXpedition
    // mode by WSJT-X's rules (Michael Whaley, Gianluca IK6QOO). The list
    // shows the Fox's part below 1000 Hz; All Hz the Hounds' pileup too.
    RowLayout {
        visible: digi.settingsShown && Engine.digiProtocol === "FT8"
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("DXpedition")
            color: Theme.textDim
        }
        AppButton {
            objectName: "digiHoundOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("DXpedition")).arg(text)
            text: qsTr("Off")
            checked: !Engine.digiHound
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiHound = false
        }
        AppButton {
            objectName: "digiHound"
            text: qsTr("Hound")
            checked: Engine.digiHound
            enabled: Engine.transmitAvailable || Engine.digiHound
            Accessible.name: text
            Accessible.description: (checked && Qt.platform.os !== "ios" ? qsTr("selected") + ", " : "") + qsTr("calls a DXpedition's Fox")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiHound = true
        }
        AppButton {
            objectName: "digiHoundAllHz"
            visible: Engine.digiHound
            text: qsTr("All Hz")
            checked: Engine.digiHoundAllHz
            Accessible.name: text
            Accessible.description: (checked && Qt.platform.os !== "ios" ? qsTr("selected") + ", " : "") + (Engine.digiHoundAllHz ? qsTr("shows only the Fox's part below 1000 Hz")
                                                                                                       : qsTr("shows the stations above 1000 Hz too"))
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiHoundAllHz = !Engine.digiHoundAllHz
        }
    }
    // CQ's slot (even = 0 / 30 s, odd = 15 / 45 s in FT8; Auto = the one
    // freer at the TX frequency, or the one Free chose: roadmap 497).
    RowLayout {
        visible: digi.settingsShown
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("CQ slot")
            color: Theme.textDim
        }
        Repeater {
            model: [{ key: "auto", text: qsTr("Auto") }, { key: "even", text: qsTr("Even") },
                    { key: "odd", text: qsTr("Odd") }]
            delegate: AppButton {
                required property var modelData
                objectName: "digiCqParity_" + modelData.key
                Accessible.name: qsTr("%1: %2").arg(qsTr("CQ slot")).arg(text)
                text: modelData.text
                checked: Engine.digiCqParity === modelData.key
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiCqParity = modelData.key
            }
        }
    }
    // Roadmap 487 (Vesa OH6HPS): after the other station's RR73, send 73 (as
    // before) or log and end the QSO without it; after RRR 73 always.
    RowLayout {
        visible: digi.settingsShown
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("After RR73")
            color: Theme.textDim
        }
        Repeater {
            model: [{ key: "send73", text: qsTr("Send 73") }, { key: "end", text: qsTr("End QSO") }]
            delegate: AppButton {
                required property var modelData
                objectName: "digiAfterRr73_" + modelData.key
                Accessible.name: qsTr("%1: %2").arg(qsTr("After RR73")).arg(text)
                text: modelData.text
                checked: Engine.digiAfterRr73 === modelData.key
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiAfterRr73 = modelData.key
            }
        }
    }
    // Roadmap 485: the space-weather line above the slot bar, off at first.
    RowLayout {
        visible: digi.settingsShown
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("Space weather")
            color: Theme.textDim
        }
        AppButton {
            objectName: "spaceWeatherOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Space weather")).arg(text)
            text: qsTr("Off")
            checked: !Engine.spaceWeatherOn
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.spaceWeatherOn = false
        }
        AppButton {
            objectName: "spaceWeatherOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Space weather")).arg(text)
            text: qsTr("On")
            checked: Engine.spaceWeatherOn
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.spaceWeatherOn = true
        }
    }
    // CQ to (Kurt DL5EAG): All, or a direction from the user's own list
    // (CQ DX, CQ NA, ...); + adds one, a press and hold removes one. FT8
    // carries 1-4 letters or 3 digits, and only with a standard call.
    Flow {
        objectName: "digiCqTargetRow"
        visible: digi.settingsShown
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: qsTr("CQ to")
            color: Theme.textDim
            height: Theme.touchTarget
            verticalAlignment: Text.AlignVCenter
            rightPadding: 4
        }
        AppButton {
            objectName: "digiCqTarget_all"
            Accessible.name: qsTr("%1: %2").arg(qsTr("CQ to")).arg(text)
            text: qsTr("All")
            checked: Engine.digiCqTarget.length === 0
            enabled: Engine.digiCqDirectable
            width: Math.max(56, implicitWidth)
            height: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiCqTarget = ""
        }
        Repeater {
            model: Engine.digiCqTargets
            delegate: AppButton {
                required property string modelData
                objectName: "digiCqTarget_" + modelData
                text: modelData
                checked: Engine.digiCqTarget === modelData
                enabled: Engine.digiCqDirectable
                Accessible.name: qsTr("CQ %1").arg(modelData)
                Accessible.description: qsTr("Press and hold to remove it")
                width: Math.max(56, implicitWidth)
                height: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiCqTarget = modelData
                onPressAndHold: Engine.removeDigiCqTarget(modelData)
            }
        }
        AppButton {
            objectName: "digiCqTargetAdd"
            text: "+"
            checked: cqTargetEntry.visible
            enabled: Engine.digiCqDirectable
            Accessible.name: qsTr("Add a CQ direction")
            width: Theme.touchTarget
            height: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            onClicked: {
                cqTargetEntry.visible = !cqTargetEntry.visible
                cqTargetField.text = ""
            }
        }
    }
    RowLayout {
        id: cqTargetEntry
        visible: false
        Layout.fillWidth: true
        spacing: 4
        AppTextField {
            id: cqTargetField
            objectName: "digiCqTargetField"
            Layout.fillWidth: true
            // Sized to what it holds, about 14 characters (roadmap 158)
            Layout.maximumWidth: Math.ceil(14 * font.pixelSize * 0.62) + leftPadding + rightPadding
            placeholderText: qsTr("e.g. SA, JA, POTA or 001")
            maximumLength: 4
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            Accessible.name: qsTr("CQ direction")
            // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
            EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
            onAccepted: cqTargetSave.clicked()
        }
        AppButton {
            id: cqTargetSave
            objectName: "digiCqTargetSave"
            text: qsTr("Add")
            enabled: /^([A-Za-z]{1,4}|[0-9]{3})$/.test(cqTargetField.text.trim())
            focusPolicy: Qt.NoFocus
            onClicked: {
                if (Engine.addDigiCqTarget(cqTargetField.text)) {
                    cqTargetField.text = ""
                    cqTargetEntry.visible = false
                }
            }
        }
    }
    Label {
        visible: digi.settingsShown && (cqTargetEntry.visible || !Engine.digiCqDirectable)
        Layout.fillWidth: true
        text: Engine.digiCqDirectable
              ? qsTr("1 to 4 letters (a continent, a country, POTA) or 3 digits: what FT8 carries after CQ.")
              : qsTr("%1 is not a standard callsign: FT8 sends its CQ without a direction (as WSJT-X does).")
                .arg(digi.qso.myCall || qsTr("The radio's callsign"))
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // Auto stops, Answer CQ's calls and PSK Reporter are set seldom: Setup ›
    // FTx (roadmap 131).
    AppButton {
        objectName: "openFtxSetup"
        visible: digi.settingsShown
        Layout.fillWidth: true
        text: qsTr("Auto stops %1 min · %2 calls · PSK Reporter %3…").arg(Engine.digiPresenceMin).arg(Engine.digiAnswerCalls)
              .arg(Engine.pskReporter ? qsTr("on") : qsTr("off"))
        focusPolicy: Qt.NoFocus
        onClicked: Engine.openSetup(13)
    }
    // The device clock, judged from the decodes' DT: FT8 fails beyond about
    // a second.
    Rectangle {
        Layout.fillWidth: true
        visible: digi.qso.clockWarn === true
        implicitHeight: clockText.implicitHeight + 12
        radius: 6
        color: "#7a1a1d"
        border.color: "#ff5a5f"
        Label {
            id: clockText
            anchors.fill: parent
            anchors.margins: 6
            text: qsTr("This device's clock looks %1 s off (the decodes' DT). FT8 needs it within a second: set Date & Time to automatic.")
                  .arg((digi.qso.clockOffset > 0 ? "+" : "") + Number(digi.qso.clockOffset || 0).toFixed(1))
            color: "#ffffff"
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
    }
    // FT8 / FT4 run on a time server's time: which server and how far off
    // the device's own clock is, always (the user: shown only from 0.3 s,
    // an iPhone's few ms never showed that the sync ran at all). Dim while a
    // server is in use, however far off the device's clock: the app runs on
    // the server's time, so nothing is wrong (the user: an Android phone's
    // +496 ms in amber looked like a fault). Amber only without a server,
    // when the decodes' DT says the device's clock is off.
    Label {
        objectName: "digiClock"
        Layout.fillWidth: true
        readonly property string server: digi.qso.clockServer || ""
        readonly property real correction: Number(digi.qso.clockCorrection || 0)
        visible: digi.settingsShown && (Engine.digiRunning || server !== "")
        text: server !== ""
              ? qsTr("FT8 / FT4 run on %1's time; this device's clock is %2 ms off.")
                    .arg(server).arg((correction < 0 ? "+" : correction > 0 ? "−" : "")
                                     + Math.round(Math.abs(correction) * 1000))
              : qsTr("FT8 / FT4 run on this device's clock: no time server reached yet.")
        color: server === "" && Math.abs(Number(digi.qso.clockOffset || 0)) >= 0.3 ? Theme.warning : Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        visible: digi.settingsShown
        Layout.fillWidth: true
        Label {
            text: qsTr("TX %1 Hz").arg(Engine.digiTxHz)
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
        }
        AppButton {
            objectName: "digiZoom"
            text: qsTr("Zoom")
            Accessible.name: text
            Accessible.description: qsTr("fits the display to the audio band")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiZoom()
        }
        AppButton {
            objectName: "digiFreeTx"
            text: qsTr("Free")
            Accessible.name: text
            Accessible.description: qsTr("moves TX to the clearest frequency heard")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.digiFindFreeTx()
        }
        AppButton {
            text: "−"
            Accessible.name: qsTr("Lower TX audio frequency by 1 Hz")
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            autoRepeat: true
            onClicked: Engine.digiTxHz = Engine.digiTxHz - 1
        }
        AppButton {
            text: "+"
            Accessible.name: qsTr("Raise TX audio frequency by 1 Hz")
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            autoRepeat: true
            onClicked: Engine.digiTxHz = Engine.digiTxHz + 1
        }
    }
    // The transmit audio level (WSJT-X's Pwr): 0 dB drives the radio fully,
    // so the power out is the TX tab's power; lower it to back off.
    RowLayout {
        visible: digi.settingsShown
        Layout.fillWidth: true
        Label {
            text: qsTr("TX level %1 dB").arg(Engine.digiTxLevelDb)
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
        }
        AppButton {
            objectName: "digiTxLevelDown"
            text: "−"
            Accessible.name: qsTr("Lower the TX level by 1 dB")
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiTxLevelDb > -20
            onClicked: Engine.digiTxLevelDb = Engine.digiTxLevelDb - 1
        }
        AppButton {
            objectName: "digiTxLevelUp"
            text: "+"
            Accessible.name: qsTr("Raise the TX level by 1 dB")
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiTxLevelDb < 0
            onClicked: Engine.digiTxLevelDb = Engine.digiTxLevelDb + 1
        }
    }
    // What the last transmission gave: the answer to "is the TX level
    // right?" (below the TX tab's power: drive or the band's RF power).
    Label {
        objectName: "digiLastTx"
        Layout.fillWidth: true
        visible: digi.settingsShown && (digi.qso.lastTxW || 0) > 0
        text: (Engine.rfPowerIsPercent ? qsTr("Last TX: %1 W%2 (RF power %3 %)") : qsTr("Last TX: %1 W%2 (RF power %3 W)"))
              .arg(Number(digi.qso.lastTxW || 0).toFixed(1))
              .arg((digi.qso.lastTxSwr || 0) > 0 ? qsTr(", SWR %1").arg(Number(digi.qso.lastTxSwr).toFixed(1)) : "")
              .arg(Engine.rfPower)
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }

    // The QSO's state. While a QSO or CQ runs it is a box that stands out:
    // amber while waiting, red while transmitting.
    Rectangle {
        Layout.fillWidth: true
        readonly property bool active: digi.qso.state !== "idle" || Engine.digiAutoAnswer || !!digi.qso.waitFor
        visible: statusText.text.length > 0
        implicitHeight: statusText.implicitHeight + (active ? 14 : 0)
        radius: 6
        color: !active ? "transparent" : digi.qso.transmitting ? "#d7262d" : "#ffbf00"
        Label {
            id: statusText
            objectName: "digiStatus"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: parent.active ? 8 : 0
            anchors.rightMargin: parent.active ? 8 : 0
            text: {
                const s = digi.qso
                let line = s.status || ""
                if (s.state !== "idle" && s.txMsg)
                    line += (line ? "\n" : "") + (s.transmitting ? qsTr("TX: ") : qsTr("Next (%1): ").arg(s.parity)) + s.txMsg
                if (digi.automatic) {
                    const left = digi.presenceLeft
                    line += (line ? "\n" : "") + qsTr("Auto stops in %1 without a touch")
                            .arg(Math.floor(left / 60) + ":" + String(left % 60).padStart(2, "0"))
                }
                return line
            }
            color: !parent.active ? Theme.text : digi.qso.transmitting ? "#ffffff" : "#101010"
            font.pixelSize: parent.active ? 15 : 13
            font.bold: parent.active
            wrapMode: Text.WordWrap
        }
    }
    Label {
        Layout.fillWidth: true
        visible: Engine.digiRunning && Engine.digiDecodes.length === 0
        text: Engine.digiHound
              ? qsTr("Hound: decodes appear at the end of each %1 s slot. Tap the Fox's CQ or a message from it (below 1000 Hz) to call it.").arg(digi.slotSeconds)
              : qsTr("Decodes appear at the end of each %1 s slot. Tap a CQ to answer it; tap the waterfall inside the passband to set the TX audio frequency.").arg(digi.slotSeconds)
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // WSJT-X's highlighting colours (its defaults, in its priority order):
    // a light ground with dark text, so a row reads at a glance.
    // A decode's colour (roadmap 389): as WSJT-X, the first of its kinds
    // (Engine: hls, in WSJT-X's order of priority) that has a colour; a kind
    // set to none, or with none by default, gives way to the next. Own
    // colours from Radio Setup › FTx › Decode colours, else WSJT-X's
    // defaults; Colours off: none at all.
    function hlColor(hl) {
        const own = Engine.decodeColours[hl]
        if (own) return own === "none" ? "" : own
        return Engine.decodeColourDefaults[hl] || ""
    }
    function rowColour(row) {
        if (!Engine.decodeColoursOn) return "transparent"
        let kinds = row.hls
        if (!kinds) {
            // Rows made without the chain (the test decodes): their kind,
            // then CQ for a CQ.
            kinds = row.hl ? [row.hl] : []
            if (row.cq && row.hl !== "cq" && row.hl !== "mycall") kinds = kinds.concat(["cq"])
        }
        for (let i = 0; i < kinds.length; ++i) {
            const c = hlColor(kinds[i])
            if (c) return c
        }
        return "transparent"
    }
    // What a highlight colour means, in words for a screen reader (a CQ's
    // own green is left out: the message says CQ).
    function hlWords(hl) {
        switch (hl) {
        case "mycall": return qsTr("your call")
        case "continent": return qsTr("new continent")
        case "continentBand": return qsTr("new continent on this band")
        case "cqzone": return qsTr("new zone")
        case "cqzoneBand": return qsTr("new zone on this band")
        case "dxcc": return qsTr("new DXCC")
        case "dxccBand": return qsTr("new DXCC on this band")
        case "newcall": return qsTr("new call")
        case "newcallBand": return qsTr("new call on this band")
        case "b4": return qsTr("worked before")
        case "tx": return qsTr("your transmission")
        default: return ""
        }
    }
    // What the list shows; your call, your TX and the station in the QSO
    // always show.
    function passes(row) {
        if (row.hl === "mycall" || row.hl === "tx" || (qso.dx && row.call === qso.dx)) {
            return true
        }
        // Hound: the Fox transmits below 1000 Hz, the Hounds above (WSJT-X
        // decodes only below 1000 Hz unless Rx All Freqs).
        if (Engine.digiHound && !Engine.digiHoundAllHz && row.freq >= 1000) {
            return false
        }
        switch (Engine.digiFilter) {
        case "cq": return row.cq === true
        case "pota": return row.cq === true && /^CQ POTA /i.test(row.text)
        case "new": return ["continent", "continentBand", "cqzone", "cqzoneBand", "dxcc", "dxccBand"].indexOf(row.hl) >= 0
        case "dxcc": return row.newDxcc > 0
        case "newcall": return row.newCall > 0
        default: return true
        }
    }
    // The row tapped last flashes for a second. Kept here, not in the row:
    // the answer changes the QSO, the list is rebuilt and the rows made anew.
    property string flashKey: ""
    property real flashAt: 0
    Timer {
        interval: 1400
        running: digi.flashKey !== ""
        onTriggered: digi.flashKey = ""
    }
    // The shown rows with their index in Engine.digiDecodes (a tap answers
    // by that index).
    // This station's own traffic, its TX and the calls to it, apart from
    // the band's decodes (roadmap 388, Eddie K3CU; the user's choice B, as
    // WSJT-X's Rx Frequency window): under the list, the last three.
    function isOwn(row) { return row.hl === "tx" || row.hl === "mycall" }
    readonly property var shown: {
        const rows = Engine.digiDecodes
        const out = []
        for (let i = 0; i < rows.length && out.length < 40; ++i) {
            if (passes(rows[i]) && !isOwn(rows[i])) {
                out.push({ row: rows[i], index: i })
            }
        }
        return out
    }
    // Roadmap 505 (Vesa OH6HPS): the list's rows kept, not rebuilt. A JS
    // array as the model made the list destroy and create every row (an
    // ItemDelegate) at each change of the decodes, several times a cycle: a
    // second's stall after each busy FT8 cycle on a Mac, which also cut its
    // microphone and delayed the TX. The rows now go into this model one by
    // one (a single role, so each row still gets its modelData): new ones
    // inserted, gone ones removed, a changed one (its colour, its index)
    // updated in place.
    ListModel { id: shownModel; dynamicRoles: true }
    FontMetrics { id: rowMetrics; font.family: "monospace"; font.pixelSize: Theme.px(13) }
    function rowKey(r) { return (r.slice || "") + "|" + r.utc + "|" + r.freq + "|" + r.text }
    // The model's rows' keys and contents, kept beside it: reading them back
    // from the model (get()) made a JS object each time.
    property var shownKeys: []
    property var shownJson: []
    function syncShown() {
        const want = digi.shown
        const keys = want.map(e => rowKey(e.row))
        const wanted = new Set(keys)
        const have = digi.shownKeys
        const json = digi.shownJson
        for (let i = have.length - 1; i >= 0; --i) {
            if (!wanted.has(have[i])) {
                shownModel.remove(i)
                have.splice(i, 1)
                json.splice(i, 1)
            }
        }
        for (let i = 0; i < want.length; ++i) {
            // The row's index in Engine.digiDecodes moves with every new
            // decode; a tap looks the row up by its key (rowIndex), so only
            // a change in the row itself (its colour) updates it.
            const text = JSON.stringify(want[i].row)
            const at = have.indexOf(keys[i], i)
            if (at < 0) {
                shownModel.insert(i, { entry: want[i] })
                have.splice(i, 0, keys[i])
                json.splice(i, 0, text)
                continue
            }
            if (at !== i) {
                shownModel.move(at, i, 1)
                have.splice(i, 0, have.splice(at, 1)[0])
                json.splice(i, 0, json.splice(at, 1)[0])
            }
            if (json[i] !== text) {
                shownModel.set(i, { entry: want[i] })
                json[i] = text
            }
        }
        while (have.length > want.length) {
            shownModel.remove(have.length - 1)
            have.pop()
            json.pop()
        }
    }
    // The row's index in Engine.digiDecodes now, by its key (-1 gone).
    function rowIndex(key, fallback) {
        const rows = Engine.digiDecodes
        if (fallback >= 0 && fallback < rows.length && rowKey(rows[fallback]) === key) {
            return fallback
        }
        for (let i = 0; i < rows.length; ++i) {
            if (rowKey(rows[i]) === key) {
                return i
            }
        }
        return -1
    }
    onShownChanged: syncShown()
    readonly property var ownShown: {
        const rows = Engine.digiDecodes
        const out = []
        for (let i = 0; i < rows.length && out.length < 3; ++i) {
            if (isOwn(rows[i])) {
                out.push({ row: rows[i], index: i })
            }
        }
        return out
    }

    // Six choices: one row where they fit, else two of three (the iPad's
    // pinned panel cut "New DXCC" and "New call" short).
    GridLayout {
        id: showRow
        visible: digi.settingsShown
        Layout.fillWidth: true
        readonly property bool oneRow: width >= 560
        columns: oneRow ? 7 : 4
        columnSpacing: 4
        rowSpacing: 4
        Label {
            text: qsTr("Show")
            color: Theme.textDim
            Layout.rowSpan: showRow.oneRow ? 1 : 2
        }
        Repeater {
            model: [{ key: "all", text: qsTr("All") }, { key: "cq", text: qsTr("CQ") },
                    { key: "pota", text: qsTr("CQ POTA") }, { key: "new", text: qsTr("New") }, { key: "dxcc", text: qsTr("New DXCC") },
                    { key: "newcall", text: qsTr("New call") }]
            delegate: AppButton {
                required property var modelData
                required property int index
                objectName: "digiFilter_" + modelData.key
                Accessible.name: qsTr("%1: %2").arg(qsTr("Show")).arg(text)
                text: modelData.text
                checked: Engine.digiFilter === modelData.key
                Layout.fillWidth: true
                // Two rows: All, CQ, CQ POTA over New, New DXCC, New call.
                Layout.preferredWidth: 1
                focusPolicy: Qt.NoFocus
                onClicked: Engine.digiFilter = modelData.key
            }
        }
    }
    Label {
        Layout.fillWidth: true
        visible: Engine.digiFilter !== "all" && Engine.digiDecodes.length > 0
        text: digi.shown.length > 0
              ? qsTr("%1 of the last %2 decodes").arg(digi.shown.length).arg(Engine.digiDecodes.length)
              : qsTr("None of the last %1 decodes match").arg(Engine.digiDecodes.length)
        color: Theme.textDim
        font.pixelSize: Theme.px(11)
    }
    Label {
        Layout.fillWidth: true
        visible: digi.settingsShown && Engine.digiDecodes.length > 0
        // The colours' words only while they are the defaults (389).
        text: !Engine.decodeColoursOn ? qsTr("Decode colours off (Radio Setup › FTx › Decode colours).")
              : Object.keys(Engine.decodeColours).length > 0 ? qsTr("Decode colours as set in Radio Setup › FTx › Decode colours.")
              : qsTr("WSJT-X's colours: green CQ · magenta new DXCC (light: new on this band) · amber new CQ zone · red new continent or your call · yellow your TX")
        color: Theme.textDim
        font.pixelSize: Theme.px(11)
        wrapMode: Text.WordWrap
    }

    // The bearing from this station (and the distance where the row has room
    // for it) at the end of a decode row whose station's grid is known: from
    // the message (a CQ, a first call) or from an earlier decode of the same
    // call (roadmap 249, Ranjith VU2OY, GitHub issue 22: which way to turn
    // the antenna for a call seen in the decodes). The message keeps its
    // room: the bearing shows only where the row has room left.
    function gridLatLon(g) {
        g = (g || "").toUpperCase()
        if (!/^[A-R]{2}[0-9]{2}/.test(g)) return null
        let lon = (g.charCodeAt(0) - 65) * 20 - 180 + (g.charCodeAt(2) - 48) * 2
        let lat = (g.charCodeAt(1) - 65) * 10 - 90 + (g.charCodeAt(3) - 48)
        if (g.length >= 6 && /^[A-X]{2}$/.test(g.substring(4, 6))) {
            lon += (g.charCodeAt(4) - 65) * 5 / 60 + 2.5 / 60
            lat += (g.charCodeAt(5) - 65) * 2.5 / 60 + 1.25 / 60
        } else {
            lon += 1; lat += 0.5
        }
        return { lat: lat, lon: lon }
    }
    readonly property var heardGrids: {
        const m = {}
        for (const d of Engine.digiDecodes) {
            const w = (d.text || "").trim().split(/\s+/)
            const g = w[w.length - 1]
            if (w.length >= 3 && /^[A-R]{2}[0-9]{2}$/.test(g) && g !== "RR73")
                m[w[w.length - 2]] = g
        }
        return m
    }
    // A call without its prefix and suffix (VU2OY of VU2OY/P, OH6OKSA of
    // OH/OH6OKSA): the longest part.
    function baseCall(c) {
        return (c || "").toUpperCase().replace(/[<>]/g, "").split("/").reduce((a, b) => b.length > a.length ? b : a, "")
    }
    function bearingFor(text) {
        const w = (text || "").trim().split(/\s+/)
        if (w.length < 2) return ""
        const sender = w.length >= 3 ? w[w.length - 2] : w[1]
        // Roadmap 298 (Ranjith VU2OY, 2026-12-04): this station's own
        // transmission ("TO9W VU2OY MJ88") carries its own grid; the way to
        // the middle of its own square (117° 15 km) was read as TO9W's.
        if (baseCall(sender) === baseCall(Engine.callsign)) return ""
        let g = w[w.length - 1]
        if (!(/^[A-R]{2}[0-9]{2}$/.test(g) && g !== "RR73")) g = digi.heardGrids[w[1]] || ""
        const a = gridLatLon(Engine.myGrid), b = gridLatLon(g)
        if (!a || !b) return ""
        const r = Math.PI / 180
        const f1 = a.lat * r, f2 = b.lat * r, dl = (b.lon - a.lon) * r
        const brg = (Math.atan2(Math.sin(dl) * Math.cos(f2),
                                Math.cos(f1) * Math.sin(f2) - Math.sin(f1) * Math.cos(f2) * Math.cos(dl)) / r + 360) % 360
        const km = 6371 * Math.acos(Math.min(1, Math.sin(f1) * Math.sin(f2) + Math.cos(f1) * Math.cos(f2) * Math.cos(dl)))
        return Math.round(brg) + "°|" + Theme.distance(km)
    }

    // Decodes from every DIGU slice, newest first: slice, UTC, SNR, DT,
    // audio Hz, message. A tap answers (TX and the display move to that
    // slice).
    // Roadmap 505: a plain Item with a TapHandler, its flash made only when
    // it flashes and one FontMetrics for all rows: the ItemDelegate (its
    // deferred background), two TextMetrics and an animation per row made a
    // new row cost several ms, some 20 rows a busy FT8 cycle.
    component DecodeRow: Item {
        id: decodeRow
        objectName: "digiRow"
        readonly property string text: row.text
        // A right click on a Mac too (RightClick.h, iOS).
        readonly property bool takesRightClick: true
        required property var modelData
        readonly property var row: modelData.row
        readonly property string key: row.utc + "|" + row.freq + "|" + row.text
        Component.onCompleted: {
            const left = 1350 - (Date.now() - digi.flashAt)
            if (digi.flashKey === key && left > 0) {
                decodeRow.flashRow(Math.max(1, Math.ceil(left / 450)))
            }
        }
        readonly property color ground: digi.rowColour(row)
        readonly property bool lit: ground.a > 0
        Layout.fillWidth: true
        implicitHeight: Math.max(32, decodeText.implicitHeight + 8)
        // The message, its SNR and audio Hz, and in words what the row's
        // colour says; a double tap answers, as a tap does.
        Accessible.name: [row.text,
                          row.snr === "" || row.snr === undefined ? "" : qsTr("%1 dB").arg((row.snr >= 0 ? "+" : "") + row.snr),
                          qsTr("%1 Hz").arg(row.freq),
                          rowContent.bd.length < 2 ? "" : qsTr("bearing %1, %2").arg(rowContent.bd[0]).arg(rowContent.bd[1]),
                          digi.hlWords(row.hl)].filter(t => t && t.length > 0).join(", ")
        Accessible.description: qsTr("Answers this station: transmits in the next slot. Hold for who it is.")
        Accessible.role: Accessible.Button
        Accessible.onPressAction: answer()
        Rectangle {
            anchors.fill: parent
            color: decodeRow.ground
            radius: 4
        }
        // A tapped row flashes, so the answer shows where the finger is even
        // with the status line scrolled away.
        function flashRow(loops) {
            flashLoader.loops = loops
            if (flashLoader.active && flashLoader.item) {
                flashLoader.item.run()
            } else {
                flashLoader.active = true
            }
        }
        Loader {
            id: flashLoader
            property int loops: 3
            anchors.fill: parent
            active: false
            sourceComponent: Rectangle {
                id: flash
                radius: 4
                color: "#ffff00"
                border.color: "#ffffff"
                border.width: 2
                opacity: 0
                function run() {
                    flashAnim.loops = flashLoader.loops
                    flashAnim.restart()
                }
                Component.onCompleted: run()
                SequentialAnimation {
                    id: flashAnim
                    NumberAnimation { target: flash; property: "opacity"; to: 0.9; duration: 80 }
                    PauseAnimation { duration: 170 }
                    NumberAnimation { target: flash; property: "opacity"; to: 0; duration: 200 }
                    onFinished: Qt.callLater(() => { flashLoader.active = false })
                }
            }
        }
        Item {
            id: rowContent
            anchors.fill: parent
            anchors.margins: 2
            implicitHeight: decodeText.implicitHeight
            readonly property var bd: digi.bearingFor(row.text).split("|")
            readonly property real room: width - decodeText.implicitWidth - 12
            readonly property string tail: bd.length < 2 ? ""
                : room >= rowMetrics.advanceWidth(bd[0] + " " + bd[1]) ? bd[0] + " " + bd[1]
                : room >= rowMetrics.advanceWidth(bd[0]) ? bd[0] : ""
            Text {
                id: decodeText
                anchors.left: parent.left
                anchors.right: brg.visible ? brg.left : parent.right
                anchors.verticalCenter: parent.verticalCenter
                // FT4's slots are 7.5 s: its time with the seconds, as WSJT-X's.
                text: "%1 %2 %3 %4 %5  %6".arg(row.slice || " ")
                                          // Roadmap 498: Even / Odd after the time (Vesa OH6HPS).
                                          .arg((row.protocol === "FT4" ? row.utc : row.utc.substring(0, 4)) + (row.slotOdd ? " Odd " : " Even"))
                                          .arg(row.snr === "" ? "   " : ((row.snr >= 0 ? "+" : "") + row.snr))
                                          .arg(row.dt === "" ? "   " : row.dt)
                                          .arg(row.freq)
                                          .arg(row.text)
                color: lit ? "#101010" : row.hl === "b4" ? Theme.textDim : Theme.text
                font.family: "monospace"
                font.pixelSize: Theme.px(13)
                elide: Text.ElideRight
            }
            Text {
                id: brg
                visible: rowContent.tail.length > 0
                anchors.right: parent.right
                anchors.baseline: decodeText.baseline
                text: rowContent.tail
                color: lit ? "#3a3a3a" : Theme.textDim
                font: decodeText.font
            }
        }
        function answer() {
            digi.flashKey = key
            digi.flashAt = Date.now()
            flashRow(3)
            const at = digi.rowIndex(digi.rowKey(row), modelData.index)
            if (at >= 0) {
                Engine.digiAnswer(at)
            }
        }
        TapHandler {
            onTapped: decodeRow.answer()
            onLongPressed: stationCard.openFor(decodeRow)
        }
        // The mouse's right button as a press and hold (as 533).
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: stationCard.openFor(decodeRow)
        }
    }
    // Roadmap 534 (a TestFlight tester: "the ability to click on a callsign
    // and get operator data"): a press and hold on a decode opens who the
    // station is; a tap answers it as before.
    Popup {
        id: stationCard
        objectName: "stationCard"
        parent: Overlay.overlay
        modal: true
        dim: false
        padding: Theme.spacing
        property var row: ({})
        property int modelIndex: -1
        property string call: ""
        property var worked: ({})
        readonly property var info: Engine.stationInfo.call === call ? Engine.stationInfo : ({})
        // The bearing and distance: to the QTH of its QRZ.com page, else to
        // the grid it sent.
        readonly property var heard: call.length > 0 ? digi.bearingFor(row.text).split("|") : []
        readonly property real roomWidth: parent ? parent.width : 0
        onRoomWidthChanged: close()  // turned or folded: the row is elsewhere
        onClosed: call = ""
        function openFor(r) {
            // Not for this station's own transmissions, nor a call sent as a
            // hash not known here.
            const c = r.row.hl === "tx" ? "" : Engine.digiSender(r.row.text)
            console.info("station card:", c.length < 3 ? "no call to show" : c)
            if (c.length < 3) return
            row = r.row; modelIndex = r.modelData.index; call = c
            worked = Engine.workedInfo(c)
            Engine.haptic("step")
            Engine.lookupStation(c)
            const p = r.mapToItem(Overlay.overlay, 0, 0)
            // Inside the list's own width: clear of a phone's camera edge.
            width = Math.min(360, r.width)
            x = p.x + (r.width - width) / 2
            // Under the row; above it where there is no room.
            y = Qt.binding(() => p.y + r.height + 4 + height <= Overlay.overlay.height - 8 ? p.y + r.height + 4
                                                                                           : Math.max(8, p.y - height - 4))
            open()
        }
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 1; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                Label { text: stationCard.call; color: Theme.text; font.pixelSize: Theme.px(20); font.bold: true; Layout.fillWidth: true }
                Label {
                    text: qsTr("%1 dB · %2 Hz").arg((stationCard.row.snr >= 0 ? "+" : "") + stationCard.row.snr).arg(stationCard.row.freq)
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                }
            }
            Label {
                Layout.fillWidth: true
                text: stationCard.info.name ? stationCard.info.name
                      : stationCard.info.error ? stationCard.info.error : stationCard.info.call ? "" : qsTr("Looking up…")
                visible: text.length > 0
                color: Theme.text
                font.pixelSize: Theme.px(16)
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: stationCard.info.qth || stationCard.info.country || ""
                visible: text.length > 0
                color: Theme.text
                font.pixelSize: Theme.px(14)
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                text: {
                    const i = stationCard.info, parts = []
                    if (i.grid) parts.push(i.grid)
                    if (i.distanceKm !== undefined && !i.prefixOnly) parts.push(Theme.distance(i.distanceKm) + " " + i.bearing + "°")
                    else if (stationCard.heard.length > 1) parts.push(stationCard.heard[1] + " " + stationCard.heard[0])
                    if (i.continent) parts.push(i.continent)
                    if (i.cqZone) parts.push("CQ " + i.cqZone)
                    if (i.lotw) parts.push("LoTW")
                    if (i.eqsl) parts.push("eQSL")
                    return parts.join(" · ")
                }
                visible: text.length > 0
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                visible: !!stationCard.info.prefixOnly && Engine.qrzUser.length === 0
                text: qsTr("Country from the prefix; a QRZ.com account (Radio Setup › Logging) adds name and QTH.")
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: stationCard.worked.dupe ? qsTr("Worked on this band and mode · %n time(s) in all", "", stationCard.worked.worked)
                          : stationCard.worked.worked > 0 ? qsTr("Worked %n time(s) before", "", stationCard.worked.worked) : qsTr("Not worked before")
                    color: stationCard.worked.dupe ? Theme.transmit : stationCard.worked.worked > 0 ? Theme.warning : Theme.textDim
                    font.pixelSize: Theme.px(13)
                }
                AppButton {
                    objectName: "stationAnswer"
                    text: qsTr("Answer")
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        const at = digi.rowIndex(digi.rowKey(stationCard.row), stationCard.modelIndex)
                        stationCard.close()
                        if (at >= 0) Engine.digiAnswer(at)
                    }
                }
            }
        }
    }
    Repeater {
        model: digi.useList ? [] : shownModel
        delegate: DecodeRow {}
    }
    // (One more gap above the list, where the mark of its start was: the
    // list stays where it was drawn.)
    Item {
        visible: digi.useList
        Layout.fillWidth: true
    }
    // List only: the list in the rest of the view. The tab is as high as
    // the view (viewFill) and the list is the one item that stretches; four
    // rows at least, so the page scrolls a little if the settings open on a
    // phone. Its height used to be worked out from where the list starts
    // (the view's height less the list's y), which put the layout's own
    // result back into what it is laid out from: with decodes in the list
    // and the tab loaded but not shown (another tab open in the drawer: no
    // width), the tab's height went down a point a pass and the app stood
    // still (the preview of build 213: a OnePlus Open froze after unfolding
    // with FT8 running; the same with the Log tab opened on a tablet).
    ListView {
        id: decodeList
        objectName: "digiDecodeList"
        visible: digi.useList
        Layout.fillWidth: true
        Layout.fillHeight: digi.useList
        Layout.minimumHeight: digi.useList ? digi.listRows : 0
        Layout.preferredHeight: digi.useList ? digi.listRows : 0
        clip: true
        spacing: digi.spacing
        boundsBehavior: Flickable.StopAtBounds
        model: digi.useList ? shownModel : []
        readonly property bool overflows: contentHeight > height + 1
        ScrollBar.vertical: AppScrollBar { policy: decodeList.overflows ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        delegate: DecodeRow {
            width: decodeList.width - (decodeList.overflows ? decodeList.ScrollBar.vertical.width + 2 : 0)
        }
    }
    // The band's decodes end at a blue line; My QSO under it while this
    // station's own traffic is in the list (388).
    Rectangle {
        visible: digi.shown.length > 0 || digi.ownShown.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: 2
        Layout.bottomMargin: 3
        color: Theme.accent
    }
    ColumnLayout {
        objectName: "digiMyQso"
        visible: digi.ownShown.length > 0
        Layout.fillWidth: true
        spacing: digi.spacing
        Label {
            text: qsTr("My QSO")
            Accessible.role: Accessible.Heading
            color: Theme.accent
            font.pixelSize: Theme.px(12)
            font.bold: true
        }
        Repeater {
            model: digi.ownShown
            delegate: DecodeRow { Layout.fillWidth: true }
        }
    }
}
