import QtQuick
import QtQuick.Controls
import AetherMobile
import QtQuick.Layouts
import "PanLayout.js" as PanLayout
import "CallsModes.js" as CallsModes

Page {
    id: page
    focus: true

    // ── Own layouts (roadmap 113, Larry Averbeck W9FLA) ─────────────────
    // The operator's arrangement of the blocks below (LayoutCanvas), the
    // desktop's Workspace Canvas on a touch screen; Classic (the grid) when
    // none is in use or the layout has none for this orientation yet.
    readonly property QtObject ws: Engine.workspace
    readonly property string orientation: portrait ? "port" : "land"
    property bool layoutEditing: false
    // Classic on screen for a moment, to be measured into a new arrangement.
    property bool measuringClassic: false
    readonly property bool canvasOn: ws.canvas && !measuringClassic && (ws.revision, ws.hasArrangement(orientation))
    readonly property bool canvasControls: canvasOn && blockControls.shown
    readonly property var blockTitles: ({
        frequency: qsTr("Frequency"), mode: qsTr("Mode"), stepsize: qsTr("Step size"), info: qsTr("Antennas and AGC"), bands: qsTr("Bands"),
        slices: qsTr("Slices"), meter1: qsTr("Meter 1"), meter2: qsTr("Meter 2"),
        display: qsTr("Display"), steps: qsTr("Steps"),
        controls: qsTr("Controls"), macros: qsTr("Macros"), ptt: qsTr("PTT"),
        zoom: qsTr("Zoom − +"), tune: qsTr("TUNE, ATU, MEM"), band: qsTr("Band button"), bs: qsTr("B/S"), addslice: qsTr("+ Slice"), addpan: qsTr("+ Pan"),
        infoicons: qsTr("Slice and icons"), infoflags: qsTr("SPLIT and DSP"),
        knob: qsTr("VFO knob"), profiles: qsTr("Profiles"), calls: qsTr("Calls pad"),
        display2: qsTr("Display 2"), display3: qsTr("Display 3"), display4: qsTr("Display 4"),
        maestroRx: qsTr("Slice knobs"), maestroTx: qsTr("Transmit keys"), maestroKeys: qsTr("A / B keys"),
        maestroStep: qsTr("Step / Lock keys"),
        kx3Band: qsTr("KX3 band keys"), kx3Tx: qsTr("KX3 transmit keys"), kx3Mode: qsTr("KX3 mode keys"),
        kx3Knobs: qsTr("KX3 knobs"), kx3B: qsTr("KX3 B knob"), kx3Lcd: qsTr("KX3 display"),
        knobB: qsTr("VFO knob B"), rotator: qsTr("Rotator"),
        captions: qsTr("Live translation")
    })
    readonly property var closedBlocks: {
        const out = []
        for (const it of canvasArea.items) {
            // Offered while a rotator is set up (Setup › Amp › Rotator).
            if (it.block === "rotator" && Engine.rotators.length === 0) continue
            if (it.block === "captions" && !Engine.translation) continue
            if (it.closed) out.push({ block: it.block, title: blockTitles[it.block] || it.block })
        }
        return out
    }

    // Hardware keyboard (Magic Keyboard): arrows tune by step (Shift x10),
    // +/- zoom, F opens direct entry, F1-F12 send the CW memories, Esc stops
    // CW text. Space is hold-to-talk: press keys,
    // release unkeys, auto-repeat is ignored, and losing focus unkeys.
    // A hardware keyboard: tuning, zoom, frequency entry, F-key macros,
    // Space PTT and the CW paddles (shared with the phone page).
    OperateKeys {
        id: operateKeys
        page: page
        freqDialog: freqDialog
        drawer: controlsDrawer
        macros: macrosPanel
    }
    Keys.onPressed: (event) => { if (operateKeys.press(event)) event.accepted = true }
    Keys.onReleased: (event) => { if (operateKeys.release(event)) event.accepted = true }
    // The engine keys Space PTT from GameController (iOS) only while the
    // page has the keyboard.
    Binding { target: Engine; property: "keyboardOnPage"; value: page.activeFocus && !page.layoutEditing }
    // While a layout is edited the learned PTT key keys nothing either (121).
    Binding { target: Engine; property: "layoutEditing"; value: page.layoutEditing }
    onActiveFocusChanged: operateKeys.pageFocusChanged(activeFocus)
    // Roadmap 566: the ready-made layout in use, by its name in the list.
    readonly property string face: !ws.canvas ? "" : ws.activeLabel === "Maestro" ? "maestro"
                                 : ws.activeLabel.startsWith("KX3") ? "kx3" : ws.activeLabel === "Radio face" ? "radioface" : ""
    Binding { target: Theme; property: "face"; value: page.face }
    background: Rectangle { color: Theme.background; RealPaint { plate: false } }

    // Layout adapts from the 12.9" iPad Pro (1366x1024 pt) down to 1024x768
    // and portrait: smaller type below 1200 pt, controls stacked under the
    // spectrum in portrait, and a scrolling control column so nothing is cut.
    readonly property bool compact: width < 1200
    // The info panel stays beside the frequency in two rows, as in a wide
    // window: where the row does not fit, the frequency and the panel's
    // type shrink to fit it (a foldable's inner screen upright has 676 of
    // the 700 the row needs; the panel went under the frequency there and
    // the two orientations looked different). Under the frequency only
    // below 66 %: the iPhone Duo's inner screen upright (604 pt for the
    // row) needs 68 % in iOS's monospace, about the phone row's type. Measured on the left column, which the
    // pinned panel narrows, at full size (an HF frequency) and from two
    // probes, so the scale never feeds back into its own measure: the
    // panel's width is a fixed part (badge and icon paddings) plus a part
    // that follows the type, w(s) = fixed + perScale * s.
    readonly property real infoRoom: leftWidth - modeColumn.implicitWidth - Theme.spacing - 8
                                     - 3 * (compact ? Theme.spacing : 2 * Theme.spacing)
    readonly property real infoPerScale: (infoProbe.implicitWidth - infoProbe70.implicitWidth) / 0.3
    readonly property real infoFixed: infoProbe.implicitWidth - infoPerScale
    // 3 % to spare for the type's whole pixels (rounded, a scaled row came
    // out a few pixels wider than the line through the probes).
    readonly property real infoRaw: (infoRoom - infoFixed) / (freqMetrics.advanceWidth + infoPerScale)
    readonly property real infoFit: infoRaw >= 1 ? 1 : infoRaw * 0.97
    // The panel measured at that scale (infoProbeFit): the line through the
    // probes is only nearly straight (whole-pixel type, the lock's least
    // width), and at 683 x 735 it came out 13 px short, cutting off the play
    // triangle. The scale steps down by what the measured panel lacks, 2 px
    // to spare; no loop, as the probe follows infoFit, not infoScale. Under
    // the frequency is still decided from infoFit, and the step stops at
    // 0.66: in USB the iPhone Duo's inner screen fits at 0.66 with a pixel
    // short, and stepping below dropped the panel under the frequency,
    // leaving the room beside it empty.
    readonly property real infoShort: infoProbeFit.implicitWidth + 2
                                      - (infoRoom - freqMetrics.advanceWidth * infoFit)
    readonly property real infoFitted: infoShort > 0
        ? infoFit - infoShort / (freqMetrics.advanceWidth + infoPerScale) : infoFit
    readonly property bool infoUnder: infoFit < 0.66
    readonly property real infoScale: infoUnder ? 1 : Math.max(0.66, infoFitted)
    // Under the frequency the panel is one line over the column's width, its
    // type shrunk where it would not fit, and VOX, TUNE, ATU and MEM take
    // the room left beside the mode (475: a 13" iPad upright with the
    // controls pinned had, in the voice modes, TUNE cut and ATU and MEM out
    // of sight). Two probes again, there only while it is used.
    readonly property real infoLineScale: {
        const probes = lineProbes.item
        if (!probes || !(leftWidth > 0)) return 1
        const per = (probes.full - probes.small) / 0.3
        if (!(per > 0) || probes.full <= leftWidth) return 1
        return Math.max(0.6, (leftWidth - (probes.full - per)) / per * 0.97)
    }
    // The probes, measured and never seen: shown (opacity 0, no input, no
    // screen reader, no room) rather than hidden. In a hidden item a part
    // that appears later (the TX tag, the TX antenna, SPLIT, as the radio's
    // status comes in) is not laid out, so a probe could stay short and the
    // panel overflow: 626 x 890 cut off the play triangle in one run of
    // three, the same code fitted in the others.
    Item {
        width: 0
        height: 0
        clip: true
        opacity: 0
        enabled: false
        InfoPanel {
            id: infoProbe
            showTune: true
            objectName: "infoProbe"
            measureOnly: true
            showStep: false
        }
        InfoPanel {
            id: infoProbe70
            showTune: true
            objectName: "infoProbe70"
            measureOnly: true
            showStep: false
            fontScale: 0.7
        }
        InfoPanel {
            id: infoProbeFit
            showTune: true
            objectName: "infoProbeFit"
            measureOnly: true
            showStep: false
            // Never below half: as a band change drops the slice for a
            // moment, infoFit went negative and so did the probe's icon
            // sizes (Canvas "Incorrect argument radius", build 149 on an
            // iPad). Below 0.66 the panel goes under the frequency and this
            // measure is not used.
            fontScale: Math.max(0.5, page.infoFit)
        }
        Loader {
            id: lineProbes
            active: page.infoUnder
            sourceComponent: Item {
                readonly property real full: lineFull.implicitWidth
                readonly property real small: line70.implicitWidth
                InfoPanel { id: lineFull; singleLine: true; measureOnly: true; showStep: false }
                InfoPanel { id: line70; singleLine: true; measureOnly: true; showStep: false; fontScale: 0.7 }
            }
        }
    }
    // PTT height, shared with the drawer's copy of the button.
    // PTT runs the full width along the bottom in every orientation.
    readonly property real pttHeight: Math.round(Theme.touchTarget * 1.5)
    // What is hidden gives its room away (roadmap 169, the user on the
    // OnePlus Open and the iPad with FT8 running: "aina tulisi maksimoida
    // tilan käyttö ... skaalautuminen on aidosti dynaamista laite kuin
    // laite"). FT8 / FT4 hide PTT and Macros:
    // the bottom row is then a button's height, not PTT's;
    readonly property real bottomRowHeight: ptt.digiHidden ? Theme.touchTarget : pttHeight
    // the side drawer runs to the window's bottom (it ended above a PTT row
    // that had no PTT), and while it is open the row's buttons gather in
    // the room left of it, smaller where six do not fit at their own size
    // (an opened OnePlus Open upright: 314 pt for about 346).
    readonly property bool sideDrawerFull: !stacked && ptt.digiHidden
    readonly property bool rowBesideDrawer: sideDrawerFull && !canvasOn && controlsDrawer.visible
    readonly property real rowRoom: leftWidth - (rowBesideDrawer ? Math.max(0, controlsDrawer.width - barRight) : 0)
    readonly property real rowNeed: rowLabels.advanceWidth + 4 * 12 + 2 * 44 + 5 * Theme.spacing / 2
    readonly property real rowFit: rowBesideDrawer ? Math.max(0.6, Math.min(1, rowRoom / rowNeed)) : 1
    TextMetrics {
        id: rowLabels
        font.pixelSize: macrosButton.font.pixelSize
        text: qsTr("Band") + qsTr("B/S ▲") + qsTr("+ Slice") + qsTr("+ Pan")
    }
    // Upright, the controls drawer can take the whole height (▲ beside
    // Close, as on the phone): FTx then lists its decodes on the full height,
    // e.g. on an iPhone Duo's inner screen, where half showed none. Kept
    // while the app runs.
    property bool controlsFull: false
    // Taller than wide in the room the page has (less the status and
    // navigation bars): a near-square foldable screen is then laid out the
    // same in both orientations (the OnePlus Open's 698 x 751 counted the
    // bars and turned to the portrait layout with 668 left).
    // The whole window's height (Theme.classHeight): the on-screen keyboard's
    // room turned an upright OnePlus Open and iPad to landscape under it, the
    // Controls drawer came from the side and the page's PTT row went under
    // the keyboard (the user, run 149: "sisänäytön kummassakaan asennossa ei
    // ptt näy").
    readonly property bool portrait: Theme.classHeight > Theme.windowWidth
    // Landscape with the panel pinned: two columns, the panel the full
    // height at the right, PTT under the display only. Otherwise one column
    // and PTT the full width.
    readonly property bool twoColumns: !stacked && panelPinned
    // The controls stacked under the display (the pinned panel below it, the
    // drawer from the bottom with its own PTT): upright, and only where the
    // panel does not fit beside the display (roadmap 156, the user on the
    // iPad: the side arrangement is the better one upright too, "iPad ja
    // Mac"). A 13" iPad and a Mac window upright take it; an 11" iPad and a
    // mini (834 and 744 wide) keep the controls under the display, as their
    // band buttons do not fit beside a 320 panel. Own layouts keep the true
    // orientation (orientation above).
    readonly property bool stacked: portrait && !sideFits
    // The waterfall's − + Band B/S and + Slice / + Pan on the PTT row, the
    // row's height, either side of Macros and PTT (roadmap 158, the user's
    // model): nothing over the waterfall, and PTT no longer the width of the
    // page. Classic only; an own layout's display keeps its corner buttons.
    readonly property bool panButtonsOnRow: !canvasOn
    readonly property bool panButtonsBelow: panButtonsOnRow && pttRow.visible
    // The row's small buttons at most a twelfth of it, PTT the rest: the
    // shares an iPad's row has, kept on a wide Linux or Mac window ("venyttäisin
    // PTT:tä vähän enemmän ja muita nappeja vähemmän", the user; the whole
    // interface in proportion is roadmap 160). Under FT8 / FT4 they keep
    // their places, PTT's room left empty.
    // From the column's computed width, not the row's own: the buttons'
    // limits feed the row's size, which fed them back (Qt: "recursive
    // rearrange" while the window was resized, classic-check's sweep).
    readonly property real rowButtonWidth: leftWidth / 12
    // The on-screen keyboard up (not a hardware keyboard on a Mac or Linux).
    readonly property bool keyboardUp: !!(page.Window.window && page.Window.window.keyboardCover > 0)
    // Its cover of the window's bottom, and the device's bars (Main.qml):
    // the status bar's share at the top, the navigation bar's (or home
    // indicator's) at the bottom. The page lies inside them, so the window's
    // height less the page's is not the keyboard: it took the bars for one
    // (roadmap 169).
    readonly property real keyboardCover: page.Window.window ? page.Window.window.keyboardCover || 0 : 0
    readonly property real barTop: page.Window.window ? page.Window.window.barTop || 0 : 0
    readonly property real barBottom: page.Window.window ? page.Window.window.barBottom || 0 : 0
    readonly property real barRight: page.Window.window ? page.Window.window.barRight || 0 : 0
    // With the on-screen keyboard up PTT stands right above it, and the
    // presses on its lower part are taken under its edge (the user's iPad in
    // landscape, build 213: 0-24 pt under it): that much and a little more
    // under the button keys too (PttButton.touchBelow).
    readonly property real pttTouchBelow: keyboardUp ? 32 : 0
    // Under the bottom row: 12 from a window's edge; none above a navigation
    // bar, whose inset the page ends above already, nor over the keyboard.
    readonly property real rowInset: keyboardUp ? 0 : Math.max(page.SafeArea.margins.bottom, 12 - barBottom, 0)
    // Roadmap 323 (the user, the opened OnePlus Open, the bands ringed in a
    // screenshot: "näyttö ei ole palkeissa kiinni nuo raot ovat hukka tilaa",
    // "palkkien välissä turhaa mustaa"; of the three pictured, "C"): the page
    // starts 2 under the app's top row, and its bottom row ends 2 above a
    // navigation bar's or home indicator's inset. They were a full spacing
    // each, 20 pt of the display's height on that screen. From a bare window
    // edge (Mac, Linux) and above the keyboard the bottom row keeps a full
    // spacing. The drawers' copies of the row use the same gap.
    readonly property real edgeGap: 2
    readonly property real bottomGap: keyboardUp || barBottom <= 0 ? Theme.spacing : edgeGap
    // K1 (the user's review, 2026-11-23): in landscape the band row and the
    // step buttons give their height to the waterfall while the keyboard is
    // up (nothing is tuned while a call is typed); back when it goes. On an
    // 11" iPad the waterfall was gone with them.
    readonly property bool tuneRowsOnPage: Engine.tuneRowsShown && !(keyboardUp && (!portrait || keyboardDrawerShort))
    // K2: upright, the drawer above the keyboard only as high as its tabs,
    // three rows of fields and PTT need, so the waterfall stays above it
    // (the band and step rows hidden there too, as in K1);
    // the whole page as before where that would leave too little (an opened
    // OnePlus Open).
    readonly property real keyboardDrawerNeed: Math.round(2 * Theme.touchTarget + 3 * (Theme.touchTarget + Theme.spacing)
                                                          + pttHeight + 5 * Theme.spacing)
    readonly property bool keyboardDrawerShort: stacked && !controlsFull && keyboardUp
                                               && page.height - keyboardDrawerNeed >= 400
    // Landscape side column: the pinned control panel (none when hidden).
    // Fixed, so content can never widen it off screen. At least 320 as the
    // drawer: 287 on a 1024 pt window cut "TX 2170 Hz", "New DXCC" and the
    // voice keyer's F10 short. A big screen's larger type (Theme.bigScale)
    // widens it up to 26 % of the window, or its rows cut their labels
    // ("Text size"); beyond that the info panel beside the frequency shrank
    // (a 13" iPad keeps its 360).
    readonly property int sideWidth: Math.max(320, Math.min(360, width * 0.28), Math.min(360 * Theme.bigScale, width * 0.26))
    // The room inside the safe area, and the left column's share of it.
    readonly property real innerWidth: width - SafeArea.margins.left - SafeArea.margins.right - 2 * Theme.spacing
    readonly property real leftWidth: twoColumns ? innerWidth - sideWidth - Theme.spacing : innerWidth
    // In landscape the panel pins at the side only where the band buttons
    // still fit beside it; else (the iPhone Duo's inner screen, a narrow
    // window) it opens as the drawer. The grid could not shrink the left
    // column below them and pushed the panel off the right edge.
    readonly property bool sideFits: innerWidth - sideWidth - Theme.spacing
                                     >= Math.max(560, Engine.shownBands.length * 40 + (Engine.shownBands.length - 1) * Theme.spacing / 2)
    // In portrait it pins under the display only in a tall window (an
    // iPad, the mini's 1089 pt too): lower, the panel's share left the
    // display no height (640 x 700, 683 x 1004); the drawer then.
    readonly property bool bottomFits: Theme.classHeight >= 1050
    readonly property bool pinFits: stacked ? bottomFits : sideFits
    readonly property bool panelPinned: Engine.controlsVisible && pinFits

    // Roadmap 557: Controls as a panel over the display, moved and sized
    // (Detach in the drawer, Dock back to it). Offered where the drawer has
    // its Pin Controls row, so no row is added for it, and the page has the
    // room; elsewhere (a foldable's inner screen, a narrow window) the
    // drawer opens, and the panel is back when there is room again.
    // Roadmap 558: the KX3 blocks' state, read by one timer for all of them.
    property var kx3Keys: ({})
    property var kx3KnobState: ({})
    readonly property bool pinnedNow: canvasOn ? canvasControls : panelPinned
    readonly property bool floatFits: (canvasOn || pinFits) && width >= 640 && Theme.classHeight >= 560
    // Windows and Linux: the detached panel in a window of its own, which
    // needs no room here.
    readonly property bool windowMode: Engine.controlsDetached && Engine.controlsOwnWindow
    readonly property bool windowShown: windowMode && Engine.controlsFloatOpen && !pinnedNow
                                        && !layoutEditing && !measuringClassic && !controlsDrawer.visible
    readonly property bool floatMode: Engine.controlsDetached && floatFits && !windowMode
    readonly property bool floatShown: floatMode && Engine.controlsFloatOpen && !pinnedNow
                                       && !layoutEditing && !measuringClassic && !controlsDrawer.visible
    // The panel is out of the drawer, over the display or in its window.
    readonly property bool panelOut: floatShown || windowShown
    function openControls() {
        if (floatMode || windowMode) Engine.controlsFloatOpen = true
        else controlsDrawer.open()
    }

    function formatMhz(mhz) {
        // 14.074.500 style: MHz . kHz . Hz
        const hz = Math.round(mhz * 1e6)
        const mhzPart = Math.floor(hz / 1e6)
        const khzPart = Math.floor((hz % 1e6) / 1e3)
        const hzPart = hz % 1e3
        return mhzPart + "." + String(khzPart).padStart(3, "0") + "." + String(hzPart).padStart(3, "0")
    }

    // A narrow window (a foldable's inner screen, an iPad in portrait or
    // Split View): Setup, Manual, Log and Disconnect go behind ⋯ as on a
    // phone and the badge drops its words. The full row needs about 900 pt
    // in the devices' type; narrower, the radio's name ran under the badge.
    readonly property bool narrowTop: width < 1000

    header: ToolBar {
        background: Rectangle { color: Theme.surface }
        // Two rows, one shown: a Pane sizes to its content only with one.
        contentHeight: Math.max(headerRow.implicitHeight, editHeaderRow.implicitHeight)
        RowLayout {
            id: headerRow
            visible: !page.layoutEditing
            anchors.fill: parent
            anchors.leftMargin: Theme.spacing
            anchors.rightMargin: Theme.spacing
            Label {
                // Roadmap 371 (Larry Averbeck W9FLA): with an own layout in
                // use its name follows the radio's ("Home · Layout 1");
                // Classic shows the radio alone, as before. Roadmap 383: the
                // radio's name (given on the Connect page, else its own); a
                // tap shows the address it was reached at, and back.
                objectName: "radioTitle"
                // With two radios (413 a) the other's name follows and a tap
                // turns to its page, in every layout.
                text: Engine.radioTitle + (Engine.other ? "  \u21c4  " + Engine.other.radioLabel : "")
                      + (page.ws.canvas ? "  ·  " + page.ws.activeLabel : "")
                function act() {
                    if (Engine.other) Engine.other.showRadio()
                    else Engine.topRowAddress = !Engine.topRowAddress
                }
                color: Theme.textDim
                font.pixelSize: 18
                elide: Text.ElideRight
                Layout.fillWidth: true
                Accessible.role: Accessible.Button
                Accessible.name: Engine.other ? qsTr("%1: turn to %2").arg(Engine.radioTitle).arg(Engine.other.radioLabel)
                               : Engine.topRowAddress ? qsTr("%1: show the radio's name").arg(Engine.radioTitle)
                                                      : qsTr("%1: show the address").arg(Engine.radioTitle)
                Accessible.onPressAction: act()
                TapHandler { onTapped: parent.act() }
            }
            // Network quality; tap for the details.
            NetworkBadge {
                objectName: "networkBadge"
                compact: page.narrowTop
                Layout.rightMargin: Theme.spacing
                Accessible.onPressAction: networkDialog.open()
                TapHandler { onTapped: networkDialog.open() }
            }
            // App version and build, so a screenshot or report says which.
            Label {
                text: "v" + Engine.appVersion
                color: Theme.textDim
                font.pixelSize: 13
            }
            // What does this do, asked from the page itself (WhatIsThis.qml).
            TopButton {
                objectName: "whatIsThisTop"
                text: "?"
                Accessible.name: qsTr("What does this do")
                checked: Theme.asking
                font.bold: true
                focusPolicy: Qt.NoFocus
                onClicked: Theme.asking = !Theme.asking
            }
            TopButton {
                // Pinned controls (Classic's panel, or an own layout's
                // Controls block): hide them. Hidden: open them as a drawer
                // over the waterfall; its Pin Controls brings them back
                // (roadmap 114: an own layout works as Classic does).
                id: controlsTopButton
                objectName: "topControls"
                opensView: true
                readonly property bool pinnedShown: page.pinnedNow
                text: pinnedShown || page.panelOut ? qsTr("Hide controls") : qsTr("Controls")
                focusPolicy: Qt.NoFocus
                onClicked: {
                    if (page.panelOut) {
                        Engine.controlsFloatOpen = false
                    } else if (!pinnedShown) {
                        page.openControls()
                    } else if (page.canvasOn) {
                        page.hideControlsBlock()
                    } else {
                        Engine.controlsVisible = false
                    }
                }
            }
            TopButton {
                visible: !page.narrowTop
                text: qsTr("Setup")
                focusPolicy: Qt.NoFocus
                opensView: true
                onClicked: radioSetup.open()
            }
            TopButton {
                visible: !page.narrowTop
                text: qsTr("Manual")
                focusPolicy: Qt.NoFocus
                onClicked: Qt.openUrlExternally(Engine.manualUrl)
            }
            TopButton {
                objectName: "topSupport"
                visible: !page.narrowTop
                text: qsTr("Support")
                focusPolicy: Qt.NoFocus
                onClicked: logPage.support()
            }
            TopButton {
                visible: !page.narrowTop
                text: qsTr("Log")
                focusPolicy: Qt.NoFocus
                onClicked: logPage.open()
            }
            TopButton {
                visible: !page.narrowTop
                text: qsTr("Disconnect")
                onClicked: disconnectAsk.ask("the Disconnect button")
            }
            TopButton {
                id: moreButton
                visible: page.narrowTop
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
                    MenuItem { text: qsTr("Manual"); onTriggered: Qt.openUrlExternally(Engine.manualUrl) }
                    MenuItem { objectName: "moreSupport"; text: qsTr("Ask the support"); onTriggered: logPage.support() }
                    MenuItem { property bool opensView: true; text: qsTr("Log"); onTriggered: logPage.open() }
                    MenuItem {
                        // Already there, it leaves (roadmap 161).
                        text: Engine.bigButtons ? qsTr("Exit Big buttons") : qsTr("Big buttons")
                        onTriggered: Engine.bigButtons = !Engine.bigButtons
                    }
                    MenuItem { text: qsTr("Edit layout"); onTriggered: page.startEditing(false) }
                    MenuItem { text: qsTr("Disconnect"); onTriggered: disconnectAsk.ask("the ⋯ menu's Disconnect") }
                }
            }
        }
        // Editing an own layout: its name (tap to rename), + Add for a
        // hidden block, Undo, Reset (to Classic's arrangement), Delete, Done.
        RowLayout {
            id: editHeaderRow
            visible: page.layoutEditing
            anchors.fill: parent
            anchors.leftMargin: Theme.spacing
            anchors.rightMargin: Theme.spacing
            Label {
                objectName: "layoutName"
                text: qsTr("Layout: %1").arg(page.ws.activeLabel)
                color: Theme.text
                font.pixelSize: 18
                font.bold: true
                elide: Text.ElideRight
                Layout.fillWidth: true
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Rename layout %1").arg(page.ws.activeLabel)
                Accessible.onPressAction: renameDialog.open()
                TapHandler { onTapped: renameDialog.open() }
            }
            TopButton {
                id: addBlockButton
                objectName: "layoutAdd"
                text: qsTr("+ Add")
                Accessible.name: qsTr("Add a hidden block")
                enabled: page.closedBlocks.length > 0
                focusPolicy: Qt.NoFocus
                onClicked: addMenu.popup(addBlockButton, 0, addBlockButton.height)
                AppMenu {
                    id: addMenu
                    modal: true
                    dim: false
                    Instantiator {
                        model: page.closedBlocks
                        delegate: MenuItem {
                            required property var modelData
                            objectName: "layoutAdd:" + modelData.block
                            text: modelData.title
                            onTriggered: page.showBlock(modelData.block)
                        }
                        onObjectAdded: (index, object) => addMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => addMenu.removeItem(object)
                    }
                }
            }
            TopButton {
                objectName: "layoutUndo"
                text: qsTr("Undo")
                Accessible.name: qsTr("Undo the last change")
                enabled: page.ws.canUndo
                focusPolicy: Qt.NoFocus
                onClicked: page.ws.undo()
            }
            // Roadmap 347: the grid on / off (✓ while on), remembered.
            TopButton {
                objectName: "layoutGrid"
                text: page.ws.grid ? qsTr("Grid ✓") : qsTr("Grid")
                Accessible.name: page.ws.grid ? qsTr("Grid on, tap to turn it off") : qsTr("Grid off, tap to turn it on")
                focusPolicy: Qt.NoFocus
                onClicked: page.ws.grid = !page.ws.grid
            }
            TopButton {
                objectName: "layoutReset"
                text: qsTr("Reset")
                Accessible.name: { page.ws.revision; return page.ws.activeIsPreset() ? qsTr("Reset to the layout's own arrangement") : qsTr("Reset to Classic's arrangement") }
                focusPolicy: Qt.NoFocus
                // KX3, Maestro and Radio face come back as they were made
                // (Ian Gilchrist VK1HF: his KX3 became Classic; 558 b).
                onClicked: if (!page.ws.resetPreset()) page.measureClassic(false)
            }
            TopButton {
                objectName: "layoutDelete"
                text: qsTr("Delete")
                Accessible.name: qsTr("Delete layout")
                focusPolicy: Qt.NoFocus
                onClicked: deleteLayoutDialog.open()
            }
            TopButton {
                objectName: "layoutDone"
                text: qsTr("Done")
                Accessible.name: qsTr("Done editing the layout")
                focusPolicy: Qt.NoFocus
                onClicked: page.stopEditing()
            }
        }
    }

    // ── Own layouts: editing ───────────────────────────────────────────
    function startEditing(newLayout) {
        controlsDrawer.close()
        macrosPanel.close()
        Engine.setPtt(false, "layout editing")
        Engine.setCwKey(false, "layout editing")
        if (newLayout || !ws.canvas) {
            measureClassic(true)
        } else if (!canvasOn) {
            // An own layout without this orientation yet: Classic's
            // arrangement to start from.
            measureClassic(false)
        } else {
            layoutEditing = true
        }
    }
    // The top row's Hide controls in an own layout (roadmap 114): the
    // Controls block hidden and the blocks beside it grown into its room
    // (24 px of gap at most), as Classic's display takes the panel's width.
    function hideControlsBlock() {
        // Above a radio in its own proportions nothing grows into its room.
        if (ws.hasPanel()) {
            ws.setClosed(orientation, "controls", true)
            ws.flush()
            return
        }
        ws.hideAndFill(orientation, "controls", 24 / Math.max(1, canvasArea.width), 24 / Math.max(1, canvasArea.height))
        ws.flush()
    }
    // The drawer's Pin Controls in an own layout: the block back where it
    // was. Where that place is taken now (or the block was never placed,
    // Classic's controls being a drawer when the layout was made), never
    // over another block: the editor opens with it selected to place it.
    function pinControlsBlock() {
        const it = canvasArea.itemFor("controls")
        if (!it) return
        const rect = { x: it.x, y: it.y, w: it.w, h: it.h }
        // The blocks grown for it go back first (unless edited since).
        ws.showAndRestore(orientation, "controls")
        if (canvasArea.overlapsAny("controls", rect)) {
            startEditing(false)
            blockControls.select()
        } else {
            ws.flush()
        }
    }
    // + Add's choice: the menu closed first (a screen reader's press leaves
    // it open where a tap closes it, and the block shown changes the menu's
    // list, which takes the item away), then the block shown again.
    function showBlock(block) {
        addMenu.close()
        ws.checkpoint()
        if (/^display[234]$/.test(block) && placeDisplayBlock(block)) return
        // Hidden by Hide controls: the blocks grown for it go back too.
        ws.showAndRestore(orientation, block)
        shareRoom(block)
    }
    // Roadmap 566 (d): in the room above a radio in its own proportions a
    // block that comes over another takes half of the largest one there.
    function shareRoom(block) {
        const rect = canvasArea.itemFor(block)
        if (!ws.hasPanel() || ws.inPanel(block) || !rect || !canvasArea.overlapsAny(block, rect)) return
        let big = null
        for (const it of canvasArea.items) {
            if (it.block !== block && !it.closed && !ws.inPanel(it.block) && (!big || it.w * it.h > big.w * big.h)) big = it
        }
        if (!big) return
        const g = 6 / Math.max(1, canvasArea.width)
        const half = (big.w - g) / 2
        const at = { x: big.x, y: big.y, w: big.w, h: big.h }
        ws.setRect(orientation, big.block, { x: at.x, y: at.y, w: half, h: at.h })
        ws.setRect(orientation, block, { x: at.x + half + g, y: at.y, w: half, h: at.h })
    }
    // Roadmap 269: Display 2-4 brought by + Add take half of the largest
    // display block shown, over each other as Classic's two pans (side by
    // side where the halves would be lower than Display's least height),
    // so no block lies over a waterfall; then moved and sized as any.
    function placeDisplayBlock(block) {
        let big = null
        for (const b of ["display", "display2", "display3", "display4"]) {
            const it = canvasArea.itemFor(b)
            if (b !== block && it && !it.closed && (!big || it.w * it.h > big.w * big.h)) big = it
        }
        if (!big) return false
        const gx = 6 / Math.max(1, canvasArea.width)
        const gy = 6 / Math.max(1, canvasArea.height)
        const stack = (big.h * canvasArea.height - 6) / 2 >= blockDisplay.minH
        const first = stack ? { x: big.x, y: big.y, w: big.w, h: (big.h - gy) / 2 }
                            : { x: big.x, y: big.y, w: (big.w - gx) / 2, h: big.h }
        const second = stack ? { x: big.x, y: big.y + first.h + gy, w: big.w, h: first.h }
                             : { x: big.x + first.w + gx, y: big.y, w: first.w, h: big.h }
        ws.setRect(orientation, big.block, first)
        ws.setClosed(orientation, block, false)
        ws.setRect(orientation, block, second)
        return true
    }
    function stopEditing() {
        addMenu.close()
        layoutEditing = false
        ws.flush()
        page.forceActiveFocus()
    }
    // Classic shown for a frame and measured into blocks: a new layout, or
    // this orientation of the active one (its first edit, or Reset).
    function measureClassic(newLayout) {
        seedTimer.newLayout = newLayout
        seedTimer.waits = 0
        measuringClassic = true
        seedTimer.restart()
    }
    Timer {
        id: seedTimer
        property bool newLayout: false
        property int waits: 0
        interval: 80
        onTriggered: {
            // Classic measured as it shows with the drawers shut (268): New
            // is pressed in the Controls drawer, which closes with a slide;
            // upright where the drawer covers the page (stacked), Classic
            // hides its PTT row under it, and a layout measured then lost
            // the row's buttons and the step row (an 800 x 1280 tablet).
            if ((controlsDrawer.visible || macrosPanel.visible) && waits < 25) {
                ++waits
                restart()
                return
            }
            const blocks = page.classicBlocks()
            if (newLayout) {
                page.ws.createLayout(page.orientation, blocks)
            } else {
                page.ws.checkpoint()
                page.ws.seed(page.orientation, blocks)
            }
            page.measuringClassic = false
            page.layoutEditing = true
        }
    }
    onOrientationChanged: {
        if (layoutEditing) stopEditing()
        // Each orientation is a surface of its own: build 197's slice row
        // is split there too when first shown, and 268's buttons too.
        Qt.callLater(migrateSlices)
        Qt.callLater(migratePanButtons); Qt.callLater(migrateInfo); Qt.callLater(migrateKnob); Qt.callLater(migrateCalls)
        Qt.callLater(migrateDisplays); Qt.callLater(migrateMaestro)
    }
    Connections {
        target: page.ws
        function onEditRequested(newLayout) { page.startEditing(newLayout) }
    }
    // Where Classic shows a part, in fractions of the page's area (the
    // grid's, which the canvas takes too); null when it is not shown.
    function classicRect(item) {
        if (!item || !item.visible || item.width <= 0 || item.height <= 0 || grid.width <= 0 || grid.height <= 0) {
            return null
        }
        const p = item.mapToItem(grid, 0, 0)
        return { x: p.x / grid.width, y: p.y / grid.height, w: item.width / grid.width, h: item.height / grid.height }
    }
    // `r` cut to `bounds`; null where nothing of it is left.
    function clipRect(r, bounds) {
        if (!r || !bounds) return r
        const x = Math.max(r.x, bounds.x)
        const y = Math.max(r.y, bounds.y)
        const w = Math.min(r.x + r.w, bounds.x + bounds.w) - x
        const h = Math.min(r.y + r.h, bounds.y + bounds.h) - y
        return w > 0 && h > 0 ? { x: x, y: y, w: w, h: h } : null
    }
    function unionRect(a, b) {
        if (!a) return b
        if (!b) return a
        const x = Math.min(a.x, b.x)
        const y = Math.min(a.y, b.y)
        return { x: x, y: y, w: Math.max(a.x + a.w, b.x + b.w) - x, h: Math.max(a.y + a.h, b.y + b.h) - y }
    }
    function classicBlocks() {
        const list = []
        const add = (block, r) => {
            const item = { block: block, closed: !r }
            if (r) Object.assign(item, r)
            list.push(item)
        }
        add("frequency", classicRect(freqLabel))
        add("mode", classicRect(classicMode))
        add("stepsize", classicRect(classicStep))
        // The info line as three blocks (268): the first row up to the
        // speaker, the speaker and icons, and the SPLIT / DSP row, each
        // kept inside what Classic shows (its line may be clipped).
        const ip = page.infoUnder ? infoUnderPanel : infoBeside
        const whole = classicRect(ip)
        const core = classicRect(ip.coreItem)
        if (whole && core) {
            add("info", clipRect(core, whole))
            add("infoflags", clipRect(classicRect(ip.optionsItem), whole))
            add("infoicons", clipRect(classicRect(ip.iconsItem), whole))
            add("tune", clipRect(classicRect(ip.tuneItem), whole))
        } else {
            add("info", whole)
        }
        add("bands", classicRect(bandRow))
        // The slice row as three blocks (roadmap 117): its meters where they
        // are, the chips' column the row's full height.
        const row = classicRect(sliceBar)
        const chipsRect = classicRect(sliceBar.chipAreaItem)
        add("meter1", classicRect(sliceBar.leftMeterItem))
        add("slices", chipsRect && row ? { x: chipsRect.x, y: row.y, w: chipsRect.w, h: row.h } : chipsRect)
        add("meter2", classicRect(sliceBar.rightMeterItem))
        add("display", classicRect(panSlot))
        add("steps", classicRect(stepRow))
        add("controls", page.panelPinned ? classicRect(controlsSlot) : null)
        // With PTT hidden (FT8 / FT4 running) its row is not shown: where
        // it would be, under the display.
        const pttH = page.pttHeight / Math.max(1, grid.height)
        const rowY = 1 - pttH
        const leftW = page.leftWidth / Math.max(1, grid.width)
        const macrosW = Math.max(110, macrosButton.implicitWidth) / Math.max(1, grid.width)
        add("macros", classicRect(macrosSlot)
                      || (macrosPanel.available ? { x: 0, y: rowY, w: macrosW, h: pttH } : null))
        add("ptt", classicRect(pttSlot) || { x: macrosPanel.available ? macrosW + 0.005 : 0, y: rowY,
                                             w: leftW - (macrosPanel.available ? macrosW + 0.005 : 0), h: pttH })
        // Roadmap 268: the display's buttons as two blocks of their own,
        // where Classic has them on the PTT row (− + Band, + Slice / + Pan),
        // so an own layout has no buttons over the waterfall either.
        const at = {}
        for (const rep of [pttRowLeft, pttRowRight]) {
            for (let i = 0; i < rep.count; ++i) {
                const b = rep.itemAt(i)
                if (b) at[b.modelData] = classicRect(b)
            }
        }
        add("zoom", unionRect(at.zoomOut || null, at.zoomIn || null))
        add("band", at.band || null)
        add("bs", at.bs || null)
        add("addslice", at.slice || null)
        add("addpan", at.pan || null)
        // Roadmap 289: a VFO knob, not on Classic: offered under + Add.
        add("knob", null)
        // Roadmap 269: Display 2-4, not on Classic: offered under + Add.
        add("display2", null)
        add("display3", null)
        add("display4", null)
        // Roadmap 335: the Global profile's button, not on Classic either.
        add("profiles", null)
        // The calls pad's chip, where Classic shows it (a voice mode), else under + Add.
        add("calls", classicRect(classicCalls))
        // Roadmap 455: the Maestro's controls, not on Classic: under + Add.
        add("maestroRx", null)
        add("maestroTx", null)
        add("maestroKeys", null)
        add("maestroStep", null)
        // Roadmap 558: the KX3's front panel, likewise.
        for (const b of ["kx3Band", "kx3Tx", "kx3Mode", "kx3Knobs", "kx3B", "kx3Lcd"]) add(b, null)
        add("knobB", null)
        // Roadmap 184: the rotator, not on Classic: offered under + Add.
        add("rotator", null)
        // Roadmap 585: the live translation's text, likewise.
        if (Engine.translation) add("captions", null)
        return list
    }

    GridLayout {
        id: grid
        // Hidden under Big buttons as well, so a screen reader does not walk
        // the page under the overlay (roadmap 233, Justin Mann AI5OS).
        visible: !page.canvasOn && !Engine.bigButtons
        anchors.fill: parent
        // Off under Big buttons, so no tap there reaches it.
        enabled: !Engine.bigButtons
        // Stay clear of the home indicator and rounded corners: iOS defers or
        // cancels touches at the screen edges, which would end a held PTT.
        // The page's safe area, not the grid's own (that is a binding loop:
        // the margins move the grid, which changes its own safe area).
        anchors.leftMargin: Theme.spacing + page.SafeArea.margins.left
        anchors.rightMargin: Theme.spacing + page.SafeArea.margins.right
        anchors.topMargin: page.edgeGap
        // K2: the display ends above the short drawer, so the waterfall (not
        // only the spectrum over it) shows above it.
        // With the on-screen keyboard up the page already ends at its top:
        // Android's navigation bar lies under the keyboard, and its inset
        // left a band of 60 pt between PTT and the keyboard (the OnePlus
        // Open, beta 117: "musta raita ... ihan turhaa"; in landscape the
        // Log drawer then showed only its tabs).
        anchors.bottomMargin: page.bottomGap + page.rowInset
                              + (page.keyboardDrawerShort && controlsDrawer.visible ? page.keyboardDrawerNeed : 0)
        columnSpacing: Theme.spacing
        rowSpacing: Theme.spacing
        columns: page.twoColumns ? 2 : 1

        // Left (top in portrait): frequency, S-meter and the panadapter area.
        // Cells are placed by hand: a hidden panel must not let PTT slide
        // into its cell.
        ColumnLayout {
            Layout.row: 0
            Layout.column: 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            // With the on-screen keyboard up the page is short (382 of an
            // opened OnePlus Open in landscape): the display gives way so
            // the PTT row stays above the keyboard.
            Layout.minimumHeight: page.Window.window && page.Window.window.keyboardCover > 0 ? 100 : 320
            spacing: page.compact ? Theme.spacing / 2 : Theme.spacing

            RowLayout {
                id: freqRow
                // The row's full width: the room at its end holds the calls
                // pad's chip.
                Layout.fillWidth: true
                // Its own height, as before the chip: a layout fills in a
                // direction when any child does, and the chip's holder fills
                // the row's height, so without this the row took the
                // display's room on a tablet (roadmap 376).
                Layout.fillHeight: false
                spacing: page.compact ? Theme.spacing : 2 * Theme.spacing
                TextMetrics {
                    id: freqMetrics
                    font.pixelSize: page.compact ? 40 : 56
                    font.family: "monospace"
                    // At least an HF frequency, so 7 -> 14 MHz does not move
                    // the panel; a VHF one (one digit more) as it is.
                    text: {
                        const now = page.formatMhz(Engine.frequencyMhz)
                        return now.length > 10 ? now : "00.000.000"
                    }
                }
                Label {
                    id: freqLabel
                    text: page.formatMhz(Engine.frequencyMhz)
                    color: Theme.text
                    font.pixelSize: Math.round((page.compact ? 40 : 56) * page.infoScale)
                    font.family: "monospace"
                    // Tap for direct entry.
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Frequency %1 kHz").arg((Engine.frequencyMhz * 1000).toFixed(3))
                    Accessible.description: qsTr("Opens frequency entry")
                    Accessible.onPressAction: freqDialog.open()
                    TapHandler { onTapped: freqDialog.open() }
                }
                // Mode, and the tuning step under it.
                ColumnLayout {
                    id: modeColumn
                    spacing: 0
                    ModeButton {
                        id: classicMode
                        fontSize: page.compact ? 24 : 32
                    }
                    StepButton {
                        id: classicStep
                        fontSize: page.compact ? 13 : 16
                    }
                }
                // The slice at a glance and in reach: antennas, width,
                // speaker, lock, DSP, AGC (each opens its choices).
                // Clipped at its room should the fit be off by a pixel or
                // two (rounding): a row wider than the column widened the page.
                InfoPanel {
                    id: infoBeside
                    showTune: true
                    visible: !page.infoUnder
                    showStep: false
                    fontScale: page.infoScale
                    clip: true
                    Layout.leftMargin: Theme.spacing
                    Layout.maximumWidth: Math.max(0, page.infoRoom - freqMetrics.advanceWidth * page.infoScale)
                    // Roadmap 399: record and play in the flags row while it
                    // has room for them here (as on a phone), else below.
                    flagsRoom: Layout.maximumWidth
                }
                InfoPanel {
                    visible: page.infoUnder
                    showStep: false
                    showIdentity: false
                    showCore: false
                    showControls: false
                    showOptions: false
                    showTune: true
                    Layout.leftMargin: Theme.spacing
                }
                // The calls pad's chip (CallChip.qml) in the room at the row's
                // end, on a voice mode, when Setup › App turns it on.
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    CallChip {
                        id: classicCalls
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(parent.width, 130)
                        height: Math.min(parent.height, 64)
                        visible: Engine.callsPad && parent.width >= 64 && parent.height >= 36
                                 && CallsModes.shown(Engine.mode)
                    }
                    CwTuneMark {
                        id: classicTune
                        place: !classicCalls.visible && parent.width >= implicitWidth
                        unit: 14
                        textPx: 14
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            // Clipped rather than widening the page if even one line runs
            // out of room.
            InfoPanel {
                id: infoUnderPanel
                visible: page.infoUnder
                showStep: false
                singleLine: true
                fontScale: page.infoLineScale
                clip: true
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }

            // Band stack (Flex): one row, buttons share the width. Each band
            // comes back to its last frequency and mode.
            RowLayout {
                id: bandRow
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                visible: Engine.bandsAvailable && page.tuneRowsOnPage
                Repeater {
                    model: Engine.shownBands
                    delegate: AppButton {
                        required property string modelData
                        text: modelData
                        leftPadding: 2
                        rightPadding: 2
                        Layout.fillWidth: true
                        // 13 bands fit a 600 pt window ("160m" in its type).
                        Layout.minimumWidth: 34
                        Layout.preferredWidth: 60
                        Layout.preferredHeight: Theme.touchTarget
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
                compact: page.compact
            }

            // The display (panView, portaled: one instance, here or in an
            // own layout's Display block).
            Item {
                id: panSlot
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Close under the slice row: the meters at its top corners
                // sit right below the buttons.
                Layout.topMargin: -Math.round(Theme.spacing / 2)
            }

            // Step buttons: land on round frequencies (tuneByHz).
            RowLayout {
                id: stepRow
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                visible: page.tuneRowsOnPage
                Repeater {
                    model: Theme.stepButtons(Engine.stepHz, Engine.radioStepButtons)
                    delegate: AppButton {
                        required property int modelData
                        required property int index
                        // Roadmap 407 B: the smallest pair (the middle two) as
                        // one Mute, twice as wide, when chosen (View tab).
                        readonly property int half: Theme.stepButtons(Engine.stepHz, Engine.radioStepButtons).length / 2
                        readonly property bool muteSlot: Engine.stepMuteButton && (index === half - 1 || index === half)
                        objectName: muteSlot ? "stepMute" : "step" + index
                        visible: !(muteSlot && index === half)
                        text: muteSlot ? (Engine.muted ? qsTr("Muted") : qsTr("Mute"))
                                       : (modelData > 0 ? "+" : "−") + Theme.stepLabel(Math.abs(modelData))
                        checked: muteSlot && Engine.muted
                        Accessible.name: muteSlot ? (Engine.muted ? qsTr("Receive muted; tap to hear it") : qsTr("Mute receive")) : text
                        Layout.fillWidth: true
                        Layout.minimumWidth: muteSlot ? 80 : 40
                        Layout.preferredWidth: muteSlot ? 2 * Theme.buttonWidth + Theme.spacing / 2 : Theme.buttonWidth
                        Layout.preferredHeight: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        // Held: steps on (Larry Averbeck), from 0.4 s, 8 a second
                        // (Mute does not repeat).
                        autoRepeat: !muteSlot
                        autoRepeatDelay: 400
                        autoRepeatInterval: 125
                        onClicked: {
                            if (muteSlot) {
                                Engine.muted = !Engine.muted
                                return
                            }
                            Engine.haptic("step")
                            Engine.tuneByHz(modelData)
                        }
                    }
                }
            }
        }

        // Right (bottom in portrait): the pinned controls, the full height
        // of the side; they scroll when they do not fit.
        ColumnLayout {
            visible: page.panelPinned
            Layout.row: page.twoColumns ? 0 : 1
            Layout.column: page.twoColumns ? 1 : 0
            // Beside the display and the bottom row, to the page's bottom:
            // also while FT8 / FT4 hides PTT, as the row stays for the
            // waterfall's buttons (the panel ended at the display and left
            // 93 pt under the decode list on an iPad, roadmap 169).
            Layout.rowSpan: page.twoColumns && pttRow.visible ? 2 : 1
            Layout.preferredWidth: page.stacked ? -1 : page.sideWidth
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.sideWidth
            Layout.fillWidth: page.stacked
            Layout.fillHeight: !page.stacked
            // With the on-screen keyboard up a lower panel, its field
            // scrolled into sight there, so the waterfall stays (an 11" iPad
            // upright kept a strip of spectrum under a 0.42 panel; the user:
            // the waterfall as large as it can be).
            Layout.preferredHeight: page.stacked ? page.height * (page.Window.window && page.Window.window.keyboardCover > 0 ? 0.30 : 0.42) : -1
            spacing: Theme.spacing

            // Pinned panel: section toggles; the chosen sections stack below
            // (pinnedControls, portaled as the display).
            Item {
                id: controlsSlot
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }

        // PTT along the bottom: under the display (the pinned panel keeps
        // the side's full height), the full width otherwise, the macros
        // button beside it (MacrosPanel).
        // In portrait the drawer covers this and carries a copy; hidden then
        // so no second PTT peeks out under the drawer.
        RowLayout {
            id: pttRow
            // It stays while FT8 / FT4 hides PTT and Macros: the waterfall's
            // buttons are on it.
            visible: !(controlsDrawer.visible && page.stacked) && (!ptt.digiHidden || page.panButtonsOnRow)
            Layout.row: page.twoColumns ? 1 : (page.panelPinned ? 2 : 1)
            Layout.column: 0
            Layout.fillWidth: true
            // A layout in a layout fills the height by default: the row took
            // the display's room (1366 x 1024).
            Layout.fillHeight: false
            Layout.preferredHeight: page.bottomRowHeight
            // Left of the open side drawer (rowBesideDrawer).
            Layout.rightMargin: page.rowBesideDrawer ? Math.max(0, controlsDrawer.width * controlsDrawer.position - page.barRight) : 0
            spacing: Theme.spacing / 2
            // − + Band B/S beside Macros (+ Slice / + Pan with View › Display
            // buttons › Right, as on the waterfall).
            Repeater {
                id: pttRowLeft
                model: page.panButtonsBelow ? (Engine.displayButtonsRight ? ["pan", "slice"] : ["zoomOut", "zoomIn", "band", "bs"]) : []
                delegate: panRowButton
            }
            // Macros and PTT (portaled as the display).
            Item {
                id: macrosSlot
                visible: macrosPanel.available && !ptt.digiHidden
                Layout.preferredWidth: Math.max(110, macrosButton.implicitWidth)
                // Its whole label: a 13" iPad upright with the panel pinned
                // cut it to "Ma…" beside the row's buttons.
                Layout.minimumWidth: macrosButton.implicitWidth
                Layout.fillWidth: page.panButtonsBelow
                Layout.maximumWidth: page.panButtonsBelow ? Math.max(Layout.preferredWidth, page.rowButtonWidth * 1.1) : Number.POSITIVE_INFINITY
                Layout.fillHeight: true
            }
            Item {
                id: pttSlot
                visible: !ptt.digiHidden
                Layout.fillWidth: true
                // The rest of the row (rowButtonWidth).
                Layout.minimumWidth: 140
                Layout.preferredWidth: page.panButtonsBelow ? 300 : -1
                Layout.fillHeight: true
            }
            // Where PTT is while FT8 / FT4 runs (not beside the open side
            // drawer: the six then stand together at the left).
            Item {
                visible: ptt.digiHidden && page.panButtonsBelow && !page.rowBesideDrawer
                Layout.fillWidth: true
            }
            // + Slice / + Pan on PTT's other side.
            Repeater {
                id: pttRowRight
                model: page.panButtonsBelow ? (Engine.displayButtonsRight ? ["bs", "band", "zoomOut", "zoomIn"] : ["slice", "pan"]) : []
                delegate: panRowButton
            }
        }
    }

    // ── Own layout: the blocks (roadmap 113) ───────────────────────────
    Loader {
        // The Maestro's display in its frame (real look, roadmap 566).
        active: Theme.rim
        visible: canvasArea.visible
        source: "RealFrame.qml"
        x: canvasArea.x - 6
        y: canvasArea.y - 3
        width: (canvasArea.width > canvasArea.height ? canvasArea.width * 0.62 : canvasArea.width) + 12
        height: canvasArea.height * (canvasArea.width > canvasArea.height ? 0.88 : 0.555) + 8
    }
    LayoutCanvas {
        id: canvasArea
        objectName: "layoutCanvas"
        anchors.fill: parent
        anchors.leftMargin: grid.anchors.leftMargin
        anchors.rightMargin: grid.anchors.rightMargin
        anchors.topMargin: grid.anchors.topMargin
        anchors.bottomMargin: grid.anchors.bottomMargin
        visible: page.canvasOn && !Engine.bigButtons
        enabled: !Engine.bigButtons
        ws: page.ws
        orientation: page.orientation
        editing: page.layoutEditing

        // The free room above a radio in its own proportions, and the radio's
        // case under its parts (roadmap 566 d).
        Rectangle {
            visible: canvasArea.panel !== null
            z: -3
            x: -canvasArea.x
            y: -canvasArea.y
            width: page.width
            height: page.height
            color: Theme.lcd ? "#3b3f45" : "transparent"
            Image {
                objectName: "panelPicture"
                anchors.fill: parent
                visible: status === Image.Ready
                source: canvasArea.panel !== null ? Engine.displayPicture : ""
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                Rectangle { anchors.fill: parent; color: "#000000"; opacity: Engine.displayPictureDim / 100 }
            }
        }
        Loader {
            z: -2
            active: canvasArea.panel !== null
            x: active ? Math.round(canvasArea.panel.x * canvasArea.width) : 0
            y: active ? Math.round(canvasArea.panel.y * canvasArea.height) : 0
            width: active ? Math.round(canvasArea.panel.w * canvasArea.width) : 0
            height: active ? Math.round(canvasArea.panel.h * canvasArea.height) : 0
            sourceComponent: Kx3Case { objectName: "kx3Case" }
        }
        Binding {
            target: Theme
            property: "panelWidth"
            value: canvasArea.panel !== null ? canvasArea.panel.w * canvasArea.width : 0
        }

        CanvasBlock {
            id: blockFreq
            block: "frequency"
            canvas: canvasArea
            title: page.blockTitles.frequency
            minW: 160
            minH: 36
            fits: (w, h) => freqBlock.fits(w, h)
            FrequencyBlock {
                id: freqBlock
                anchors.fill: parent
                formatMhz: page.formatMhz
                onTapped: freqDialog.open()
                refFont: freqLabel.font.pixelSize
                refHeight: freqLabel.implicitHeight
            }
        }
        CanvasBlock {
            id: blockMode
            block: "mode"
            canvas: canvasArea
            title: page.blockTitles.mode
            minW: 60
            minH: 26
            fits: (w, h) => modeBlock.fits(w, h)
            ModeBlock {
                id: modeBlock
                anchors.fill: parent
                ref: ({ font: classicMode.fontSize, w: classicMode.implicitWidth, h: classicMode.implicitHeight })
            }
        }
        // The calls pad (CallChip.qml) as a block of its own; migrateCalls
        // puts it beside the step size the first time, where there is room.
        CanvasBlock {
            id: blockCalls
            block: "calls"
            canvas: canvasArea
            title: page.blockTitles.calls
            minW: 72
            minH: 36
            fits: (w, h) => w >= 72 && h >= 36
            CallChip {
                anchors.fill: parent
                visible: Engine.callsPad && CallsModes.shown(Engine.mode)
            }
            // On CW with the calls pad off, its place shows the indicator.
            CwTuneMark {
                place: !Engine.callsPad
                anchors.centerIn: parent
                unit: Math.max(7, Math.min(20, Math.floor((parent.width - 12) / 7), Math.floor(parent.height * 0.42)))
                textPx: Math.max(10, Math.min(18, Math.round(unit * 1.05)))
            }
        }
        CanvasBlock {
            id: blockStepSize
            block: "stepsize"
            canvas: canvasArea
            title: page.blockTitles.stepsize
            minW: 90
            minH: 26
            fits: (w, h) => stepSizeBlock.fits(w, h)
            StepSizeBlock {
                id: stepSizeBlock
                anchors.fill: parent
                ref: ({ font: classicStep.fontSize, w: classicStep.implicitWidth, h: classicStep.implicitHeight })
            }
        }
        CanvasBlock {
            id: blockInfo
            block: "info"
            canvas: canvasArea
            title: page.blockTitles.info
            minW: 160
            minH: 30
            fits: (w, h) => infoBlock.fits(w, h)
            // The antennas, filter width and AGC; SPLIT / DSP, the slice
            // with its icons and the tune buttons are blocks of their own,
            // as Classic's info line groups them (268, 272).
            InfoBlock {
                id: infoBlock
                anchors.fill: parent
                showIdentity: false
                showControls: false
                showOptions: false
            }
        }
        CanvasBlock {
            id: blockInfoIcons
            block: "infoicons"
            canvas: canvasArea
            title: page.blockTitles.infoicons
            minW: 80
            minH: 30
            fits: (w, h) => infoIconsBlock.fits(w, h)
            InfoBlock {
                id: infoIconsBlock
                anchors.fill: parent
                showCore: false
                showOptions: false
            }
        }
        // TUNE, ATU and MEM as one block (265): moved together.
        CanvasBlock {
            id: blockTune
            block: "tune"
            canvas: canvasArea
            title: page.blockTitles.tune
            minW: 90
            minH: 26
            // Roadmap 427: sized by the block's height, and made smaller
            // to its width where the block is narrower than that (a layout
            // from a wider screen ran over its neighbour on a squarer one).
            TuneGroup {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                chipHeight: Math.max(22, Math.min(parent.height, Theme.touchTarget))
                fontScale: Math.max(0.8, Math.min(1.6, parent.height / (Theme.touchTarget * 0.6)))
                transformOrigin: Item.Left
                scale: implicitWidth > 0 ? Math.min(1, parent.width / implicitWidth) : 1
            }
        }
        CanvasBlock {
            id: blockInfoFlags
            block: "infoflags"
            canvas: canvasArea
            title: page.blockTitles.infoflags
            minW: 80
            minH: 30
            fits: (w, h) => infoFlagsBlock.fits(w, h)
            InfoBlock {
                id: infoFlagsBlock
                anchors.fill: parent
                showIdentity: false
                showCore: false
                showControls: false
            }
        }
        CanvasBlock {
            id: blockBands
            block: "bands"
            canvas: canvasArea
            title: page.blockTitles.bands
            minW: 48
            minH: 34
            fits: (w, h) => bandsBlock.fits(w, h)
            ButtonGridBlock {
                id: bandsBlock
                kind: "bands"
                anchors.fill: parent
            }
        }
        CanvasBlock {
            id: blockSlices
            block: "slices"
            canvas: canvasArea
            title: page.blockTitles.slices
            minW: 96
            minH: 34
            fits: (w, h) => slicesBlock.fits(w, h)
            SlicesBlock {
                id: slicesBlock
                anchors.fill: parent
            }
        }
        // Roadmap 289: a VFO knob as a block of its own, a step a click.
        CanvasBlock {
            id: blockKnob
            block: "knob"
            canvas: canvasArea
            title: page.blockTitles.knob
            minW: 80
            minH: 80
            VfoKnob {
                anchors.fill: parent
                anchors.margins: 4
                // The Maestro's large knob is slice A's, whichever slice is
                // in use (its user guide, chapter 11; roadmap 566).
                sliceLetter: page.face === "maestro" ? "A" : ""
                label: page.face === "maestro" ? "A" : Theme.lcd ? "" : "VFO"
            }
            Loader {
                anchors.fill: parent
                active: Theme.lcd
                sourceComponent: Kx3VfoMarks { st: page.kx3Keys }
            }
        }
        // Roadmap 455 (the user's Maestro C layout): the Maestro's controls
        // as blocks of their own.
        CanvasBlock {
            id: blockMaestroRx
            block: "maestroRx"
            canvas: canvasArea
            title: page.blockTitles.maestroRx
            minW: 200
            minH: 90
            MaestroSliceKnobs { anchors.fill: parent }
        }
        CanvasBlock {
            id: blockMaestroTx
            block: "maestroTx"
            canvas: canvasArea
            title: page.blockTitles.maestroTx
            minW: 200
            minH: 80
            MaestroTxKeys { anchors.fill: parent }
        }
        CanvasBlock {
            id: blockMaestroKeys
            block: "maestroKeys"
            canvas: canvasArea
            title: page.blockTitles.maestroKeys
            minW: 240
            minH: 70
            MaestroAbKeys { anchors.fill: parent }
        }
        CanvasBlock {
            id: blockMaestroStep
            block: "maestroStep"
            canvas: canvasArea
            title: page.blockTitles.maestroStep
            minW: 70
            minH: 60
            MaestroStepLock { anchors.fill: parent }
        }
        // Roadmap 558 (Ian Gilchrist VK1HF): the Elecraft KX3's front panel in
        // five blocks; one reading of the radio's state for all of them, and
        // none while no such block shows.
        Timer {
            interval: 250
            repeat: true
            triggeredOnStart: true
            running: page.canvasOn && (blockKx3Band.visible || blockKx3Tx.visible || blockKx3Mode.visible
                                       || blockKx3Knobs.visible || blockKx3B.visible || blockKx3Lcd.visible)
            onTriggered: {
                const keys = Engine.kx3State()
                if (JSON.stringify(keys) !== JSON.stringify(page.kx3Keys)) page.kx3Keys = keys
                if (!blockKx3Knobs.visible) return
                const knobs = Engine.maestroState()
                if (JSON.stringify(knobs) !== JSON.stringify(page.kx3KnobState)) page.kx3KnobState = knobs
            }
        }
        CanvasBlock {
            id: blockKx3Band
            block: "kx3Band"
            canvas: canvasArea
            title: page.blockTitles.kx3Band
            minW: 64
            minH: 60
            Kx3Keys { anchors.fill: parent; group: "band"; st: page.kx3Keys; adjust: kx3Adjust }
        }
        Kx3Adjust {
            id: kx3Adjust
            on: page.canvasOn && blockKx3Lcd.visible && blockKx3Knobs.visible
            st: page.kx3Keys
        }
        CanvasBlock {
            id: blockKx3Tx
            block: "kx3Tx"
            canvas: canvasArea
            title: page.blockTitles.kx3Tx
            minW: 64
            minH: 60
            Kx3Keys {
                anchors.fill: parent
                group: "tx"
                st: page.kx3Keys
                adjust: kx3Adjust
                onMessages: {
                    if (!macrosPanel.available) Engine.kx3Key("rec", false)
                    else if (macrosPanel.opened) macrosPanel.close()
                    else macrosPanel.open()
                }
            }
        }
        CanvasBlock {
            id: blockKx3Mode
            block: "kx3Mode"
            canvas: canvasArea
            title: page.blockTitles.kx3Mode
            minW: 120
            minH: 60
            Kx3Keys { anchors.fill: parent; group: "mode"; st: page.kx3Keys; adjust: kx3Adjust }
        }
        CanvasBlock {
            id: blockKx3Knobs
            block: "kx3Knobs"
            canvas: canvasArea
            title: page.blockTitles.kx3Knobs
            minW: 240
            minH: 110
            Kx3Knobs {
                id: kx3Trio
                anchors.fill: parent
                st: page.kx3KnobState
                keysSt: page.kx3Keys
                adjust: kx3Adjust
                // As large as the B knob where both are on the page.
                d: blockKx3B.visible ? Math.min(fitD, kxB.fitD) : fitD
            }
        }
        CanvasBlock {
            id: blockKx3Lcd
            block: "kx3Lcd"
            canvas: canvasArea
            title: page.blockTitles.kx3Lcd
            minW: 300
            minH: 110
            Kx3Lcd {
                anchors.fill: parent
                st: page.kx3Keys
                adjust: kx3Adjust
                formatMhz: page.formatMhz
                onFrequencyTapped: freqDialog.open()
                onModeTapped: lcdMode.openChooser()
                // The mode's own chooser, opened from the display's sign.
                ModeButton { id: lcdMode; opacity: 0; x: parent.width - width; y: 0; z: -1; fontSize: 14; Accessible.ignored: true }
            }
        }
        CanvasBlock {
            id: blockKx3B
            block: "kx3B"
            canvas: canvasArea
            title: page.blockTitles.kx3B
            minW: 80
            minH: 80
            Item {
                id: kxB
                anchors.fill: parent
                anchors.margins: 3
                // The knob left and RATE / DISP right of it; under it in a
                // block taller than wide.
                readonly property bool side: !Theme.lcd && width > height * 1.15
                readonly property real keysH: Theme.lcd ? height * 0.285 : 60
                readonly property real fitD: kx3Ofs.item ? kx3Ofs.item.fitD : 200
                Loader {
                    id: kx3Ofs
                    active: Theme.lcd
                    width: parent.width
                    height: parent.height - parent.keysH
                    sourceComponent: Kx3BKnob { adjust: kx3Adjust; d: blockKx3Knobs.visible ? Math.min(fitD, kx3Trio.fitD) : fitD }
                }
                VfoKnob {
                    visible: !Theme.lcd
                    x: 0
                    y: 0
                    width: kxB.side ? kxB.width * 0.54 : kxB.width
                    height: kxB.side ? kxB.height : kxB.height - kxB.keysH - 4
                    label: "B"
                    sliceLetter: "B"
                    // DISP: B's knob goes through what the display shows.
                    own: kx3Adjust.page >= 0
                    onStepped: (steps) => kx3Adjust.scroll(steps)
                }
                Kx3Keys {
                    group: "disp"
                    st: page.kx3Keys
                    adjust: kx3Adjust
                    x: kxB.side ? kxB.width * 0.54 + 5 : 0
                    y: kxB.side ? 0 : kxB.height - kxB.keysH
                    width: kxB.width - x
                    height: kxB.side ? kxB.height : kxB.keysH
                }
            }
        }
        CanvasBlock {
            id: blockKnobB
            block: "knobB"
            canvas: canvasArea
            title: page.blockTitles.knobB
            minW: 80
            minH: 80
            VfoKnob {
                anchors.fill: parent
                anchors.margins: 4
                label: "B"
                sliceLetter: "B"
            }
        }
        CanvasBlock {
            id: blockRotator
            block: "rotator"
            canvas: canvasArea
            title: page.blockTitles.rotator
            minW: 80
            minH: 36
            RotatorBlock {
                anchors.fill: parent
                onOpened: panView.openRotator()
            }
        }
        CanvasBlock {
            id: blockCaptions
            block: "captions"
            canvas: canvasArea
            title: page.blockTitles.captions
            minW: 160
            minH: 40
            Loader {
                active: !!Engine.translation && blockCaptions.shown
                anchors.fill: parent
                source: "CaptionBox.qml"
                onLoaded: item.block = true
            }
        }
        // Roadmap 335 (Larry Averbeck W9FLA): the Global profile in reach
        // without the Prof tab: the block names the profile loaded, a tap
        // opens the Prof tab's Global profile part on its own.
        CanvasBlock {
            id: blockProfiles
            block: "profiles"
            canvas: canvasArea
            title: page.blockTitles.profiles
            minW: 80
            minH: 36
            AppButton {
                objectName: "profilesBlockButton"
                anchors.fill: parent
                text: Engine.activeGlobalProfile.length > 0 ? Engine.activeGlobalProfile : qsTr("Profiles")
                Accessible.name: qsTr("Global profile: %1").arg(Engine.activeGlobalProfile.length > 0 ? Engine.activeGlobalProfile : qsTr("none"))
                Accessible.description: qsTr("Opens the global profiles: load one or save as")
                focusPolicy: Qt.NoFocus
                onClicked: globalProfilePopup.open()
                // A profile's name whole on one line, smaller before it is
                // cut (names such as OH6OKSA_Remote_PC are long).
                contentItem: Text {
                    text: parent.text
                    font.pixelSize: Theme.buttonFont
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    color: Theme.buttonText
                }
            }
        }
        CanvasBlock {
            id: blockMeter1
            block: "meter1"
            canvas: canvasArea
            title: page.blockTitles.meter1
            minW: 80
            minH: 40
            fits: (w, h) => meter1Block.fits(w, h)
            MeterBlock {
                id: meter1Block
                side: "left"
                anchors.fill: parent
            }
        }
        CanvasBlock {
            id: blockMeter2
            block: "meter2"
            canvas: canvasArea
            title: page.blockTitles.meter2
            minW: 80
            minH: 40
            fits: (w, h) => meter2Block.fits(w, h)
            MeterBlock {
                id: meter2Block
                side: "right"
                anchors.fill: parent
            }
        }
        CanvasBlock {
            id: blockDisplay
            block: "display"
            canvas: canvasArea
            title: page.blockTitles.display
            // Its own corner buttons (− + Band, + Slice + Pan) side by side
            // with room between, and the spectrum over the waterfall: at
            // 240 x 120 the two button rows met.
            minW: 300
            minH: 160
        }
        // Roadmap 269: Display 2-4, a panadapter's view each when this
        // client has more than one (the pans in the views' order: Display
        // the first, Display 2 the next...; the pan in focus always among
        // them), placed and sized as any block; hidden at first (+ Add).
        // While none of them shows, Display holds every pan's view,
        // arranged as in Classic.
        component DisplayBlockNote: Label {
            property bool shown: false
            visible: shown
            anchors.fill: parent
            anchors.margins: Theme.spacing
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            text: qsTr("Another panadapter shows here: + Pan")
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
        }
        CanvasBlock {
            id: blockDisplay2
            block: "display2"
            canvas: canvasArea
            title: page.blockTitles.display2
            minW: 160
            minH: 120
            DisplayBlockNote { shown: !panHost.shows(blockDisplay2) }
        }
        CanvasBlock {
            id: blockDisplay3
            block: "display3"
            canvas: canvasArea
            title: page.blockTitles.display3
            minW: 160
            minH: 120
            DisplayBlockNote { shown: !panHost.shows(blockDisplay3) }
        }
        CanvasBlock {
            id: blockDisplay4
            block: "display4"
            canvas: canvasArea
            title: page.blockTitles.display4
            minW: 160
            minH: 120
            DisplayBlockNote { shown: !panHost.shows(blockDisplay4) }
        }
        CanvasBlock {
            id: blockSteps
            block: "steps"
            canvas: canvasArea
            title: page.blockTitles.steps
            minW: 44
            minH: 34
            fits: (w, h) => stepsBlock.fits(w, h)
            ButtonGridBlock {
                id: stepsBlock
                kind: "steps"
                anchors.fill: parent
            }
        }
        CanvasBlock {
            id: blockControls
            block: "controls"
            canvas: canvasArea
            title: page.blockTitles.controls
            minW: 300
            minH: 200
        }
        CanvasBlock {
            id: blockMacros
            block: "macros"
            canvas: canvasArea
            title: page.blockTitles.macros
            minW: 80
            minH: 36
        }
        CanvasBlock {
            id: blockPtt
            block: "ptt"
            canvas: canvasArea
            title: page.blockTitles.ptt
            minW: 100
            minH: 40
        }
        // The display's buttons (roadmap 268): − +, Band, B/S and + Slice /
        // + Pan, each a block of its own where Classic's PTT row has them
        // (nothing over the waterfall; a layout from Classic looks as
        // Classic), so each can be moved or left out on its own (the user:
        // pinch zooms, − + may go).
        CanvasBlock {
            id: blockZoom
            block: "zoom"
            canvas: canvasArea
            title: page.blockTitles.zoom
            minW: 90
            minH: 36
            RowLayout {
                anchors.fill: parent
                spacing: Theme.spacing / 2
                Repeater {
                    model: ["zoomOut", "zoomIn"]
                    delegate: panRowButton
                }
            }
        }
        CanvasBlock {
            id: blockBand
            block: "band"
            canvas: canvasArea
            title: page.blockTitles.band
            minW: 44
            minH: 36
            RowLayout {
                anchors.fill: parent
                Repeater {
                    model: ["band"]
                    delegate: panRowButton
                }
            }
        }
        CanvasBlock {
            id: blockBs
            block: "bs"
            canvas: canvasArea
            title: page.blockTitles.bs
            minW: 44
            minH: 36
            RowLayout {
                anchors.fill: parent
                Repeater {
                    model: ["bs"]
                    delegate: panRowButton
                }
            }
        }
        CanvasBlock {
            id: blockAddSlice
            block: "addslice"
            canvas: canvasArea
            title: page.blockTitles.addslice
            minW: 60
            minH: 36
            RowLayout {
                anchors.fill: parent
                Repeater {
                    model: ["slice"]
                    delegate: panRowButton
                }
            }
        }
        CanvasBlock {
            id: blockAddPan
            block: "addpan"
            canvas: canvasArea
            title: page.blockTitles.addpan
            minW: 60
            minH: 36
            RowLayout {
                anchors.fill: parent
                Repeater {
                    model: ["pan"]
                    delegate: panRowButton
                }
            }
        }
    }

    // ── Build 197's layouts: the slice row split into three (117) ───────
    // A surface with the old "Slices and meters" block (Classic's slice row
    // with its meters) gets Meter 1, Slices and Meter 2 where the meters and
    // the chips were in it: measured on an unseen slice row of the block's
    // size (shown at opacity 0: a hidden one does not lay out), not guessed.
    Loader {
        id: sliceProbe
        property real probeWidth: 0
        property real probeHeight: 0
        active: false
        sourceComponent: Item {
            width: sliceProbe.probeWidth
            height: sliceProbe.probeHeight
            opacity: 0
            enabled: false
            property alias bar: probeBar
            SliceBar {
                id: probeBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                compact: width < 1100
            }
        }
    }
    function migrateSlices() {
        if (!canvasOn || sliceMigrate.running || canvasArea.width <= 0 || canvasArea.height <= 0) return
        const old = canvasArea.itemFor("slices")
        if (!old || canvasArea.itemFor("meter1") || canvasArea.itemFor("meter2")) return
        sliceProbe.probeWidth = old.w * canvasArea.width
        sliceProbe.probeHeight = old.h * canvasArea.height
        sliceProbe.active = true
        sliceMigrate.restart()
    }
    Timer {
        id: sliceMigrate
        interval: 150
        onTriggered: {
            const host = sliceProbe.item
            const old = canvasArea.itemFor("slices")
            if (host && old && page.canvasOn) {
                const cw = canvasArea.width
                const ch = canvasArea.height
                const part = (block, it, fullHeight) => {
                    // The chips' column takes the row's height: only its width counts.
                    if (!it || !it.visible || it.width <= 0 || (!fullHeight && it.height <= 0)) return null
                    const p = it.mapToItem(host, 0, 0)
                    return { block: block, x: old.x + p.x / cw, y: fullHeight ? old.y : old.y + p.y / ch,
                             w: it.width / cw, h: fullHeight ? old.h : it.height / ch }
                }
                const parts = [part("meter1", host.bar.leftMeterItem, false),
                               part("slices", host.bar.chipAreaItem, true),
                               part("meter2", host.bar.rightMeterItem, false)].filter(p => p !== null)
                if (parts.length > 0) page.ws.splitBlock(page.orientation, "slices", parts)
            }
            sliceProbe.active = false
        }
    }
    onCanvasOnChanged: { Qt.callLater(migrateSlices); Qt.callLater(migratePanButtons); Qt.callLater(migrateInfo); Qt.callLater(migrateKnob); Qt.callLater(migrateCalls); Qt.callLater(migrateDisplays); Qt.callLater(migrateMaestro); Qt.callLater(applyTuneRows, false) }
    // B/S in an own layout (268), as on Classic: the Bands and Steps blocks
    // hidden, their room given to the blocks beside them (the display
    // grows), and back where they were at the next press. Only a press
    // shows them: a block hidden with × stays hidden until then.
    // B/S set to follow an own layout as it comes on (396): no press.
    property bool tuneRowsFollowing: false
    function applyTuneRows(pressed) {
        // Roadmap 396: say when an own layout does not take B/S now, and
        // when it takes a hidden state without a press (a connect, a turn).
        if (!canvasOn || layoutEditing) {
            if (pressed) Engine.logUi("B/S: not applied to an own layout now (" + (layoutEditing ? "editing" : "no own layout shown") + ")")
            return
        }
        // Roadmap 396 (Larry Averbeck W9FLA; the user: "396 tehdään"): an
        // own layout's Steps and Bands are hidden only by a B/S press while
        // it shows; a connect, a turn or a layout switch never hides them.
        // B/S then follows what the layout shows, so its button tells it.
        if (!pressed) {
            const st = canvasArea.itemFor("steps")
            const shown = st ? !st.closed : Engine.tuneRowsShown
            if (shown !== Engine.tuneRowsShown) {
                Engine.logUi("B/S: follows the own layout as it comes on: " + (shown ? "shown" : "hidden"))
                tuneRowsFollowing = true
                Engine.tuneRowsShown = shown
                tuneRowsFollowing = false
            }
            return
        }
        let changed = false
        // Back in the opposite order: each block's restore finds the blocks
        // grown for it as it left them (one grown again since keeps its size).
        for (const b of Engine.tuneRowsShown ? ["steps", "bands"] : ["bands", "steps"]) {
            const it = canvasArea.itemFor(b)
            if (!it) continue
            if (!Engine.tuneRowsShown && !it.closed) {
                ws.hideAndFill(orientation, b, 24 / Math.max(1, canvasArea.width), 24 / Math.max(1, canvasArea.height))
                changed = true
            } else if (Engine.tuneRowsShown && it.closed && pressed) {
                ws.showAndRestore(orientation, b)
                changed = true
            }
        }
        if (changed) ws.flush()
    }
    Connections {
        target: Engine
        function onTuneRowsChanged() { if (!page.tuneRowsFollowing) page.applyTuneRows(!Engine.refreshing()) }
    }
    Connections {
        target: page.ws
        function onChanged() { Qt.callLater(page.migrateSlices); Qt.callLater(page.migratePanButtons); Qt.callLater(page.migrateInfo); Qt.callLater(page.migrateKnob); Qt.callLater(page.migrateDisplays); Qt.callLater(page.migrateMaestro) }
    }
    // ── Layouts made before build 228: the display's buttons (268) ─────
    // Their − + Band and + Slice / + Pan were on the waterfall's corners;
    // now blocks of their own, where Classic has them: the free room on
    // PTT's row, − + Band before Macros / PTT and + Slice / + Pan after
    // PTT (a layout made from Classic left that room empty). Where the
    // row has no such room, PTT gives it (narrower; the waterfall is not
    // touched). A hidden PTT hides them too (+ Add brings them).
    // Layouts made before build 228 had the whole info line in one block:
    // the first time each orientation shows, it becomes the three (268),
    // in the room the line had: two rows as drawn there (the slice and
    // core settings, then the speaker and icons, over SPLIT / DSP), or
    // one line split in the parts' proportions.
    function migrateInfo() {
        if (!canvasOn || canvasArea.width <= 0 || canvasArea.height <= 0) return
        const old = canvasArea.itemFor("info")
        if (!old || canvasArea.itemFor("infoicons") || canvasArea.itemFor("infoflags")) return
        const pw = infoProbe.implicitWidth
        const ph = infoProbe.implicitHeight
        if (!(pw > 0) || !(ph > 0) || !infoProbe.coreItem) return
        const cw = canvasArea.width
        const ch = canvasArea.height
        const parts = []
        if (old.h * ch >= ph * 0.8) {
            // Two rows as Classic draws them now: each part where it lies
            // in Classic's line, scaled into the old block.
            const sc = Math.min(1, old.w * cw * 0.97 / pw, old.h * ch / ph)
            const at = (block, it) => {
                if (!it || !it.visible || !(it.width > 0)) return
                const q = it.mapToItem(infoProbe, 0, 0)
                parts.push({ block: block, x: old.x + q.x * sc / cw, y: old.y + q.y * sc / ch,
                             w: Math.max(4 / cw, it.width * sc / cw), h: Math.max(4 / ch, it.height * sc / ch) })
            }
            at("info", infoProbe.coreItem)
            at("infoflags", infoProbe.optionsItem)
            at("infoicons", infoProbe.iconsItem)
            at("tune", infoProbe.tuneItem)
        } else {
            // One line: the parts side by side in the line's order.
            const ws = [infoProbe.coreItem, infoProbe.optionsItem, infoProbe.iconsItem, infoProbe.tuneItem].map(it => it && it.visible ? it.width : 0)
            const total = ws.reduce((a, b) => a + b, 0)
            if (!(total > 0)) return
            let x = old.x
            ;["info", "infoflags", "infoicons", "tune"].forEach((block, k) => {
                const w = old.w * ws[k] / total
                if (w > 0) parts.push({ block: block, x: x, y: old.y, w: w, h: old.h })
                x += w
            })
        }
        page.ws.splitBlock(page.orientation, "info", parts)
    }
    // Roadmap 289: an arrangement older than the VFO knob gets it closed,
    // so + Add offers it.
    function migrateKnob() {
        if (!canvasOn || canvasArea.itemFor("knob")) return
        page.ws.addClosedBlock(page.orientation, "knob")
    }
    // Roadmap 269: Display 2-4 in every arrangement, closed (+ Add).
    // Roadmap 455: the Maestro blocks in every arrangement, closed (+ Add);
    // 184: the rotator's.
    function migrateMaestro() {
        if (!canvasOn) return
        for (const b of ["maestroRx", "maestroTx", "maestroKeys", "maestroStep", "knobB",
                         "kx3Band", "kx3Tx", "kx3Mode", "kx3Knobs", "kx3B", "kx3Lcd", "rotator"].concat(Engine.translation ? ["captions"] : [])) {
            if (!canvasArea.itemFor(b)) page.ws.addClosedBlock(page.orientation, b)
        }
    }
    function migrateDisplays() {
        if (!canvasOn) return
        for (const b of ["display2", "display3", "display4"]) {
            if (!canvasArea.itemFor(b)) page.ws.addClosedBlock(page.orientation, b)
        }
    }
    // The calls pad's block, new to a layout made before it: in the free room
    // right of the step size (else the mode, else the frequency), as tall as
    // that row, at most 140 px wide; hidden (Edit › its list) when no room.
    function migrateCalls() {
        if (!canvasOn || canvasArea.width <= 0 || canvasArea.itemFor("calls")) return
        page.ws.addClosedBlock(page.orientation, "calls")
        const open = (b) => { const it = canvasArea.itemFor(b); return it && !it.closed && it.w > 0 ? it : null }
        const a = open("stepsize") || open("mode") || open("frequency")
        if (!a) return
        const f = open("frequency")
        const gap = 6 / canvasArea.width
        const x = a.x + a.w + gap
        const w = Math.min(1 - gap - x, 140 / canvasArea.width)
        if (w * canvasArea.width < 72) return
        const tries = []
        if (f) tries.push({ y: Math.min(a.y, f.y), h: Math.max(a.y + a.h, f.y + f.h) - Math.min(a.y, f.y) })
        tries.push({ y: a.y, h: a.h })
        for (const t of tries) {
            const r = { x: x, y: t.y, w: w, h: t.h }
            if (t.h * canvasArea.height >= 36 && !canvasArea.overlapsAny("calls", r)) {
                page.ws.setRect(page.orientation, "calls", r)
                page.ws.setClosed(page.orientation, "calls", false)
                return
            }
        }
    }
    function migratePanButtons() {
        if (!canvasOn || canvasArea.width <= 0 || canvasArea.height <= 0) return
        if (canvasArea.itemFor("zoom") || canvasArea.itemFor("addslice")) return
        const p = canvasArea.itemFor("ptt")
        if (!p || !(p.w > 0) || !(p.h > 0)) return
        const gap = 6 / canvasArea.width
        const zoomMin = 150 / canvasArea.width
        const addMin = 120 / canvasArea.width
        // The row's ends: the display's above it, else the page's.
        const d = canvasArea.itemFor("display")
        const rowL = d && !d.closed ? Math.min(d.x, p.x) : 0
        const rowR = d && !d.closed ? Math.max(d.x + d.w, p.x + p.w) : 1
        const m = canvasArea.itemFor("macros")
        const sameRow = m && !m.closed && Math.abs(m.y - p.y) < p.h / 2
        const leftEnd = sameRow && m.x < p.x ? m.x : p.x
        const rightStart = sameRow && m.x > p.x ? m.x + m.w : p.x + p.w
        const free = (block, r) => r.w > 0 && !canvasArea.overlapsAny(block, r)
        let zoom = { block: "zoom", x: rowL, y: p.y, w: leftEnd - gap - rowL, h: p.h }
        let add = { block: "add", x: rightStart + gap, y: p.y, w: rowR - rightStart - gap, h: p.h }
        const parts = []
        let pw = p.w
        let px = p.x
        if (!(zoom.w >= zoomMin && free("zoom", zoom))) {
            const w = Math.min(p.w * 0.3, 210 / canvasArea.width)
            zoom = { block: "zoom", x: px, y: p.y, w: w, h: p.h }
            px += w + gap
            pw -= w + gap
        }
        if (!(add.w >= addMin && free("add", add))) {
            const w = Math.min(p.w * 0.2, 150 / canvasArea.width)
            pw -= w + gap
            add = { block: "add", x: px + pw + gap, y: p.y, w: w, h: p.h }
        }
        // − + Band B/S in the room Classic gives the four, + Slice / + Pan
        // in the other (View › Display buttons › Right: the four on PTT's
        // right, in Classic's order B/S Band − +).
        // The four take the wider room (a layout made under the other
        // setting), in Classic's order for the side they land on.
        let four = Engine.displayButtonsRight ? add : zoom
        let two = Engine.displayButtonsRight ? zoom : add
        if (two.w > four.w) {
            const t = four
            four = two
            two = t
        }
        const unit = (four.w - 3 * gap) / 4
        const slot = (i, n) => ({ x: four.x + i * (unit + gap), y: four.y, w: n * unit + (n - 1) * gap, h: four.h })
        const order = four.x > two.x ? [["bs", 0, 1], ["band", 1, 1], ["zoom", 2, 2]]
                                     : [["zoom", 0, 2], ["band", 2, 1], ["bs", 3, 1]]
        for (const o of order) parts.push(Object.assign({ block: o[0] }, slot(o[1], o[2])))
        if (px !== p.x || pw !== p.w) parts.push({ block: "ptt", x: px, y: p.y, w: pw, h: p.h })
        // + Slice and + Pan, each half of theirs (+ Pan first on the left,
        // as Classic's row has them there).
        const half = (two.w - gap) / 2
        const firstTwo = two.x < four.x ? "addpan" : "addslice"
        parts.push({ block: firstTwo, x: two.x, y: two.y, w: half, h: two.h })
        parts.push({ block: firstTwo === "addpan" ? "addslice" : "addpan", x: two.x + half + gap, y: two.y, w: half, h: two.h })
        page.ws.splitBlock(page.orientation, "ptt", parts)
    }

    // ── The parts that are one instance in either arrangement ──────────
    // The display, the pinned controls, Macros and PTT keep their state
    // (the waterfall, a held PTT) and their cost once: in Classic's cell
    // or in the own layout's block.
    // One of the waterfall's buttons on the PTT row (panButtonsBelow): the
    // row's height, the width shared with Macros and PTT.
    Component {
        id: panRowButton
        AppButton {
            required property string modelData
            readonly property bool zoomButton: modelData === "zoomOut" || modelData === "zoomIn"
            fitText: page.canvasOn
            objectName: ({ zoomOut: "zoomOutButtonBelow", zoomIn: "zoomInButtonBelow", band: "bandZoomButtonBelow",
                           bs: "tuneRowsButtonBelow", slice: "addSliceButtonBelow", pan: "addPanButtonBelow" })[modelData]
            visible: modelData === "slice" ? Engine.canAddSlice : (modelData === "pan" ? Engine.canAddPanadapter : true)
            text: ({ zoomOut: "−", zoomIn: "+", band: qsTr("Band"),
                     bs: Engine.tuneRowsShown ? qsTr("B/S") : qsTr("B/S ▲"),
                     slice: qsTr("+ Slice"), pan: qsTr("+ Pan") })[modelData]
            Accessible.name: ({ zoomOut: qsTr("Zoom out"), zoomIn: qsTr("Zoom in"), band: qsTr("Band"),
                                bs: qsTr("Band row and step buttons"), slice: qsTr("+ Slice"), pan: qsTr("+ Pan") })[modelData]
            Accessible.description: modelData === "bs" ? (Engine.tuneRowsShown ? qsTr("Shown; tap to hide them") : qsTr("Hidden; tap to show them")) : ""
            checked: modelData === "band" ? !!Engine.panDisplay.bandZoom : (modelData === "bs" ? Engine.tuneRowsShown : false)
            // As Macros beside them; smaller beside an open side drawer
            // where the six do not fit at that size (rowFit).
            font.pixelSize: Math.round((zoomButton ? Theme.buttonFont * 1.3 : macrosButton.font.pixelSize) * page.rowFit)
            leftPadding: zoomButton ? 0 : Math.round(6 * page.rowFit)
            rightPadding: zoomButton ? 0 : Math.round(6 * page.rowFit)
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: zoomButton ? Math.round(44 * page.rowFit) : implicitContentWidth + Math.round(12 * page.rowFit)
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitContentWidth + 16)
            Layout.maximumWidth: Math.max(Layout.minimumWidth, page.rowButtonWidth)
            onClicked: {
                if (modelData === "zoomOut") Engine.zoom(2.0)
                else if (modelData === "zoomIn") Engine.zoom(0.5)
                else if (modelData === "band") {
                    if (panView.bandPicker) panView.openBandChooser()
                    else Engine.setPanDisplay("bandZoom", checked ? 0 : 1)
                } else if (modelData === "bs") { Engine.logUi("B/S pressed: the display's button"); Engine.tuneRowsShown = !Engine.tuneRowsShown }
                else if (modelData === "slice") Engine.addSlice()
                else Engine.addPanadapter()
            }
            // B/S hidden says so, as on the waterfall (Michael Walker).
            Rectangle {
                anchors.fill: parent
                visible: parent.modelData === "bs" && !Engine.tuneRowsShown
                radius: Theme.radius
                color: "transparent"
                border.color: Theme.warning
                border.width: 2
            }
        }
    }
    // Roadmap 269: the panadapters' views. One pan: the display alone, as
    // always (it fills the host). Two or more on this page (a large screen;
    // a phone keeps one view): each pan in a view of its own, arranged by
    // PanLayout.js; the pan in focus (the active slice's) is the full
    // display, outlined, the others PanMiniView (a tap puts one in focus).
    // Roadmap 413 (a): with two radios both have their display here where both
    // fit (the same rule as two panadapters), the first radio's first; else,
    // and in the Maestro's face, whose two are one radio's, this one's alone.
    Item {
        id: radioHost
        parent: page.canvasOn ? blockDisplay.contentArea : panSlot
        anchors.fill: parent
        readonly property real gap: Math.round(Theme.spacing / 2)
        readonly property var other: Engine.other
        readonly property bool both: !!other && other.connectionState === "connected" && !panHost.perBlock && !panHost.maestro
                                     && PanLayout.viewCount(2, width, height, gap, Engine.panSideBySide) === 2
        readonly property var rects: both ? PanLayout.rects(2, width, height, gap, Engine.panSideBySide)
                                          : [{ x: 0, y: 0, w: width, h: height }]
        readonly property var own: both && Engine.second ? rects[1] : rects[0]
        readonly property var theirs: both ? rects[Engine.second ? 0 : 1] : own
        function place() { if (other) other.placeDisplay(both ? otherSlot : null) }
        onBothChanged: place()
        Component.onCompleted: place()
        Component.onDestruction: if (other && both) other.placeDisplay(null)
        Item {
            id: otherSlot
            objectName: "otherRadioSlot"
            visible: radioHost.both
            x: radioHost.theirs.x
            y: radioHost.theirs.y
            width: radioHost.theirs.w
            height: radioHost.theirs.h
        }
    }
    Item {
        id: panHost
        objectName: "panHost"
        parent: radioHost.parent
        x: radioHost.own.x
        y: radioHost.own.y
        width: radioHost.own.w
        height: radioHost.own.h
        readonly property real gap: Math.round(Theme.spacing / 2)
        // An own layout with Display 2-4 shown: a view in each shown display
        // block (sized by the user, so no least height), else the views
        // share this host (Classic, or a layout with Display alone).
        readonly property bool perBlock: page.canvasOn && (blockDisplay2.shown || blockDisplay3.shown || blockDisplay4.shown)
        readonly property var blocks: perBlock
            ? [blockDisplay, blockDisplay2, blockDisplay3, blockDisplay4].filter(b => b.shown) : []
        // The Maestro shows one or two, never more (its user guide, chapter
        // 12; the user, 2026-12-27), over each other: its arrow opens and
        // closes the second. Others open elsewhere stay open, not shown.
        readonly property bool maestro: page.face === "maestro"
        readonly property int count: perBlock ? Math.min(Engine.panIds.length, blocks.length)
                                              : maestro ? Math.min(2, Engine.panIds.length)
                                              : Engine.panOneView ? 1 : PanLayout.viewCount(Engine.panIds.length, width, height, gap, Engine.panSideBySide)
        // The pans shown and the focused one's place, worked out together
        // (as separate bindings one could see the other's old value for a
        // moment as the focus moved: one view, and 3D, for a frame).
        readonly property var plan: {
            const list = count > 1 ? PanLayout.shownPans(Engine.panIds, Engine.shownPanId, count) : []
            return { pans: list, focus: list.indexOf(Engine.shownPanId) }
        }
        readonly property var pans: plan.pans
        readonly property int focusIndex: plan.focus
        readonly property bool several: pans.length > 1 && focusIndex >= 0
        // RX A and RX B move a slice between the Maestro's two.
        readonly property var maestroPans: maestro && several ? pans : []
        onMaestroPansChanged: Engine.setMaestroPans(maestroPans)
        readonly property var rects: several && !perBlock ? PanLayout.rects(pans.length, width, height, gap, !maestro && Engine.panSideBySide) : []
        readonly property var focusRect: several && !perBlock ? rects[focusIndex] : ({ x: 0, y: 0, w: width, h: height })
        // Where the view at place i goes: its display block (perBlock; one
        // pan: the first shown display block), else this host.
        function holder(i) {
            // (Bounded: as blocks and pans change, one can be read before
            // the other has followed.)
            const b = perBlock && blocks.length > 0 ? blocks[Math.min(Math.max(0, i), blocks.length - 1)] : null
            return b ? b.contentArea : panHost
        }
        // Whether a display block holds a view (an empty one says how to
        // fill it).
        function shows(block) {
            const i = blocks.indexOf(block)
            return i >= 0 && i < Math.max(1, pans.length)
        }
        Repeater {
            model: panHost.several ? panHost.pans.filter(id => id !== Engine.shownPanId) : []
            delegate: PanMiniView {
                required property string modelData
                required property int index
                sideIndex: index
                readonly property int place: panHost.pans.indexOf(modelData)
                readonly property var slot: panHost.perBlock
                    ? ({ x: 0, y: 0, w: parent ? parent.width : 0, h: parent ? parent.height : 0 })
                    : panHost.rects[place] || ({ x: 0, y: 0, w: 0, h: 0 })
                parent: panHost.holder(place)
                panId: modelData
                x: slot.x
                y: slot.y
                width: slot.w
                height: slot.h
                rfLabelWidth: sliceBar.rightMeterWidth
            }
        }
        // The Maestro's own arrow at the display's lower edge (roadmap 566, its
        // user guide 12.1): up opens the second panadapter, down closes it.
        AppButton {
            objectName: "maestroPanArrow"
            z: 30
            readonly property string second: panHost.maestro && panHost.several ? panHost.pans[1] : ""
            visible: panHost.maestro && (second.length > 0 || Engine.canAddPanadapter)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            width: Theme.touchTarget * 1.9
            height: Theme.touchTarget
            opacity: 0.9
            focusPolicy: Qt.NoFocus
            text: second.length > 0 ? "\u25bc" : "\u25b2"
            font.pixelSize: Math.round(Theme.buttonFont * 1.5)
            Accessible.name: second.length > 0 ? qsTr("Close the second panadapter") : qsTr("Open a second panadapter")
            onClicked: second.length > 0 ? Engine.closePanadapter(second) : Engine.addMaestroPanadapter()
        }
        // The view in focus, outlined.
        Rectangle {
            objectName: "panFocusOutline"
            visible: panHost.several || radioHost.both
            parent: panHost.holder(panHost.focusIndex)
            z: 20
            x: panHost.perBlock ? 0 : panHost.focusRect.x
            y: panHost.perBlock ? 0 : panHost.focusRect.y
            width: panHost.perBlock ? parent.width : panHost.focusRect.w
            height: panHost.perBlock ? parent.height : panHost.focusRect.h
            color: "transparent"
            radius: Theme.radius
            border.color: Theme.accent
            border.width: 2
        }
    }
    // Several views show (Big buttons covers them and draws its own).
    Binding {
        target: Engine
        property: "severalPanViews"
        value: panHost.several && !Engine.bigButtons
        // Settled first: a passing state never switches 3D on and off.
        delayed: true
    }
    PanadapterView {
        id: panView
        // Display 2-4 shown: in the block of the pan in focus (one pan: the
        // first shown display block).
        parent: panHost.holder(panHost.focusIndex)
        x: panHost.perBlock ? 0 : panHost.focusRect.x
        y: panHost.perBlock ? 0 : panHost.focusRect.y
        width: panHost.perBlock ? parent.width : panHost.focusRect.w
        height: panHost.perBlock ? parent.height : panHost.focusRect.h
        rfLabelWidth: sliceBar.rightMeterWidth
        // Roadmap 417 (Ian Gilchrist VK1HF: "I can't see it ... where is it
        // hiding?"; the user chose the place from the pictures): when the
        // frequency row leaves the calls pad's box no room (the controls
        // pinned and a long info line), the view shows it at the
        // spectrum's top left corner. An own layout has it as a block.
        callsFallback: !page.canvasOn && !classicCalls.visible
        tuneFallback: page.canvasOn ? !blockCalls.visible : !classicTune.visible
        rotatorElsewhere: page.canvasOn && blockRotator.visible
        captionsElsewhere: page.canvasOn && blockCaptions.visible
        // A swipe in the open drawer must not tune.
        covers: [controlsDrawer.background, floatPanel.item]
        // B/S hides the band row and the step buttons: Band then picks the
        // bands. In an own layout B/S is not there (the layout decides
        // what shows) and Band picks when the Bands block is hidden.
        bandPicker: page.canvasOn ? !blockBands.shown : !page.tuneRowsOnPage
        tuneRowsToggle: !page.canvasOn
        maestroArrow: panHost.maestro
        // An own layout carries them in its Zoom and + Slice / + Pan blocks
        // (roadmap 268): none over the waterfall there either.
        buttonsBelow: page.panButtonsBelow || page.canvasOn
    }
    ControlsPanel {
        id: pinnedControls
        parent: page.canvasOn ? blockControls.contentArea : controlsSlot
        anchors.fill: parent
        multiSelect: true
    }
    // A spot's Tune (roadmap 137): its mode's Controls tab, in the pinned
    // panel when it shows, else in the drawer (opened by an alert's Tune).
    Connections {
        target: Engine
        function onControlsSectionRequested(name, open) {
            if (page.pinnedNow) {
                pinnedControls.showSection(name)
            } else {
                drawerPanel.showSection(name)
                if (open && !controlsDrawer.opened && !page.panelOut)
                    page.openControls()
            }
        }
    }
    AppButton {
        id: macrosButton
        objectName: "macrosButton"
        parent: page.canvasOn ? blockMacros.contentArea : macrosSlot
        anchors.fill: parent
        visible: macrosPanel.available
        text: Engine.macroRepeatSlot.length > 0 ? "↻ " + Engine.macroRepeatSlot : qsTr("Macros")
        fitText: page.canvasOn
        Accessible.name: Engine.macroRepeatSlot.length > 0 ? qsTr("Macros, %1 repeating").arg(Engine.macroRepeatSlot) : qsTr("Macros")
        warn: Engine.macroRepeatSlot.length > 0
        font.pixelSize: 17
        checked: macrosPanel.opened
        focusPolicy: Qt.NoFocus
        onClicked: macrosPanel.opened ? macrosPanel.close() : macrosPanel.open()
    }
    PttButton {
        id: ptt
        objectName: "pagePtt"
        touchBelow: page.pttTouchBelow
        parent: page.canvasOn ? blockPtt.contentArea : pttSlot
        anchors.fill: parent
        // FT8 / FT4 running hides it (Classic hides its whole row).
        visible: !(page.canvasOn && digiHidden)
        fontPx: 32
    }

    // The mode's macros over the display, above the PTT row (Tyler Akerman
    // K0OTC), as wide as the display's side at most; the drawer opening
    // closes it.
    MacrosPanel {
        id: macrosPanel
        anchorItem: page.canvasOn ? blockMacros : pttRow
        maxWidth: Math.min(page.canvasOn ? canvasArea.width : page.leftWidth, 720)
    }

    // A text field in the controls drawer or the macros panel that lets go
    // (a press beside it, Done, Return) leaves the keys with the drawer's
    // own focus scope (the Log tab's Loader), not with the page: Space was
    // no PTT until a control of the page was pressed (the user's iPad with
    // a Magic Keyboard, build 226). Whatever in them takes the keys and is
    // no text field gives them back to the page; a field, a dialog or a
    // list opened from them is in a popup of its own and keeps them.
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

    // With the panel hidden, controls slide in from the right over the
    // waterfall (no dimming; tap outside or swipe back to close). Edge swipes
    // do not open it, so a PTT press near the edge never becomes a drag.
    Drawer {
        id: controlsDrawer
        objectName: "controlsDrawer"
        // The screen reader opens it in the shown tab (MobileEngineScreenReader.cpp).
        property Item screenReaderStart: drawerPanel.currentContent
        edge: page.stacked ? Qt.BottomEdge : Qt.RightEdge
        // At least 320 pt beside the display: a narrow window's 40 % cut the
        // panel's buttons short.
        // In landscape with no Pin Controls the × sits beside the section
        // buttons (ControlsPanel.closeInGrid): the drawer is that much wider.
        width: page.stacked ? page.width
                             : Math.min(Math.max(page.width * 0.4, 320 * Theme.bigScale), 460 * Theme.bigScale)
                               + (drawerPanel.closeInGrid ? drawerPanel.closeColumn : 0)
        // Landscape: ends above the page's PTT row, which stays usable, so
        // the drawer needs no PTT of its own; to the window's bottom while
        // FT8 / FT4 hides PTT (sideDrawerFull). Portrait (from the bottom)
        // covers it and carries a copy.
        // Upright with the on-screen keyboard up it takes the whole page above
        // the keyboard, as Full-screen controls: half of a short page left
        // the Log tab's call field one line high (an opened OnePlus Open).
        // Its own height counts above what covers the window's bottom (the
        // keyboard, or the navigation bar: Qt pads the content by that). At
        // the side it starts at the window's top, the status bar's height
        // above the page.
        height: page.stacked ? (page.keyboardDrawerShort
                                 ? page.keyboardDrawerNeed + page.keyboardCover
                                 : page.controlsFull || page.keyboardUp
                                 ? (parent ? parent.height : page.height)
                                 : Math.min(page.height * 0.5, 560) + page.barBottom)
                              : page.sideDrawerFull ? (parent ? parent.height : page.height)
                              : page.barTop + page.height - page.pttHeight - Theme.spacing - page.bottomGap - page.rowInset
        // From the window's edge: Qt otherwise keeps popups inside the safe
        // area (above Android's navigation bar).
        margins: 0
        // The on-screen keyboard over the drawer's lower part (roadmap 142):
        // a drawer reaching the window's bottom keeps its controls and PTT
        // above it (Qt places a bottom drawer at the window's edge whatever
        // its margins, so it grows by the keyboard instead and pads that).
        readonly property real keyboardOver: (edge === Qt.BottomEdge || height >= page.Window.height - 1)
                                             ? page.keyboardCover : 0
        dim: false
        dragMargin: 0
        onAboutToShow: {
            macrosPanel.close()
            // Roadmap 600 (Michel Rougié F5GNM): the transmission goes on, as
            // a PTT stays in sight to end it: the drawer's own upright, the
            // page's beside the side drawer. Where an own layout puts PTT
            // under the side drawer it ends, as it always did.
            if (!page.stacked && !page.sidePttClear)
                Engine.setPtt(false, "controls drawer opened")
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
            // Qt already pads a popup's content by the safe area. A drawer
            // that reaches the window's bottom keeps the page's own margin
            // there (its Close and PTT level with the page's row). The side
            // drawer that ends above the PTT row has no edge under it: half
            // a spacing, as the phone's drawer. It had the full margin and
            // 12 more, 23 pt of nothing between its last line and PTT (the
            // user, the preview of build 213, marked in red: "controls
            // laatikon alalaitaa ennen ptt ... jos tuota mustaa tyhjää siinä
            // ei olisi teksti näkyisi kokonaan").
            anchors.bottomMargin: controlsDrawer.keyboardOver > 0
                                  ? Theme.spacing + Math.max(0, controlsDrawer.keyboardOver - controlsDrawer.SafeArea.margins.bottom)
                                  : controlsDrawer.height >= page.Window.height - 1
                                  ? page.bottomGap + Math.max(0, 12 - controlsDrawer.SafeArea.margins.bottom)
                                  : Theme.spacing / 2
            spacing: Theme.spacing
            Item {
                id: drawerSlot
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
            // One panel for the drawer and for the floating frame (557): it
            // moves between them with its tab as it was.
            ControlsPanel {
                id: drawerPanel
                parent: page.windowShown && ownWindow.item ? ownWindow.item.slot
                        : page.floatShown && floatPanel.item ? floatPanel.item.slot : drawerSlot
                anchors.fill: parent
                // Pinning would not show where the panel does not fit, nor in
                // an own layout (its Controls block is the pinned panel).
                // Pinning would not show where Classic's panel does not fit;
                // in an own layout it brings the Controls block back.
                showPinButton: !page.panelOut && (page.canvasOn ? !page.canvasControls : page.pinFits)
                showDetachButton: !page.panelOut && page.floatFits && !page.pinnedNow
                onDetachRequested: {
                    controlsDrawer.close()
                    Engine.controlsDetached = true
                    Engine.controlsFloatOpen = true
                }
                onPinRequested: {
                    controlsDrawer.close()
                    if (page.canvasOn) {
                        page.pinControlsBlock()
                    } else {
                        Engine.controlsVisible = true
                    }
                }
                // Landscape has no Close at the bottom: a × at the top.
                showCloseButton: !page.stacked && !page.panelOut
                onCloseRequested: controlsDrawer.close()
            }
            // Upright: Close, full height and the PTT copy, as on the phone.
            RowLayout {
                visible: page.stacked
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                AppButton {
                    objectName: "closeControls"
                    Layout.fillWidth: drawerPtt.digiHidden
                    Accessible.name: qsTr("Close controls")
                    Layout.preferredWidth: Math.max(110, page.width * 0.18)
                    Layout.preferredHeight: drawerPtt.digiHidden ? Theme.touchTarget : page.pttHeight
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
                    Layout.preferredHeight: drawerPtt.digiHidden ? Theme.touchTarget : page.pttHeight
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
                    id: drawerPtt
                    objectName: "drawerPtt"
                    touchBelow: page.pttTouchBelow
                    visible: !digiHidden
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.pttHeight
                    fontPx: 32
                }
            }
        }
    }

    // The floating Controls panel (roadmap 557): made only while it shows.
    Loader {
        id: floatPanel
        active: page.floatShown
        z: 60
        // The frame sizes itself; the loader only holds it.
        sourceComponent: FloatingControls {
            parent: floatPanel.parent
            z: 60
            orientation: page.orientation
            bottomLimit: {
                // Classic: above the PTT row (what moves it named here, as a
                // mapped place is no dependency).
                page.height; page.bottomRowHeight; pttRow.y; pttRow.height
                return !page.canvasOn && pttRow.visible && parent ? pttRow.mapToItem(parent, 0, 0).y : parent ? parent.height : 0
            }
            onDockRequested: {
                Engine.controlsDetached = false
                Engine.controlsFloatOpen = false
                controlsDrawer.open()
            }
            onCloseRequested: Engine.controlsFloatOpen = false
            onWindowRequested: Engine.controlsOwnWindow = true
        }
    }
    // ... and in a window of its own (Windows and Linux).
    Loader {
        id: ownWindow
        active: page.windowShown
        sourceComponent: ControlsWindow {
            transientParent: page.Window.window
            freqDialog: operateKeys.freqDialog
            onDockRequested: {
                Engine.controlsFloatOpen = false
                Engine.controlsDetached = false
                Engine.controlsOwnWindow = false
                controlsDrawer.open()
            }
            onCloseRequested: Engine.controlsFloatOpen = false
        }
    }

    // PTT while the side drawer is open. The drawer is modal: a press outside
    // it is not passed on and closes it, so the page's PTT, in full view
    // under the drawer's lower edge, did nothing but close the drawer (the
    // user, an opened OnePlus Open with the Log tab and the keyboard up:
    // "PTT poistaa loginäkymän"; the call field and its keyboard went with
    // it). As the upright drawer carries a PTT of its own, the side drawer
    // has one too: a copy over the page's button, in a popup above the
    // drawer, which takes the press. Everything else outside the drawer
    // stays as it was (a tap closes the drawer and does nothing more).
    // Not where the drawer covers the page's PTT (an own layout may put it
    // there), and kept while held, should the drawer close under the finger.
    readonly property bool sidePttClear: {
        if (!canvasOn)
            return true     // Classic: the drawer ends above the PTT row
        // What moves the button or the drawer in an own layout.
        page.width; page.height; ptt.width; ptt.height; ptt.parent
        controlsDrawer.width; controlsDrawer.height; page.ws.active; page.layoutEditing
        const at = ptt.mapToItem(page, 0, 0)
        return at.x + ptt.width <= page.width - controlsDrawer.width || at.y >= controlsDrawer.height
    }
    readonly property bool sidePttWanted: controlsDrawer.visible && !stacked && ptt.visible && !ptt.digiHidden
                                          && !Engine.bigButtons && sidePttClear
    readonly property bool sidePttShown: sidePttWanted || sidePtt.held
    Popup {
        id: sidePttPopup
        objectName: "sidePttPopup"
        parent: ptt
        x: 0
        y: 0
        // Open as long as the drawer is, from the moment it has opened: its
        // place among the popups is then right above the drawer and under
        // every dialog opened from the drawer later (Logbooks…, Setup),
        // which cover it as they cover the page's PTT. Whether the button
        // shows only sizes it: opened anew (a turned device, FT8 stopped) it
        // would land above such a dialog.
        visible: controlsDrawer.opened || sidePtt.held
        width: page.sidePttShown ? ptt.width : 0
        height: page.sidePttShown ? ptt.height : 0
        margins: -1
        padding: 0
        modal: false
        dim: false
        focus: false
        closePolicy: Popup.NoAutoClose
        enter: null
        exit: null
        background: null
        contentItem: PttButton {
            id: sidePtt
            objectName: "sidePtt"
            touchBelow: ptt.touchBelow
            visible: page.sidePttShown
            fontPx: ptt.fontPx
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
    // Own layouts: a name of the operator's, and deleting one (the app's
    // own buttons, as SetupSuggestion: Qt's standard ones came in the
    // system's language and light).
    Dialog {
        id: renameDialog
        objectName: "renameLayout"
        // Named on its item: Accessible on a Popup itself is refused ("must be
        // attached to an object deriving from Item").
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Rename layout"))
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(400, page.width - 48)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
        onAboutToShow: nameField.text = page.ws.activeLabel
        onOpened: {
            nameField.forceActiveFocus()
            nameField.selectAll()
        }
        function done(ok) {
            if (ok) page.ws.rename(page.ws.active, nameField.text)
            close()
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                text: qsTr("Rename layout")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(20)
                font.bold: true
            }
            AppTextField {
                id: nameField
                objectName: "layoutNameField"
                Layout.fillWidth: true
                selectByMouse: true
                // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
                EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                onAccepted: renameDialog.done(true)
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    text: qsTr("Cancel")
                    Layout.fillWidth: true
                    onClicked: renameDialog.done(false)
                }
                AppButton {
                    objectName: "layoutRenameOk"
                    text: qsTr("Rename")
                    Layout.fillWidth: true
                    onClicked: renameDialog.done(true)
                }
            }
        }
    }
    Dialog {
        id: deleteLayoutDialog
        objectName: "deleteLayout"
        // Named on its item: Accessible on a Popup itself is refused ("must be
        // attached to an object deriving from Item").
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Delete layout"))
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(420, page.width - 48)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                text: qsTr("Delete layout")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(20)
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Delete %1? The screen goes back to Classic.").arg(page.ws.activeLabel)
                color: Theme.textDim
                font.pixelSize: Theme.px(15)
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    text: qsTr("Cancel")
                    Layout.fillWidth: true
                    onClicked: deleteLayoutDialog.close()
                }
                AppButton {
                    objectName: "layoutDeleteYes"
                    text: qsTr("Delete")
                    warn: true
                    Layout.fillWidth: true
                    onClicked: {
                        deleteLayoutDialog.close()
                        page.ws.remove(page.ws.active)
                        page.ws.canvas = false
                        page.stopEditing()
                    }
                }
            }
        }
    }
    LogPage { id: logPage; view: Engine.workspace.canvas ? "own" : "classic" }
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
    // The Controls drawer open again on a page built anew while it was open
    // (a foldable's other screen): see Engine.controlsDrawerOpen. Not where
    // the controls are pinned instead.
    property bool leaving: false
    Component.onCompleted: {
        page.forceActiveFocus()
        Qt.callLater(page.migrateSlices)
        if (Engine.controlsDrawerOpen)
            Qt.callLater(() => { if (!(page.canvasOn ? page.canvasControls : page.panelPinned)) controlsDrawer.open() })
    }
    // A layout switch (rotation, Split View, fold/unfold) destroys this page;
    // a held PTT must not outlive its button.
    Component.onDestruction: {
        leaving = true
        Engine.keyboardInDrawer = false
        Engine.keyboardOnPage = false
        Engine.stopTransmit("layout changed")
    }
    // Roadmap 335: the Profiles block's panel, the Prof tab's Global profile
    // part (load, Save as…, Save, Delete) and Close.
    Popup {
        id: globalProfilePopup
        objectName: "globalProfilePopup"
        modal: true
        dim: false
        x: Math.round((page.width - width) / 2)
        y: Math.round((page.height - height) / 3)
        width: Math.min(420, Theme.windowWidth - 2 * Theme.spacing)
        margins: Theme.spacing
        bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: PanelContent {
            title: qsTr("Global profile")
            panel: globalProfilePopup
            ProfileControls {
                globalOnly: true
                Layout.fillWidth: true
            }
        }
        onClosed: page.forceActiveFocus()
    }
}
