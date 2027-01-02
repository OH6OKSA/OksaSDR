import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "CallsModes.js" as CallsModes

// Operate page for phone-sized windows (iPhone, and a folded iPhone Duo).
// Portrait: frequency, spectrum, a tabbed control area and a full-width PTT.
// Landscape: spectrum on the left, tabs and PTT on the right.
Page {
    id: page
    background: Rectangle { color: Theme.background; RealPaint { plate: false } }
    // A hardware keyboard (Bluetooth on a phone, Android's DeX) or a USB
    // paddle adapter: the same keys as on the tablet page (only the CW
    // paddles worked here).
    focus: true
    OperateKeys {
        id: operateKeys
        page: page
        freqDialog: freqDialog
        drawer: controlsDrawer
        macros: macrosPanel
    }
    Keys.onPressed: (event) => { if (operateKeys.press(event)) event.accepted = true }
    Keys.onReleased: (event) => { if (operateKeys.release(event)) event.accepted = true }
    Binding { target: Engine; property: "keyboardOnPage"; value: page.activeFocus }
    onActiveFocusChanged: operateKeys.pageFocusChanged(activeFocus)

    // Landscape layout (one header line, the step row with PTT) only where
    // the window is clearly wide: a near-square window (a split or pop-up
    // window on a foldable's inner screen, beta 43) got it, its header line
    // did not fit and pushed the page, PTT with it, off the right edge.
    readonly property bool landscape: width > height * 1.3
    // The top's groups (2) and (3) beside the frequency on its side (272);
    // a near-square split window is too narrow for that and stacks them.
    readonly property bool infoBeside: landscape
    // The 343 pt phone is the design; a wider phone upright scales it in
    // proportion to its width (roadmap 272, the user's rule: the smallest
    // design the best, larger ones scale it), by its height too (a short
    // split window does not grow it). Beside, the type stays.
    readonly property real headerScale: infoBeside ? 1 : Math.max(1, Math.min(width / 343, height / 764))
    // Landscape with B/S off: the waterfall's corner buttons sit in the
    // step row below it (Evgeny R0ACS).
    readonly property bool panButtonsBelow: landscape && !Engine.tuneRowsShown
    // CW paddles on a phone: dit at the left edge and dah at the right, the
    // Controls button between (portrait) or the step buttons (landscape), so
    // each thumb keys its own paddle. The halves share this state.
    readonly property bool splitPaddles: ptt.paddleMode && ptt.enabled
    QtObject {
        id: paddleState
        property bool dit: false
        property bool dah: false
        onDitChanged: Engine.setCwPaddleState(dit, dah)
        onDahChanged: Engine.setCwPaddleState(dit, dah)
    }
    // PTT height, shared with the drawer's copy of the button. PTT runs
    // along the bottom in both orientations; lower in landscape.
    readonly property real pttHeight: landscape ? Math.round(Theme.touchTarget * 1.2) : 64
    // Where PTT sits (roadmap 191; Setup › App › PTT): at the left the
    // bottom rows are mirrored (PTT, Macros, Controls from the left; the
    // drawer's own row the same, so PTT stays under the thumb); wide gives
    // PTT the page's width upright, Controls and Macros in a row above it
    // (on its side the page has one row for all: see pttWideSide).
    // Hidden (roadmap 565): the waterfall gets PTT's room, whatever else
    // keys goes on doing so, and TX ■ stands in the Controls button's row
    // while the radio transmits: no height changes, so nothing jumps.
    component TxStop: AppButton {
        readonly property bool offered: ptt.putAway && !ptt.digiHidden && (Engine.transmitting || Engine.tuning)
        objectName: "txStop"
        text: qsTr("TX ■")
        Accessible.name: qsTr("Transmitting, tap to stop")
        checked: true
        faceOn: Theme.transmit
        textOn: "white"
        font.bold: true
        focusPolicy: Qt.NoFocus
        Layout.preferredHeight: Theme.touchTarget
        onClicked: Engine.stopTransmit("TX stop on the phone page")
    }
    // Split CW paddles keep their sides whatever is chosen: dit left, dah
    // right.
    readonly property bool pttLeft: Engine.pttPlace === "left" && !splitPaddles
    readonly property bool pttWide: Engine.pttPlace === "wide" && !splitPaddles && !landscape
    // Wide with the phone on its side (roadmap 204): PTT in the middle of
    // the one row the page has there, the other buttons at its two sides
    // (the user's drawing, 2026-11-25: "leveä keskellä", as upright).
    readonly property bool pttWideSide: Engine.pttPlace === "wide" && !splitPaddles && landscape
    // Upright, the controls can take the whole screen (the button beside
    // Close): FTx then lists its decodes on the full height (Michael
    // Whaley). Kept while the app runs.
    property bool controlsFull: false
    // The on-screen keyboard's cover of the window's bottom, and the
    // navigation bar's (or home indicator's) share of it (Main.qml). The
    // page lies inside the bars, so its height tells neither.
    readonly property real keyboardCover: page.Window.window ? page.Window.window.keyboardCover || 0 : 0
    readonly property real barBottom: page.Window.window ? page.Window.window.barBottom || 0 : 0
    // Roadmap 323 (the user: "näyttö ei ole palkeissa kiinni nuo raot ovat
    // hukka tilaa"; option "C"), the same rule as the tablet page: 2 under
    // the app's top row, and the bottom row 2 above a navigation bar's or
    // home indicator's inset (they were half a spacing). From a bare window
    // edge and above the keyboard the row keeps half a spacing.
    readonly property real edgeGap: 2
    readonly property real bottomGap: keyboardCover > 0 || barBottom <= 0 ? Theme.spacing / 2 : edgeGap
    // Room to press under PTT while it stands right above the on-screen
    // keyboard (PttButton.touchBelow; OperatePage has the story).
    readonly property real pttTouchBelow: keyboardCover > 0 ? 32 : 0

    function formatMhz(mhz) {
        const hz = Math.round(mhz * 1e6)
        const mhzPart = Math.floor(hz / 1e6)
        const khzPart = Math.floor((hz % 1e6) / 1e3)
        const hzPart = hz % 1e3
        return mhzPart + "." + String(khzPart).padStart(3, "0") + "." + String(hzPart).padStart(3, "0")
    }

    // A layout switch (rotation, fold/unfold) destroys this page; a held
    // PTT must not outlive its button.
    // The Controls drawer open again on a page built anew while it was open
    // (a foldable's other screen): see Engine.controlsDrawerOpen.
    property bool leaving: false
    Component.onCompleted: {
        page.forceActiveFocus()
        if (Engine.controlsDrawerOpen)
            Qt.callLater(() => controlsDrawer.open())
    }
    Component.onDestruction: {
        leaving = true
        Engine.keyboardInDrawer = false
        Engine.keyboardOnPage = false
        Engine.stopTransmit("layout changed")
    }

    header: ToolBar {
        background: Rectangle { color: Theme.surface }
        topPadding: header.SafeArea.margins.top
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.spacing
            anchors.rightMargin: Theme.spacing
            Label {
                // Roadmap 383: the radio's name (given on the Connect page,
                // else its own); a tap shows the address, and back.
                objectName: "radioTitle"
                // With two radios (413 a) the other's name follows and a tap
                // turns to its page, in every layout.
                text: Engine.radioTitle + (Engine.other ? "  \u21c4  " + Engine.other.radioLabel : "")
                function act() {
                    if (Engine.other) Engine.other.showRadio()
                    else Engine.topRowAddress = !Engine.topRowAddress
                }
                color: Theme.textDim
                font.pixelSize: 15
                elide: Text.ElideRight
                Layout.fillWidth: true
                Accessible.role: Accessible.Button
                Accessible.name: Engine.other ? qsTr("%1: turn to %2").arg(Engine.radioTitle).arg(Engine.other.radioLabel)
                               : Engine.topRowAddress ? qsTr("%1: show the radio's name").arg(Engine.radioTitle)
                                                      : qsTr("%1: show the address").arg(Engine.radioTitle)
                Accessible.onPressAction: act()
                TapHandler { onTapped: parent.act() }
            }
            // Network quality (dot and ms); tap for the details.
            NetworkBadge {
                compact: true
                Accessible.onPressAction: networkDialog.open()
                TapHandler { onTapped: networkDialog.open() }
            }
            // App version and build, so a screenshot or report says which.
            Label {
                text: Engine.appVersion
                color: Theme.textDim
                font.pixelSize: 11
            }
            // Controls open from the button beside PTT (thumb reach); the
            // top row keeps only the rest.
            // The rest behind one button: a phone's top row has no room.
            // What does this do, asked from the page itself (WhatIsThis.qml).
            TopButton {
                objectName: "whatIsThisTop"
                // The narrowest phones have it in the ⋯ menu.
                visible: page.width >= 350
                text: "?"
                Accessible.name: qsTr("What does this do")
                checked: Theme.asking
                font.bold: true
                focusPolicy: Qt.NoFocus
                onClicked: Theme.asking = !Theme.asking
            }
            TopButton {
                id: moreButton
                objectName: "topMore"
                opensView: true
                text: "⋯"
                Accessible.name: qsTr("More")
                font.pixelSize: 22
                focusPolicy: Qt.NoFocus
                onClicked: moreMenu.popup(moreButton, 0, moreButton.height)
                AppMenu {
                    id: moreMenu
                    modal: true
                    dim: false
                    MenuItem { property bool opensView: true; text: qsTr("Radio Setup"); onTriggered: radioSetup.open() }
                    MenuItem {
                        objectName: "whatIsThisMenu"
                        visible: page.width < 350
                        height: visible ? implicitHeight : 0
                        text: qsTr("What does this do?")
                        onTriggered: Theme.asking = true
                    }
                    MenuItem { text: qsTr("Manual"); onTriggered: Qt.openUrlExternally(Engine.manualUrl) }
                    MenuItem { objectName: "moreSupport"; text: qsTr("Ask the support"); onTriggered: logPage.support() }
                    MenuItem { property bool opensView: true; text: qsTr("Log"); onTriggered: logPage.open() }
                    MenuItem {
                        // Already there, it leaves (roadmap 161).
                        text: Engine.bigButtons ? qsTr("Exit Big buttons") : qsTr("Big buttons")
                        onTriggered: Engine.bigButtons = !Engine.bigButtons
                    }
                    MenuItem { text: qsTr("Disconnect"); onTriggered: disconnectAsk.ask("the ⋯ menu's Disconnect") }
                }
            }
        }
    }

    GridLayout {
        id: grid
        anchors.fill: parent
        // Off under Big buttons, so no tap there reaches it; and hidden, so a
        // screen reader does not walk the page under the overlay (roadmap
        // 233, Justin Mann AI5OS) and nothing under it is drawn.
        enabled: !Engine.bigButtons
        visible: !Engine.bigButtons
        // The page's safe area, not the grid's own: the grid's margins move
        // the grid, which changes its own safe area (a binding loop that left
        // the layout unsettled after a rotation on Android).
        anchors.leftMargin: Theme.spacing / 2 + page.SafeArea.margins.left
        anchors.rightMargin: Theme.spacing / 2 + page.SafeArea.margins.right
        anchors.topMargin: page.edgeGap
        // 8 from a window's edge; none above a navigation bar, whose inset
        // the page ends above already (the row sat 8 higher than the drawer's
        // copy of it), nor over the keyboard.
        anchors.bottomMargin: page.bottomGap + (page.keyboardCover > 0
                                                   ? 0 : Math.max(page.SafeArea.margins.bottom, 8 - page.barBottom, 0))
        columns: 1
        columnSpacing: Theme.spacing / 2
        rowSpacing: Theme.spacing / 2

        // ---- receive view: frequency, bands, spectrum, steps; the full
        // width in both orientations ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing / 2

            // The top in three groups, the same on every device (272): (1) the
            // frequency, the mode and STEP; (2) the antennas, filter width and
            // AGC, SPLIT and the DSP flags; (3) the slice letter and TX,
            // speaker, lock, record and play, then TUNE, ATU and MEM (265).
            // On its side (2) and (3) stand beside (1), one over the other, as
            // on a tablet; else under it. The groups are never mixed into one
            // line.
            RowLayout {
                id: topRow
                Layout.fillWidth: true
                // Its own height, as before the calls pad: the chip's room
                // fills the row's height, and a layout fills in a direction
                // when any child does, so without this the row grew and took
                // the display's room on every phone (roadmap 376, as on a
                // tablet; found by classic-check before build 251).
                Layout.fillHeight: false
                spacing: Theme.spacing / 2
                Label {
                    id: topFrequency
                    text: page.formatMhz(Engine.frequencyMhz)
                    color: Theme.text
                    font.pixelSize: Math.round(30 * page.headerScale)
                    font.family: "monospace"
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Frequency %1 kHz").arg((Engine.frequencyMhz * 1000).toFixed(3))
                    Accessible.description: qsTr("Opens frequency entry")
                    Accessible.onPressAction: freqDialog.open()
                    TapHandler { onTapped: freqDialog.open() }
                }
                // The row as tall as the digits (or the two rows beside):
                // big enough to hit, so the mode and the step need no
                // finger margin of their own.
                ModeButton {
                    id: topMode
                    fontSize: Math.round(18 * page.headerScale)
                    minHeight: 0
                }
                StepButton {
                    fontSize: Math.round(13 * page.headerScale)
                    heightScale: 0
                    // Wider than the screen, the row pushed the whole page out
                    // at the right (475 c).
                    // On its side the same for the controls and VOX, TUNE, ATU
                    // and MEM beside it, which ran out at the right (475 e).
                    showTitle: topFrequency.implicitWidth + topMode.implicitWidth + fullWidth
                               + 2 * topRow.spacing + Theme.spacing / 2
                               + (page.infoBeside ? topRow.spacing + Theme.spacing / 2 + sideControls.tightControlsW
                                                    + 2 * 4 + sideTuneGroup.looseWidth : 0) <= grid.width
                    Layout.leftMargin: Theme.spacing / 2
                }
                ColumnLayout {
                    id: besideColumn
                    visible: page.infoBeside
                    spacing: 0
                    Layout.leftMargin: Theme.spacing / 2
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    InfoPanel {
                        id: besideFlags
                        showStep: false
                        showIdentity: false
                        showControls: false
                        singleLine: true
                        rowScale: 0.66
                        clip: true
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        // Roadmap 399: record and play up here while they fit;
                        // this room narrows as the row widens, hence the margin.
                        flagsRoom: page.infoBeside ? width : -1
                        recPlayMargin: 0.5
                    }
                    RowLayout {
                        spacing: 4
                        Layout.fillWidth: true
                        InfoPanel {
                            id: sideControls
                            showStep: false
                            showCore: false
                            showOptions: false
                            singleLine: true
                            rowScale: 0.66
                            iconW: Math.round(Theme.touchTarget * 0.66)
                            recPlayFrom: besideFlags
                            compactWhenCrowded: true
                            controlsRoom: page.infoBeside ? grid.width - besideColumn.x - sideTuneGroup.looseWidth - 2 * 4 : -1
                        }
                        // At the row's end, as upright.
                        Item { Layout.fillWidth: true }
                        CwTuneMark { id: sideTune; unit: 10; textPx: 11; Layout.rightMargin: 6 }
                        TuneGroup {
                            id: sideTuneGroup
                            tight: page.infoBeside && besideColumn.x + sideControls.tightControlsW + 2 * 4 + looseWidth > grid.width
                        }
                    }
                }
                // Upright: the room at the row's end holds the calls pad's
                // chip (CallChip.qml), down over the free end of the flags
                // line under it when that line leaves the room. A wide
                // frequency or step (14.244.000, 100 Hz) leaves the row too
                // little room: the chip then sits on the flags line's free
                // end alone, so it never goes missing.
                Item {
                    id: callsRoom
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !page.infoBeside
                    readonly property real flagsFree: flagsLine.visible ? flagsLine.width - flagsLine.implicitWidth - 12 : 0
                    readonly property bool roomy: width >= 64
                    readonly property bool overFlags: flagsFree > Math.min(width, 130)
                    // The chip wants the flags line's end (roadmap 399: record
                    // and play then make way); from the frequency row's room
                    // alone, never from the flags line's.
                    readonly property bool chipOnFlags: Engine.callsPad && !roomy
                        && CallsModes.shown(Engine.mode)
                    CallChip {
                        id: headerCalls
                        anchors.right: parent.right
                        y: callsRoom.roomy ? 0 : parent.height
                        width: callsRoom.roomy ? Math.min(parent.width, 130) : Math.min(130, callsRoom.flagsFree)
                        height: callsRoom.roomy ? parent.height + (callsRoom.overFlags ? flagsLine.height : 0)
                                                : flagsLine.height
                        z: 2
                        visible: Engine.callsPad && width >= 64 && height >= 24
                                 && CallsModes.shown(Engine.mode)
                    }
                    CwTuneMark {
                        id: headerTune
                        place: !headerCalls.visible && parent.width >= implicitWidth
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            // Upright, tight under the frequency row: (2) and (3).
            InfoPanel {
                id: flagsLine
                visible: !page.infoBeside
                showStep: false
                showIdentity: false
                showControls: false
                singleLine: true
                rowScale: 0.66
                fontScale: page.headerScale
                Layout.fillWidth: true
                Layout.topMargin: -Theme.spacing / 2
                // Roadmap 399: record and play up here while they fit (the
                // grid's width: this row spans it), and while the calls
                // pad's chip does not need the row's end (a wide frequency
                // leaves it no room up in the frequency row): the chip has
                // only this place, record and play have the controls row.
                flagsRoom: page.infoBeside ? -1
                           : grid.width - (callsRoom.chipOnFlags ? 130 + 12 : 0)
            }
            RowLayout {
                visible: !page.infoBeside
                Layout.fillWidth: true
                Layout.topMargin: -Theme.spacing / 2
                spacing: 4
                InfoPanel {
                    showStep: false
                    showCore: false
                    showOptions: false
                    singleLine: true
                    rowScale: 0.66
                    fontScale: page.headerScale
                    // The icons' slots a little narrower, so the tune
                    // buttons fit on a 343 pt phone at 115 % text.
                    iconW: Math.round(Theme.touchTarget * 0.66 * page.headerScale)
                    recPlayFrom: flagsLine
                    compactWhenCrowded: true
                    controlsRoom: page.infoBeside ? -1 : grid.width - uprightTune.implicitWidth - 2 * 4
                }
                Item { Layout.fillWidth: true }
                TuneGroup {
                    id: uprightTune
                    fontScale: page.headerScale
                }
            }

            // Horizontally scrolling band strip. Left out in very low
            // landscape (a phone's outer screen, small iPhones), where the
            // display needs the room; the Band button on it picks bands.
            RowLayout {
                visible: !(page.landscape && Theme.tightHeight) && Engine.tuneRowsShown
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    orientation: ListView.Horizontal
                    spacing: 4
                    clip: true
                    visible: Engine.bandsAvailable
                    model: Engine.shownBands
                    delegate: AppButton {
                        required property string modelData
                        text: modelData
                        leftPadding: 2
                        rightPadding: 2
                        width: Theme.buttonWidth
                        height: Theme.touchTarget
                        checked: Engine.activeBand === modelData
                        onClicked: Engine.selectBand(modelData)
                        opacity: bandMarks.dim
                        BandMarks { id: bandMarks; anchors.fill: parent; band: modelData; lit: parent.checked }
                    }
                }
            }

            SliceBar {
                id: sliceBar
                Layout.fillWidth: true
                compact: true
            }

            PanadapterView {
                id: pan
                Layout.fillWidth: true
                Layout.fillHeight: true
                rfLabelWidth: sliceBar.rightMeterWidth
                buttonsBelow: page.panButtonsBelow
                // The band row is left out there, or hidden by B/S: Band
                // picks the bands.
                bandPicker: (page.landscape && Theme.tightHeight) || !Engine.tuneRowsShown
                tuneRowsToggle: true
                // Lower in a short portrait window (a near-square split
                // window), so PTT stays on screen.
                Layout.minimumHeight: page.landscape ? 90 : page.height < 620 ? 100 : 160
                // A swipe in the open drawer must not tune.
                covers: [controlsDrawer.background]
                // Roadmap 449: where the top shows no calls pad box (upright
                // in CW, whose flags line also carries APF and QSK; on its
                // side, where the top has no place for it), the view shows it
                // at the spectrum's top left corner, as on a tablet (417).
                callsFallback: !headerCalls.visible
                tuneFallback: !headerTune.visible && !sideTune.visible
                callsBoxWidth: 120
                callsBoxHeight: 36
            }

            // Portrait: only the step buttons, gone with B/S. Landscape: the
            // controls button and PTT stay when B/S hides the steps.
            RowLayout {
                id: stepRow
                visible: page.landscape || Engine.tuneRowsShown
                Layout.fillWidth: true
                spacing: 4
                // PTT at the left (roadmap 191): PTT, Controls and Macros
                // start the row, as they end it otherwise.
                PttButton {
                    objectName: "pagePttLeft"
                    touchBelow: page.pttTouchBelow
                    visible: page.landscape && page.pttLeft && !controlsDrawer.visible && !away
                    Layout.preferredWidth: Math.max(150, page.width * 0.2)
                    Layout.preferredHeight: Theme.touchTarget
                    fontPx: 22
                }
                AppButton {
                    visible: page.landscape && page.pttLeft
                    Accessible.name: qsTr("Controls")
                    contentItem: Item {
                        MenuIcon { anchors.centerIn: parent; width: 20; height: 16 }
                    }
                    Layout.preferredWidth: Theme.touchTarget * 1.2
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: controlsDrawer.open()
                }
                AppButton {
                    objectName: "macrosButton"
                    visible: page.landscape && page.pttLeft && macrosPanel.available
                    text: Engine.macroRepeatSlot.length > 0 ? "↻ " + Engine.macroRepeatSlot : qsTr("Macros")
                    Accessible.name: Engine.macroRepeatSlot.length > 0 ? qsTr("Macros, %1 repeating").arg(Engine.macroRepeatSlot) : qsTr("Macros")
                    warn: Engine.macroRepeatSlot.length > 0
                    font.pixelSize: 13
                    checked: macrosPanel.opened
                    focusPolicy: Qt.NoFocus
                    leftPadding: 4
                    rightPadding: 4
                    Layout.preferredWidth: Math.max(Theme.touchTarget * 1.4, implicitWidth)
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: macrosPanel.opened ? macrosPanel.close() : macrosPanel.open()
                }
                PttButton {
                    visible: page.landscape && page.splitPaddles && !controlsDrawer.visible
                    paddleSide: "left"
                    paddleState: paddleState
                    Layout.preferredWidth: Math.max(110, page.width * 0.15)
                    Layout.preferredHeight: Theme.touchTarget
                    fontPx: 22
                }
                // Step buttons: land on round frequencies (tuneByHz); FM
                // channel steps take the radio's STEP (Theme.stepButtons).
                // The steps down, then the steps up: PTT stands between them
                // when it is wide (roadmap 204), and takes the room the row
                // has, a third of it at least; the steps then keep to their
                // own width and give way.
                Component {
                    id: stepButton
                    AppButton {
                        required property int modelData
                        text: (modelData > 0 ? "+" : "−") + Theme.stepLabel(Math.abs(modelData))
                        leftPadding: 1
                        rightPadding: 1
                        Layout.fillWidth: true
                        Layout.minimumWidth: 30
                        Layout.preferredWidth: Theme.buttonWidth
                        Layout.maximumWidth: middlePtt.visible ? Theme.buttonWidth : 100000
                        Layout.preferredHeight: Theme.touchTarget
                        // Held: steps on (Larry Averbeck), from 0.4 s, 8 a second.
                        autoRepeat: true
                        autoRepeatDelay: 400
                        autoRepeatInterval: 125
                        onClicked: {
                            Engine.haptic("step")
                            Engine.tuneByHz(modelData)
                        }
                    }
                }
                Repeater {
                    model: Engine.tuneRowsShown
                           ? Theme.stepButtons(Engine.stepHz, Engine.radioStepButtons).filter(hz => hz < 0) : []
                    delegate: stepButton
                }
                PttButton {
                    id: middlePtt
                    objectName: "pagePttMiddle"
                    touchBelow: page.pttTouchBelow
                    visible: page.pttWideSide && Engine.tuneRowsShown && !controlsDrawer.visible && !away
                    Layout.fillWidth: true
                    Layout.minimumWidth: Math.max(150, Math.round(stepRow.width * 0.3))
                    Layout.preferredWidth: Math.max(150, Math.round(stepRow.width * 0.3))
                    Layout.preferredHeight: Theme.touchTarget
                    fontPx: 22
                }
                Repeater {
                    model: Engine.tuneRowsShown
                           ? Theme.stepButtons(Engine.stepHz, Engine.radioStepButtons).filter(hz => hz > 0) : []
                    delegate: stepButton
                }
                // With the steps hidden the controls button and PTT stay at
                // the right, where the thumb finds them. In landscape the
                // waterfall's corner buttons come down into the room the
                // steps left (Evgeny R0ACS): − + Band B/S on the zoom
                // buttons' side, + Slice / + Pan on the other, mirrored by
                // View › Zoom buttons as on the waterfall.
                RowLayout {
                    visible: !Engine.tuneRowsShown
                    Layout.fillWidth: true
                    spacing: 2
                    layoutDirection: Engine.displayButtonsRight ? Qt.RightToLeft : Qt.LeftToRight
                    Repeater {
                        model: page.panButtonsBelow
                               ? (Engine.displayButtonsRight
                                  ? [{ label: "+", factor: 0.5 }, { label: "−", factor: 2.0 }]
                                  : [{ label: "−", factor: 2.0 }, { label: "+", factor: 0.5 }])
                               : []
                        delegate: AppButton {
                            required property var modelData
                            objectName: modelData.factor > 1 ? "zoomOutButtonBelow" : "zoomInButtonBelow"
                            text: modelData.label
                            Accessible.name: modelData.factor > 1 ? qsTr("Zoom out") : qsTr("Zoom in")
                            font.pixelSize: Math.round(Theme.buttonFont * 1.3)
                            padding: 0
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: pan.cornerButtonWidth
                            Layout.preferredHeight: Theme.touchTarget
                            onClicked: Engine.zoom(modelData.factor)
                        }
                    }
                    AppButton {
                        objectName: "bandZoomButtonBelow"
                        visible: page.panButtonsBelow
                        text: qsTr("Band")
                        checked: !!Engine.panDisplay.bandZoom
                        font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                        leftPadding: 8
                        rightPadding: 8
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: pan.openBandChooser()
                    }
                    AppButton {
                        objectName: "tuneRowsButtonBelow"
                        visible: page.panButtonsBelow
                        text: qsTr("B/S ▲")
                        Accessible.name: qsTr("Band row and step buttons")
                        Accessible.description: qsTr("Hidden; tap to show them")
                        font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                        leftPadding: 8
                        rightPadding: 8
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: Engine.tuneRowsShown = true
                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.radius
                            color: "transparent"
                            border.color: Theme.warning
                            border.width: 2
                        }
                    }
                    Item {
                        visible: !middlePttBelow.visible
                        Layout.fillWidth: true
                    }
                    // Wide: PTT in the room between the two groups.
                    PttButton {
                        id: middlePttBelow
                        objectName: "pagePttMiddle"
                        touchBelow: page.pttTouchBelow
                        visible: page.pttWideSide && !controlsDrawer.visible && !away
                        Layout.fillWidth: true
                        Layout.leftMargin: 2
                        Layout.rightMargin: 2
                        Layout.preferredHeight: Theme.touchTarget
                        fontPx: 22
                    }
                    Repeater {
                        model: page.panButtonsBelow
                               ? [{ label: qsTr("+ Slice"), pan: false }, { label: qsTr("+ Pan"), pan: true }]
                               : []
                        delegate: AppButton {
                            required property var modelData
                            visible: modelData.pan ? Engine.canAddPanadapter : Engine.canAddSlice
                            text: modelData.label
                            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                            leftPadding: 2
                            rightPadding: 2
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: Math.max(pan.cornerButtonWidth, implicitContentWidth + 6)
                            Layout.preferredHeight: Theme.touchTarget
                            onClicked: modelData.pan ? Engine.addPanadapter() : Engine.addSlice()
                        }
                    }
                }
                // Landscape: the macros, the controls button and PTT end
                // this row, so the low screen keeps its height for the
                // spectrum.
                AppButton {
                    objectName: "macrosButton"
                    visible: page.landscape && !page.pttLeft && macrosPanel.available
                    text: Engine.macroRepeatSlot.length > 0 ? "↻ " + Engine.macroRepeatSlot : qsTr("Macros")
                    Accessible.name: Engine.macroRepeatSlot.length > 0 ? qsTr("Macros, %1 repeating").arg(Engine.macroRepeatSlot) : qsTr("Macros")
                    warn: Engine.macroRepeatSlot.length > 0
                    font.pixelSize: 13
                    checked: macrosPanel.opened
                    focusPolicy: Qt.NoFocus
                    leftPadding: 4
                    rightPadding: 4
                    Layout.preferredWidth: Math.max(Theme.touchTarget * 1.4, implicitWidth)
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: macrosPanel.opened ? macrosPanel.close() : macrosPanel.open()
                }
                AppButton {
                    visible: page.landscape && !page.pttLeft
                    Accessible.name: qsTr("Controls")
                    contentItem: Item {
                        MenuIcon { anchors.centerIn: parent; width: 20; height: 16 }
                    }
                    Layout.preferredWidth: Theme.touchTarget * 1.2
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: controlsDrawer.open()
                }
                // Hidden while the drawer is open: the drawer carries its own,
                // and on some devices (Android insets) this one would peek out
                // under it as a second PTT.
                PttButton {
                    objectName: "pagePttSide"
                    touchBelow: page.pttTouchBelow
                    visible: page.landscape && !page.pttLeft && !page.pttWideSide && !controlsDrawer.visible && !away
                    paddleSide: page.splitPaddles ? "right" : "both"
                    paddleState: page.splitPaddles ? paddleState : null
                    Layout.preferredWidth: page.splitPaddles ? Math.max(110, page.width * 0.15) : Math.max(150, page.width * 0.2)
                    Layout.preferredHeight: Theme.touchTarget
                    fontPx: 22
                }
                TxStop {
                    visible: page.landscape && offered && !controlsDrawer.visible
                    Layout.preferredWidth: Theme.touchTarget * 1.4
                }
            }
        }

        // ---- Portrait: PTT along the bottom, the controls button beside it
        // (landscape puts both at the end of the step row); the controls
        // live in a drawer. ----
        ColumnLayout {
            visible: !page.landscape
            Layout.fillWidth: true
            spacing: Theme.spacing / 2

            Label {
                Layout.fillWidth: true
                visible: Engine.pttLine !== ""
                text: Engine.pttLine
                color: Theme.textDim
                font.pixelSize: 12
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            // No power / SWR line here while transmitting (roadmap 312): it
            // came with the first phone page, when its S meter was the only
            // meter; the meters show their transmit choices (Power, SWR ...)
            // now, and the line made the block a line taller while keyed.
            // PTT across the page (roadmap 191): Controls and Macros in
            // their own row above it, a button's height.
            RowLayout {
                id: wideRow
                visible: page.pttWide
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                AppButton {
                    Accessible.name: qsTr("Controls")
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: controlsDrawer.open()
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent
                            spacing: 8
                            MenuIcon { width: 18; height: 14; anchors.verticalCenter: parent.verticalCenter }
                            Label {
                                Accessible.ignored: true
                                text: qsTr("Controls")
                                color: Theme.buttonText
                                font.pixelSize: 15
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
                AppButton {
                    objectName: "macrosButton"
                    visible: macrosPanel.available
                    text: Engine.macroRepeatSlot.length > 0 ? "↻ " + Engine.macroRepeatSlot : qsTr("Macros")
                    Accessible.name: Engine.macroRepeatSlot.length > 0 ? qsTr("Macros, %1 repeating").arg(Engine.macroRepeatSlot) : qsTr("Macros")
                    warn: Engine.macroRepeatSlot.length > 0
                    font.pixelSize: 15
                    checked: macrosPanel.opened
                    focusPolicy: Qt.NoFocus
                    leftPadding: 6
                    rightPadding: 6
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: macrosPanel.opened ? macrosPanel.close() : macrosPanel.open()
                }
            }
            RowLayout {
                id: pttRow
                // Wide with PTT hidden by FT8 / FT4: nothing is left in the
                // row (Controls and Macros are in the row above), and its
                // spacing goes to the waterfall too.
                visible: !(page.pttWide && ptt.away)
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                layoutDirection: page.pttLeft ? Qt.RightToLeft : Qt.LeftToRight
                PttButton {
                    visible: page.splitPaddles && !controlsDrawer.visible
                    paddleSide: "left"
                    paddleState: paddleState
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: page.pttHeight
                    fontPx: 26
                }
                AppButton {
                    visible: !page.pttWide
                    Accessible.name: qsTr("Controls")
                    // Without PTT (FT8 / FT4) a plain full-width row, so the
                    // waterfall gets the height.
                    Layout.preferredWidth: Math.max(110, page.width * 0.22)
                    Layout.fillWidth: ptt.away
                    Layout.preferredHeight: ptt.away ? Theme.touchTarget : page.pttHeight
                    onClicked: controlsDrawer.open()
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent
                            spacing: 8
                            MenuIcon { width: 18; height: 14; anchors.verticalCenter: parent.verticalCenter }
                            Label {
                                Accessible.ignored: true
                                text: qsTr("Controls")
                                color: Theme.buttonText
                                font.pixelSize: 15
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
                // The macros of this mode a tap from PTT (MacrosPanel).
                AppButton {
                    objectName: "macrosButton"
                    visible: macrosPanel.available && !page.pttWide
                    text: Engine.macroRepeatSlot.length > 0 ? "↻ " + Engine.macroRepeatSlot : qsTr("Macros")
                    Accessible.name: Engine.macroRepeatSlot.length > 0 ? qsTr("Macros, %1 repeating").arg(Engine.macroRepeatSlot) : qsTr("Macros")
                    warn: Engine.macroRepeatSlot.length > 0
                    font.pixelSize: 15
                    checked: macrosPanel.opened
                    focusPolicy: Qt.NoFocus
                    leftPadding: 6
                    rightPadding: 6
                    Layout.preferredWidth: Math.max(76, implicitWidth)
                    Layout.preferredHeight: ptt.away ? Theme.touchTarget : page.pttHeight
                    onClicked: macrosPanel.opened ? macrosPanel.close() : macrosPanel.open()
                }
                PttButton {
                    id: ptt
                    objectName: "pagePtt"
                    touchBelow: page.pttTouchBelow
                    visible: !controlsDrawer.visible && !away
                    paddleSide: page.splitPaddles ? "right" : "both"
                    paddleState: page.splitPaddles ? paddleState : null
                    Layout.fillWidth: true
                    Layout.preferredWidth: page.splitPaddles ? 1 : -1
                    Layout.preferredHeight: page.pttHeight
                    fontPx: 26
                }
                TxStop {
                    visible: offered && !controlsDrawer.visible
                    Layout.preferredWidth: Math.max(110, page.width * 0.22)
                }
                // Wide: PTT is the row's only button, and it hides behind
                // the open drawer (which has its own). Its room is kept: an
                // empty row would stretch and push the page up under the
                // drawer.
                Item {
                    visible: page.pttWide && controlsDrawer.visible && !ptt.away
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.pttHeight
                }
            }
        }
    }

    // The mode's macros over the display, above the PTT row (Tyler Akerman
    // K0OTC); the drawer opening closes it.
    MacrosPanel {
        id: macrosPanel
        anchorItem: page.landscape ? stepRow : page.pttWide ? wideRow : pttRow
    }

    // A text field in the controls drawer or the macros panel that lets go
    // gives the keys back to the page, not to the drawer's own focus scope
    // (OperatePage.keysBackFromDrawers; a phone with a hardware keyboard
    // has Space as PTT too).
    Connections {
        target: page.Window.window
        function onActiveFocusItemChanged() { Qt.callLater(page.keysBackFromDrawers) }
    }
    function keysBackFromDrawers() {
        const w = page.Window.window
        if (!w || page.leaving || page.activeFocus)
            return
        const f = w.activeFocusItem
        if (!f || f.cursorRectangle !== undefined)
            return
        for (let p = f; p; p = p.parent) {
            // The panel's own item around its content too: with a notice over
            // the display as Controls opens, that is what has the keys.
            if (p === controlsDrawer.contentItem.parent || p === macrosPanel.contentItem.parent) {
                page.forceActiveFocus()
                return
            }
        }
    }

    // Controls slide in over the waterfall: from the right in landscape, from
    // the bottom in portrait. No dimming, so the waterfall stays visible; a
    // tap outside or a swipe back closes it. Edge swipes do not open it
    // (dragMargin 0): in landscape the PTT strip shares that edge, and a PTT
    // press must never turn into a drawer drag.
    Drawer {
        id: controlsDrawer
        objectName: "controlsDrawer"
        // The screen reader opens it in the shown tab (MobileEngineScreenReader.cpp).
        property Item screenReaderStart: phoneDrawerPanel.currentContent
        edge: page.landscape ? Qt.RightEdge : Qt.BottomEdge
        width: page.landscape ? Math.min(page.width * 0.5, 460) : page.width
        // Its own height counts above what covers the window's bottom: the
        // keyboard, or the navigation bar (Qt pads the content by that).
        height: page.landscape || page.controlsFull ? (parent ? parent.height : page.height)
                                                    : Math.min(page.height * 0.55, 520) + Math.max(page.keyboardCover, page.barBottom)
        // To the window's edges: Qt otherwise keeps popups inside the safe
        // area (above Android's navigation bar) and the drawer stopped short
        // of the page's bottom row. The content below keeps the insets.
        margins: 0
        // The on-screen keyboard over the drawer's lower part (roadmap 142):
        // a drawer reaching the window's bottom keeps its controls and PTT
        // above it (Qt places a bottom drawer at the window's edge whatever
        // its margins, so it grows by the keyboard instead and pads that).
        // The keyboard's own cover, not the window's height less the page's:
        // that counts the status and navigation bars too, and lifted Close
        // and PTT by them with no keyboard up (roadmap 169).
        readonly property real keyboardOver: (edge === Qt.BottomEdge || height >= page.Window.height - 1)
                                             ? page.keyboardCover : 0
        dim: false
        dragMargin: 0
        // The transmission goes on (roadmap 600, Michel Rougié F5GNM): the
        // drawer has a PTT of its own where the page's was. With PTT put away
        // what keyed it (Space, a Bluetooth button) ends it.
        onAboutToShow: {
            macrosPanel.close()
            Engine.setCwKey(false, "controls drawer opened")
        }
        onOpened: Engine.controlsDrawerOpen = true
        onClosed: if (!page.leaving) Engine.controlsDrawerOpen = false
        background: Rectangle {
            color: Theme.surface
            // Light: opaque, as the page's dark text showed through.
            opacity: Theme.light ? 1 : 0.96
            radius: Theme.radius
            RealPaint {}
        }

        // The controls scroll above the drawer's own PTT/KEY, which sits where
        // the page's button is: the drawer never covers it.
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.spacing
            // Qt already pads a popup's content by the safe area; on top of
            // that the same bottom inset as the page's own bottom row, so the
            // drawer's PTT lands where the page's was.
            anchors.bottomMargin: controlsDrawer.keyboardOver > 0
                                  ? Theme.spacing / 2 + Math.max(0, controlsDrawer.keyboardOver - controlsDrawer.SafeArea.margins.bottom)
                                  : page.bottomGap + Math.max(0, 8 - controlsDrawer.SafeArea.margins.bottom)
            spacing: Theme.spacing
            ControlsPanel {
                id: phoneDrawerPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                // A spot's Tune (roadmap 137): its mode's tab, the drawer
                // opened by an alert's Tune.
                Connections {
                    target: Engine
                    function onControlsSectionRequested(name, open) {
                        phoneDrawerPanel.showSection(name)
                        if (open && !controlsDrawer.opened)
                            controlsDrawer.open()
                    }
                }
            }
            // PTT across the page (roadmap 191): Close and the height arrow
            // in the row above it, where the page has Controls and Macros.
            RowLayout {
                visible: page.pttWide
                Layout.fillWidth: true
                // The page's bottom rows are half a spacing apart, the
                // drawer's a whole one: Close lands on the page's Controls.
                Layout.bottomMargin: -Theme.spacing / 2
                spacing: Theme.spacing / 2
                AppButton {
                    objectName: "closeControls"
                    Layout.fillWidth: true
                    Accessible.name: qsTr("Close controls")
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: controlsDrawer.close()
                    contentItem: Label {
                        text: qsTr("Close")
                        color: Theme.buttonText
                        font.pixelSize: 15
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                AppButton {
                    objectName: "fullControls"
                    Accessible.name: page.controlsFull ? qsTr("Smaller controls") : qsTr("Full-screen controls")
                    Layout.preferredWidth: Theme.touchTarget
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: page.controlsFull = !page.controlsFull
                    contentItem: Item {
                        Caret {
                            anchors.centerIn: parent
                            size: 16
                            rotation: page.controlsFull ? 0 : 180
                        }
                    }
                }
            }
            // Close where the Controls button was, so the same spot opens and
            // closes the drawer without a tap on the spectrum.
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                layoutDirection: page.pttLeft ? Qt.RightToLeft : Qt.LeftToRight
                PttButton {
                    visible: page.splitPaddles
                    paddleSide: "left"
                    paddleState: paddleState
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: page.pttHeight
                    fontPx: 26
                }
                AppButton {
                    objectName: "closeControls"
                    visible: !page.pttWide
                    Layout.fillWidth: ptt.away
                    Accessible.name: qsTr("Close controls")
                    Layout.preferredWidth: Math.max(110, page.width * 0.22)
                    Layout.preferredHeight: ptt.away ? Theme.touchTarget : page.pttHeight
                    onClicked: controlsDrawer.close()
                    contentItem: Label {
                        text: qsTr("Close")
                        color: Theme.buttonText
                        font.pixelSize: 15
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                // Full screen and back (upright only: on its side the drawer
                // already runs the window's height).
                AppButton {
                    objectName: "fullControls"
                    visible: !page.landscape && !page.pttWide
                    Accessible.name: page.controlsFull ? qsTr("Smaller controls") : qsTr("Full-screen controls")
                    Layout.preferredWidth: Theme.touchTarget
                    Layout.preferredHeight: ptt.away ? Theme.touchTarget : page.pttHeight
                    onClicked: page.controlsFull = !page.controlsFull
                    contentItem: Item {
                        Caret {
                            anchors.centerIn: parent
                            size: 16
                            rotation: page.controlsFull ? 0 : 180
                        }
                    }
                }
                PttButton {
                    objectName: "drawerPtt"
                    touchBelow: page.pttTouchBelow
                    visible: !away
                    paddleSide: page.splitPaddles ? "right" : "both"
                    paddleState: page.splitPaddles ? paddleState : null
                    Layout.fillWidth: true
                    Layout.preferredWidth: page.splitPaddles ? 1 : -1
                    Layout.preferredHeight: page.pttHeight
                    fontPx: 26
                }
                TxStop {
                    visible: offered
                    Layout.preferredWidth: Math.max(110, page.width * 0.22)
                }
            }
        }
    }

    // Big buttons (roadmap 55) over the whole page, which keeps the keyboard
    // (Space and a Bluetooth PTT button key, the arrows tune). Made only
    // while on, so it costs nothing hidden.
    Loader {
        anchors.fill: parent
        z: 100
        active: Engine.bigButtons
        sourceComponent: BigButtonsView {
            formatMhz: page.formatMhz
            marginLeft: page.SafeArea.margins.left
            marginRight: page.SafeArea.margins.right
            marginTop: page.SafeArea.margins.top
            marginBottom: page.SafeArea.margins.bottom
            onFrequencyTapped: freqDialog.open()
        }
    }
    Connections {
        target: Engine
        function onBigButtonsChanged() {
            if (Engine.bigButtons) {
                controlsDrawer.close()
                macrosPanel.close()
            }
            page.forceActiveFocus()
        }
    }
    LogPage { id: logPage; view: "phone" }
    // Roadmap 353 (Larry Averbeck W9FLA: "Several times I've inadvertently
    // touched the Close button with an instant response", it was Disconnect;
    // the user chose a question over a hold, 2026-12-12): Disconnect ends the
    // session only after a Yes.
    AppDialog {
        id: disconnectAsk
        objectName: "disconnectAsk"
        property string why: ""
        function ask(reason) { why = reason; open() }
        anchors.centerIn: parent
        modal: true
        title: qsTr("Disconnect from the radio?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: Engine.disconnectRadio(why)
    }
    NetworkDialog { id: networkDialog }
    RadioSetupPage { id: radioSetup }
    Connections {
        target: Engine
        function onSetupRequested(section) {
            radioSetup.section = section
            radioSetup.open()
        }
    }
    SetupSuggestion { onSetupRequested: radioSetup.open() }
    HintsDialog { onClosed: page.forceActiveFocus() }
    FrequencyDialog {
        id: freqDialog
        onClosed: page.forceActiveFocus()
    }
}
