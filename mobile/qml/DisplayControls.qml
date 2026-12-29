import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import AetherMobile

// Display: the band row and step buttons, 2D waterfall or 3D (spots have a
// tab of their own since build 203, SpotsControls.qml),
// waterfall black level and colour gain (on
// top of the auto-tracked noise floor; Auto off holds it), and the spectrum
// trace's range (Auto, or reference level and range). Remembered on this
// device.
// Meter styles are chosen on each meter (tap it).
ColumnLayout {
    id: view
    spacing: Theme.spacing / 2
    implicitWidth: 200

    // Big buttons (roadmap 55, Michael Walker): the page covered by a few
    // large controls.
    AppButton {
        objectName: "bigButtonsOpen"
        Layout.fillWidth: true
        // Already there, it leaves: the button did nothing then, and a tester
        // who had not found Exit's hold took himself for stuck (Kent
        // Winrich, FB 2026-11-24, Android beta 117; roadmap 161).
        text: Engine.bigButtons ? qsTr("Exit Big buttons") : qsTr("Big buttons")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.bigButtons = !Engine.bigButtons
    }
    // Roadmap 289: Big buttons tune with − and + or with a VFO knob.
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Label {
            text: qsTr("Tune with")
            color: Theme.text
            font.pixelSize: Theme.px(14)
        }
        AppButton {
            objectName: "bigTunePlusMinus"
            Layout.fillWidth: true
            text: qsTr("− and +")
            checked: !Engine.bigKnob
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Big buttons tune with minus and plus")
            onClicked: Engine.bigKnob = false
        }
        AppButton {
            objectName: "bigTuneKnob"
            Layout.fillWidth: true
            text: qsTr("VFO knob")
            checked: Engine.bigKnob
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Big buttons tune with a VFO knob")
            onClicked: Engine.bigKnob = true
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Large − and + (or a VFO knob: turn it with one finger, a step a click) by the tuning step, the step and PTT on one screen: in the car (mounted, used as the law allows), with gloves or at a glance. Hold Exit to leave.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // Radio skin (roadmap 566, 574) here too, beside the layouts it dresses:
    // it was only in Setup › App, where many did not find it (the user,
    // 2026-12-29). The same setting, on every device.
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Label {
            text: qsTr("Radio skin")
            color: Theme.text
            font.pixelSize: Theme.px(14)
        }
        AppButton {
            objectName: "viewSkinSimple"
            Layout.fillWidth: true
            text: qsTr("Simple")
            checked: !Engine.realLook
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("%1: %2").arg(qsTr("Radio skin")).arg(text)
            onClicked: Engine.realLook = false
        }
        AppButton {
            objectName: "viewSkinReal"
            Layout.fillWidth: true
            text: qsTr("Real 3D")
            checked: Engine.realLook
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("%1: %2").arg(qsTr("Radio skin")).arg(text)
            onClicked: Engine.realLook = true
        }
    }

    // Own layouts (roadmap 113, Larry Averbeck W9FLA): the screen's parts
    // where the operator puts them, the desktop's Workspace Canvas. On the
    // tablet page (iPad, Mac, Android tablets); a phone keeps its own.
    readonly property QtObject ws: Engine.workspace
    Label {
        visible: !Theme.phoneLayout
        text: qsTr("Layout")
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(16)
    }
    Flow {
        visible: !Theme.phoneLayout
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        AppButton {
            objectName: "layoutClassic"
            text: qsTr("Classic")
            checked: !ws.canvas
            focusPolicy: Qt.NoFocus
            onClicked: ws.canvas = false
        }
        // Roadmap 423 (Ian Gilchrist VK1HF: "an old school style radio,
        // knobs and dials, no waterfall"): a ready-made layout beside
        // Classic; the first tap adds it as an own layout (then listed
        // below, editable as any other), one tap on Classic goes back.
        AppButton {
            objectName: "layoutRadioFace"
            visible: { ws.revision; return !ws.hasPreset("radioface") }
            text: qsTr("Radio face")
            focusPolicy: Qt.NoFocus
            onClicked: {
                const r = ws.usePreset("radioface")
                if (r.ok !== true && r.error) layoutNote.show(r.error)
            }
        }
        // Roadmap 455 (the user's Maestro C layout): the Maestro's controls
        // beside the display, ready-made as Radio face is.
        AppButton {
            objectName: "layoutMaestro"
            visible: { ws.revision; return !ws.hasPreset("maestro") }
            text: qsTr("Maestro")
            focusPolicy: Qt.NoFocus
            onClicked: {
                const r = ws.usePreset("maestro")
                if (r.ok !== true && r.error) layoutNote.show(r.error)
            }
        }
        // Roadmap 558 (Ian Gilchrist VK1HF): the Elecraft KX3's front panel.
        AppButton {
            objectName: "layoutKx3"
            visible: { ws.revision; return !ws.hasPreset("kx3") }
            text: "KX3"
            focusPolicy: Qt.NoFocus
            onClicked: {
                const r = ws.usePreset("kx3")
                if (r.ok !== true && r.error) layoutNote.show(r.error)
            }
        }
        AppButton {
            objectName: "layoutKx3Plain"
            visible: { ws.revision; return !ws.hasPreset("kx3plain") }
            text: qsTr("KX3, no waterfall")
            focusPolicy: Qt.NoFocus
            onClicked: {
                const r = ws.usePreset("kx3plain")
                if (r.ok !== true && r.error) layoutNote.show(r.error)
            }
        }
        Repeater {
            model: ws.layouts
            delegate: AppButton {
                required property var modelData
                objectName: "layout:" + modelData.id
                text: modelData.label
                checked: ws.canvas && ws.active === modelData.id
                focusPolicy: Qt.NoFocus
                // Roadmap 344: a press and hold for its own menu.
                onPressAndHold: {
                    layoutMenu.layoutId = modelData.id
                    layoutMenu.layoutLabel = modelData.label
                    layoutMenu.popup(this, 0, height)
                }
                onClicked: {
                    ws.active = modelData.id
                    ws.canvas = true
                }
            }
        }
    }
    RowLayout {
        visible: !Theme.phoneLayout
        Layout.fillWidth: true
        AppButton {
            objectName: "layoutEdit"
            text: ws.canvas ? qsTr("Edit") : qsTr("Edit a copy")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: ws.requestEdit(false)
        }
        AppButton {
            objectName: "layoutNew"
            text: qsTr("New")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: ws.requestEdit(true)
        }
        // Roadmap 344 (Larry Averbeck W9FLA): a layout file back in, from
        // another device or a friend (Export in a layout's hold menu).
        AppButton {
            objectName: "layoutImport"
            text: qsTr("Import…")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: {
                layoutTools.picking = Engine.pickDocument("layoutImport")
                if (!layoutTools.picking) importLayoutDialog.open()
            }
        }
    }
    // What the last export or import did (a desktop shows where the file
    // went); gone after a while.
    Label {
        id: layoutNote
        objectName: "layoutNote"
        visible: text.length > 0
        Layout.fillWidth: true
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
        Timer { id: layoutNoteTimer; interval: 8000; onTriggered: layoutNote.text = "" }
        function show(t) { text = t; layoutNoteTimer.restart() }
    }
    // Roadmap 344: a layout's own menu, from a press and hold on its button.
    AppMenu {
        id: layoutMenu
        objectName: "layoutMenu"
        property string layoutId: ""
        property string layoutLabel: ""
        MenuItem {
            objectName: "layoutMenuRename"
            text: qsTr("Rename…")
            onTriggered: {
                renameLayoutField.text = layoutMenu.layoutLabel
                renameLayoutDialog.open()
            }
        }
        MenuItem {
            objectName: "layoutMenuDuplicate"
            text: qsTr("Duplicate")
            onTriggered: {
                const copy = ws.duplicate(layoutMenu.layoutId)
                if (copy.length > 0) layoutNote.show(qsTr("A copy of “%1” made.").arg(layoutMenu.layoutLabel))
            }
        }
        MenuItem {
            objectName: "layoutMenuExport"
            text: qsTr("Export…")
            onTriggered: {
                const r = ws.exportLayout(layoutMenu.layoutId)
                layoutNote.show(r.ok ? (r.note || "") : r.error)
            }
        }
        MenuItem {
            objectName: "layoutMenuDelete"
            text: qsTr("Delete…")
            onTriggered: deleteLayoutAsk.open()
        }
    }
    QtObject {
        id: layoutTools
        // Android's picker answers every copy of this tab: only the one that
        // asked takes the file.
        property bool picking: false
    }
    Connections {
        target: Engine
        function onDocumentPicked(purpose, url) {
            if (purpose !== "layoutImport" || !layoutTools.picking) return
            layoutTools.picking = false
            view.importLayoutFrom(url)
        }
    }
    function importLayoutFrom(url) {
        const r = ws.importLayout(url)
        layoutNote.show(r.ok ? qsTr("Imported “%1”: tap it above to use it.").arg(r.name) : r.error)
    }
    FileDialog {
        id: importLayoutDialog
        title: qsTr("Import a layout")
        fileMode: FileDialog.OpenFile
        nameFilters: Qt.platform.os === "android" ? []
                     : [qsTr("OksaSDR layouts (*.json)"), qsTr("All files (*)")]
        onAccepted: view.importLayoutFrom(selectedFile)
    }
    AppDialog {
        id: renameLayoutDialog
        objectName: "renameLayoutDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 2 * Theme.spacing : 400, 420)
        modal: true
        title: qsTr("Rename “%1”").arg(layoutMenu.layoutLabel)
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            AppTextField {
                id: renameLayoutField
                objectName: "renameLayoutField"
                Layout.fillWidth: true
                selectByMouse: true
                onAccepted: renameLayoutDialog.accept()
            }
        }
        onOpened: { renameLayoutField.forceActiveFocus(); renameLayoutField.selectAll() }
        onAccepted: {
            const name = renameLayoutField.text.trim()
            if (name.length > 0) ws.rename(layoutMenu.layoutId, name)
        }
    }
    AppDialog {
        id: deleteLayoutAsk
        objectName: "deleteLayoutAsk"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 2 * Theme.spacing : 400, 420)
        modal: true
        title: qsTr("Delete “%1”?").arg(layoutMenu.layoutLabel)
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                text: qsTr("It cannot be undone. Export keeps a copy as a file.")
                wrapMode: Text.Wrap
                color: Theme.text
            }
        }
        onAccepted: ws.remove(layoutMenu.layoutId)
    }
    Label {
        visible: !Theme.phoneLayout
        Layout.fillWidth: true
        text: qsTr("Hold a layout to rename, duplicate, export or delete it. ") + qsTr("Arrange the screen yourself: in Edit drag a part to move it, tap it and drag its corners or edges to resize it, × hides it and + Add brings it back. Each layout keeps landscape and portrait apart; Classic stays as it is.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // The band row and the step buttons (also B/S on the display), and what
    // the step buttons step by (Larry Averbeck).
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        Label { text: qsTr("Bands and steps"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.fillWidth: true }
        AppButton {
            Accessible.name: qsTr("%1: %2").arg(qsTr("Bands and steps")).arg(text)
            text: Engine.tuneRowsShown ? qsTr("Shown") : qsTr("Hidden")
            checked: Engine.tuneRowsShown
            leftPadding: 10
            rightPadding: 10
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.logUi("B/S pressed: View tab, Bands and steps"); Engine.tuneRowsShown = !Engine.tuneRowsShown }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            text: qsTr("1 Hz – 1 kHz")
            checked: !Engine.radioStepButtons
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            focusPolicy: Qt.NoFocus
            onClicked: Engine.radioStepButtons = false
        }
        AppButton {
            text: qsTr("STEP ×1 ×10 ×100")
            checked: Engine.radioStepButtons
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            focusPolicy: Qt.NoFocus
            onClicked: Engine.radioStepButtons = true
        }
    }
    // Roadmap 407 B (Ian Gilchrist VK1HF: "use the +1 and -1 tuning
    // buttons and reassign those"; the user: it suits the larger screens):
    // the smallest pair as one Mute.
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Mute in place of the smallest step")
            color: Theme.text
            font.pixelSize: Theme.px(15)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        AppButton {
            objectName: "stepMuteOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Mute in place of the smallest step")).arg(text)
            text: Engine.stepMuteButton ? qsTr("On") : qsTr("Off")
            checked: Engine.stepMuteButton
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.stepMuteButton = !Engine.stepMuteButton
        }
    }
    // This app's look and behaviour (Theme, Text size, Zoom buttons, Band
    // plan, Felt taps, Hints, New versions) are set seldom: Setup › App
    // (roadmap 131, the user: the Controls tabs keep what is used while
    // operating, one button to where the rest is set).
    AppButton {
        objectName: "openAppSetup"
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        text: qsTr("Theme, text size, band plan…")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.openSetup(11)
    }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            objectName: "view2D"
            text: qsTr("2D waterfall")
            checked: !Engine.spectrum3D
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.spectrum3D = false
        }
        AppButton {
            objectName: "view3D"
            // Roadmap 269: kept while several pan views show 2D (3D is one
            // view at a time on the GPU), back with one view.
            text: Engine.severalPanViews ? qsTr("3D with one pan") : qsTr("3D")
            checked: Engine.spectrum3D
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.spectrum3D = true
        }
    }
    // Roadmap 269: several panadapters on a large screen or a foldable's
    // inner screen: one view (as before), two over each other (A over B) or
    // side by side; three and four have one arrangement each (A|B over C,
    // 2×2). The user's choice (2026-12-18); where the views would not fit
    // (PanLayout.js) the fit rule goes first. Shown while there are two or more.
    RowLayout {
        visible: !Theme.phoneLayout && Engine.panCount > 1
        Layout.fillWidth: true
        Label {
            text: qsTr("Pans")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
        }
        AppButton {
            objectName: "panOne"
            text: qsTr("One")
            checked: Engine.panOneView
            Layout.fillWidth: true
            fitText: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.panOneView = true
        }
        AppButton {
            objectName: "panStacked"
            text: qsTr("Over each other")
            checked: !Engine.panOneView && !Engine.panSideBySide
            Layout.fillWidth: true
            fitText: true
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.panOneView = false; Engine.panSideBySide = false }
        }
        AppButton {
            objectName: "panSideBySide"
            text: qsTr("Side by side")
            checked: !Engine.panOneView && Engine.panSideBySide
            Layout.fillWidth: true
            fitText: true
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.panOneView = false; Engine.panSideBySide = true }
        }
    }
    // The noise floor the display reads (its auto levels, Auto AGC-T's
    // following) as a dashed line with its dBm, 2D and 3D (roadmap 48).
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Noise floor line")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "noiseFloorLine"
            text: Engine.noiseFloorLine ? qsTr("On") : qsTr("Off")
            checked: Engine.noiseFloorLine
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Noise floor line, %1").arg(Engine.noiseFloorLine ? qsTr("on") : qsTr("off"))
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.noiseFloorLine = !Engine.noiseFloorLine
        }
    }
    // Roadmap 359 (Joe N9VX): the slice kept in the display's middle while
    // tuning, the desktop's Center Lock; off, the display follows only near
    // its edges. Agreed on pictures 2026-12-13 (A: here, not Setup › App).
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Slice centred")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "centreLock"
            text: Engine.centreLock ? qsTr("On") : qsTr("Off")
            checked: Engine.centreLock
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Slice centred, %1").arg(Engine.centreLock ? qsTr("on") : qsTr("off"))
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.centreLock = !Engine.centreLock
        }
    }
    // The desktop's 3D Floor: how far under the noise the 3D zero sits (also
    // set by dragging the dBm scale on the display).
    Label {
        visible: Engine.spectrum3D
        text: qsTr("3D floor  %1 dB under the noise").arg(Engine.spectrum3DFloorDepth)
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "floor3dSlider"
        accessibleName: qsTr("3D floor")
        visible: Engine.spectrum3D
        Layout.fillWidth: true
        from: 0; to: 24; stepSize: 1
        value: Engine.spectrum3DFloorDepth
        onMoved: (v) => Engine.spectrum3DFloorDepth = Math.round(v)
    }
    // How much the 3D rows are smoothed: Off is as live as the 2D trace,
    // Light keeps narrow dips, Desktop is the desktop's calm surface.
    Label {
        visible: Engine.spectrum3D
        text: qsTr("3D smoothing")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    RowLayout {
        visible: Engine.spectrum3D
        Layout.fillWidth: true
        Repeater {
            model: [qsTr("Off"), qsTr("Light"), qsTr("Desktop")]
            delegate: AppButton {
                required property string modelData
                required property int index
                text: modelData
                checked: Engine.spectrum3DSmoothing === index
                Layout.fillWidth: true
                onClicked: Engine.spectrum3DSmoothing = index
            }
        }
    }
    // The desktop's 3D Gain: the 3D colours' gamma (higher lifts colour toward
    // the noise floor, lower keeps it for the strongest signals).
    Label {
        visible: Engine.spectrum3D
        text: qsTr("3D gain  %1").arg(Engine.spectrum3DGain)
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "gain3dSlider"
        accessibleName: qsTr("3D gain")
        visible: Engine.spectrum3D
        Layout.fillWidth: true
        from: 0; to: 100; stepSize: 1
        value: Engine.spectrum3DGain
        onMoved: (v) => Engine.spectrum3DGain = Math.round(v)
    }
    // The radio's FFT and waterfall pacing (the desktop's overlay menu):
    // averaging smooths the trace, FPS sets its frame rate, the waterfall
    // speed how fast lines scroll. Sent when a slider is released.
    component PanSetting: ColumnLayout {
        id: ps
        property string key: ""
        property string title: ""
        property int from: 0
        property int to: 100
        Layout.fillWidth: true
        spacing: 0
        Label {
            text: ps.title + "  " + Math.round(psSlider.shown)
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
        }
        // − / + at the ends (roadmap 324); a drag is sent on release, each
        // − / + step at once.
        FineSlider {
            id: psSlider
            objectName: ps.key + "Slider"
            accessibleName: ps.title
            Layout.fillWidth: true
            liveDrag: false
            from: ps.from; to: ps.to; stepSize: 1
            value: Engine.panDisplay[ps.key] !== undefined ? Engine.panDisplay[ps.key] : ps.from
            onMoved: (v) => Engine.setPanDisplay(ps.key, Math.round(v))
        }
    }
    PanSetting { key: "average"; title: qsTr("FFT average"); from: 0; to: 100 }
    PanSetting { key: "fps"; title: qsTr("FFT frames/s"); from: 5; to: 60 }
    PanSetting { key: "wfRate"; title: qsTr("Waterfall speed"); from: 1; to: 100 }

    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Waterfall"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.fillWidth: true }
        AppButton {
            text: qsTr("Auto")
            // Two buttons say "Auto": what each sets, after the word.
            Accessible.name: qsTr("Auto, waterfall level")
            checked: Engine.wfAutoLevel
            focusPolicy: Qt.NoFocus
            onClicked: Engine.wfAutoLevel = !Engine.wfAutoLevel
        }
    }
    Label { text: qsTr("Black level  %1").arg(Engine.wfBlackLevel); color: Theme.textDim; font.pixelSize: Theme.px(15) }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "blackLevelSlider"
        accessibleName: qsTr("Black level")
        Layout.fillWidth: true
        from: 0; to: 100; stepSize: 1
        value: Engine.wfBlackLevel
        onMoved: (v) => Engine.wfBlackLevel = Math.round(v)
    }
    Label { text: qsTr("Colour gain  %1").arg(Engine.wfColorGain); color: Theme.textDim; font.pixelSize: Theme.px(15) }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "colourGainSlider"
        accessibleName: qsTr("Colour gain")
        Layout.fillWidth: true
        from: 0; to: 100; stepSize: 1
        value: Engine.wfColorGain
        onMoved: (v) => Engine.wfColorGain = Math.round(v)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        Label { text: qsTr("Spectrum"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.fillWidth: true }
        AppButton {
            text: qsTr("Auto")
            Accessible.name: qsTr("Auto, spectrum range")
            checked: Engine.traceAutoRange
            focusPolicy: Qt.NoFocus
            onClicked: Engine.traceAutoRange = !Engine.traceAutoRange
        }
    }
    Label {
        text: qsTr("Reference  %1 dBm").arg(Engine.traceRefDbm)
        color: Theme.textDim
        opacity: Engine.traceAutoRange ? 0.5 : 1
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "refLevelSlider"
        accessibleName: qsTr("Reference level")
        enabled: !Engine.traceAutoRange
        Layout.fillWidth: true
        from: -140; to: 0; stepSize: 1
        value: Engine.traceRefDbm
        onMoved: (v) => Engine.traceRefDbm = Math.round(v)
    }
    // Range is the span in Auto too (Auto slides the level to the noise),
    // and the 3D view's height span.
    Label {
        text: qsTr("Range  %1 dB").arg(Engine.traceRangeDb)
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "rangeSlider"
        accessibleName: qsTr("Range")
        Layout.fillWidth: true
        from: 20; to: 150; stepSize: 5
        value: Engine.traceRangeDb
        onMoved: (v) => Engine.traceRangeDb = Math.round(v)
    }
    // The trace's colour (roadmap 163, Larry Averbeck W9FLA; the user chose
    // swatches, 2026-12-04): seven, each a finger's size, the chosen one
    // ringed. The 2D trace only, so hidden with 3D on (Big buttons' knob
    // spectrum, always 2D, takes it too).
    Label {
        visible: !Engine.spectrum3D
        text: qsTr("Trace colour  %1").arg(qsTr(Engine.traceColors()[Engine.traceColorIndex].name))
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    Flow {
        objectName: "traceColourSwatches"
        visible: !Engine.spectrum3D
        Layout.fillWidth: true
        spacing: Theme.spacing
        Repeater {
            model: Engine.traceColors()
            delegate: Rectangle {
                id: swatch
                required property var modelData
                required property int index
                readonly property bool chosen: Engine.traceColorIndex === index
                objectName: "traceColour" + modelData.name
                width: Theme.touchTarget
                height: Theme.touchTarget
                radius: width / 2
                color: modelData.color
                border.width: chosen ? 3 : 0
                border.color: Theme.text
                Rectangle {
                    visible: swatch.chosen
                    anchors.centerIn: parent
                    width: parent.width * 0.3
                    height: width
                    radius: width / 2
                    color: "#10161c"
                }
                Accessible.role: Accessible.RadioButton
                Accessible.name: qsTr(modelData.name)
                Accessible.checkable: true
                Accessible.checked: chosen
                Accessible.onPressAction: Engine.traceColorIndex = index
                TapHandler { onTapped: Engine.traceColorIndex = swatch.index }
            }
        }
    }
    // Roadmap 163 (Larry Averbeck W9FLA, Leon Singh 9Z4BM): a picture of
    // one's own behind the 2D spectrum, and how much it is dimmed. Also over
    // the KX3's panel in its own proportions, where 3D changes nothing.
    RowLayout {
        visible: !Engine.spectrum3D || Theme.panelWidth > 0
        Layout.fillWidth: true
        spacing: Theme.spacing
        Label {
            text: qsTr("Background picture")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
        }
        Image {
            objectName: "backgroundThumb"
            visible: Engine.displayPicture.length > 0
            source: Engine.displayPicture
            sourceSize.width: 200
            fillMode: Image.PreserveAspectCrop
            Layout.preferredWidth: Theme.touchTarget * 1.6
            Layout.preferredHeight: Theme.touchTarget
            Accessible.ignored: true
        }
        AppButton {
            objectName: "backgroundChoose"
            text: Engine.displayPicture.length > 0 ? qsTr("Change…") : qsTr("Choose…")
            Accessible.name: qsTr("Choose a background picture")
            focusPolicy: Qt.NoFocus
            onClicked: if (!Engine.pickDisplayPicture()) backgroundDialog.open()
        }
        AppButton {
            objectName: "backgroundRemove"
            visible: Engine.displayPicture.length > 0
            text: qsTr("Remove")
            Accessible.name: qsTr("Remove the background picture")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.removeDisplayPicture()
        }
        Item { Layout.fillWidth: true }
    }
    FileDialog {
        id: backgroundDialog
        title: qsTr("A background picture")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Pictures (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"), qsTr("All files (*)")]
        onAccepted: Engine.setDisplayPicture(selectedFile)
    }
    Label {
        visible: (!Engine.spectrum3D || Theme.panelWidth > 0) && Engine.displayPicture.length > 0
        text: qsTr("Picture dimmed  %1 %").arg(Engine.displayPictureDim)
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    FineSlider {
        objectName: "backgroundDim"
        accessibleName: qsTr("Picture dimmed")
        visible: (!Engine.spectrum3D || Theme.panelWidth > 0) && Engine.displayPicture.length > 0
        Layout.fillWidth: true
        from: 0; to: 90; stepSize: 5
        value: Engine.displayPictureDim
        onMoved: (v) => Engine.displayPictureDim = Math.round(v)
    }
    // The desktop's FFT Smooth and De-comb (roadmap 22): the 2D trace only,
    // so hidden with 3D on. Smooth evens the noise across frequency (linear
    // power, the floor not pulled down); De-comb draws a zoomed-in SSB
    // voice's comb of pitch harmonics as one outline. 0 is Off.
    Label {
        visible: !Engine.spectrum3D
        text: Engine.fftSmoothing > 0 ? qsTr("FFT smooth  %1 px").arg(Engine.fftSmoothing) : qsTr("FFT smooth  Off")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "fftSmoothSlider"
        accessibleName: qsTr("FFT smooth")
        visible: !Engine.spectrum3D
        Layout.fillWidth: true
        from: 0; to: 16; stepSize: 1
        value: Engine.fftSmoothing
        onMoved: (v) => Engine.fftSmoothing = Math.round(v)
    }
    Label {
        visible: !Engine.spectrum3D
        text: Engine.fftDecombHz > 0 ? qsTr("De-comb  %1 Hz").arg(Engine.fftDecombHz) : qsTr("De-comb  Off")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    // − / + at the ends (roadmap 324, Larry Averbeck W9FLA: the sliders were
    // hard to set on a tablet), as on the other tabs.
    FineSlider {
        objectName: "fftDecombSlider"
        accessibleName: qsTr("De-comb")
        visible: !Engine.spectrum3D
        Layout.fillWidth: true
        from: 0; to: 600; stepSize: 10
        value: Engine.fftDecombHz
        onMoved: (v) => Engine.fftDecombHz = Math.round(v)
    }
}
