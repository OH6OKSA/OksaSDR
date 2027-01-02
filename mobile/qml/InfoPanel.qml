import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "AntennaNames.js" as Names

// The active slice at a glance and in reach, after the slice flag of
// SmartSDR-style clients: slice letter, TX tag, SPLIT, RX antenna (blue), TX
// antenna (red), filter width, the speaker and the tuning lock; then the
// DSP flags (lit when on) and AGC, which can run long. Each is a
// finger-sized target with its choices behind it: antennas open their
// chooser, the width and the flags the filter/DSP chooser, AGC its modes, AGC-T and RF gain;
// the speaker the volume and mute, the lock locks, the dot records the slice
// and the triangle plays it back (the radio's quick record).
// Two rows next to the frequency on a tablet; one row elsewhere.
Item {
    id: info
    property bool singleLine: false
    // The tablet shows the step under the mode instead (StepButton).
    property bool showStep: true
    // Groups, always-on first: the slice (letter, TX), the core settings
    // (antennas, filter width, AGC), the controls (speaker, lock); then the
    // optional SPLIT and DSP flags. Phones in portrait split them between the
    // frequency row and the row under it.
    property bool showIdentity: true
    property bool showCore: true
    property bool showControls: true
    property bool showOptions: true
    // TUNE, ATU and MEM at the first row's end (265): a tablet's Classic.
    property bool showTune: false
    // Row height as a share of the default (a compact beside-the-frequency line).
    property real rowScale: 1.0
    // Type size as a share of the default (the narrowest phones).
    property real fontScale: 1.0
    // Only measured (the tablet page's probes, shown at opacity 0): out of
    // the screen reader's way, which would read every probe as a second
    // panel.
    property bool measureOnly: false
    // Its parts, for an own layout's blocks (268) and Classic's measure:
    // the antennas / filter / AGC, SPLIT and DSP, the slice letter and TX
    // with the speaker, lock, record and play, and the tune buttons.
    readonly property Item coreItem: coreGroup
    readonly property Item optionsItem: optionsRow
    readonly property Item iconsItem: iconsGroup
    readonly property Item tuneItem: tuneSlot

    readonly property var activeSlice: {
        for (const s of Engine.slices) {
            if (s.active) return s
        }
        return null
    }
    readonly property real fontPx: Math.round((singleLine ? Theme.buttonFont * 0.85 : Theme.buttonFont * 1.15)
                                              * fontScale)
    // Height of a row, and so of every target in it.
    readonly property real rowH: Math.round((singleLine ? Theme.touchTarget : Theme.touchTarget * 0.8) * rowScale)
    readonly property real gap: Math.round(fontPx * 0.45)
    // The icons' least width on one line (lock, record, play: 21 px wide in
    // the phone's rows were hard to hit), 36 on a phone. Not in the tablet's
    // two lines beside the frequency: their width must shrink with the type,
    // or the page's fit (two probes, OperatePage) drops the panel under the
    // frequency and leaves the room beside it empty (the iPhone Duo's inner
    // screen did).
    property real iconW: Math.round(Theme.touchTarget * 0.82)
    // Off flags and idle icons: 5:1 on the header (#6b7785 was 3.5:1).
    readonly property color dim: Theme.light ? Theme.textDim : "#84919e"
    readonly property color rxColor: Theme.light ? Theme.accent : "#3fb6ff"

    function stepLabel(hz) {
        return hz >= 1000 ? (hz / 1000).toFixed(hz % 1000 ? 1 : 0) + " kHz" : hz + " Hz"
    }
    function widthLabel(hz) {
        if (hz <= 0) return ""
        return hz >= 1000 ? (hz / 1000).toFixed(1).replace(/\.0$/, "") + "K" : hz + ""
    }
    readonly property var flags: {
        Engine.dspKeys.length   // re-evaluate on DSP changes
        const keys = Engine.dspKeys
        const out = []
        // NB, NR, ANF (APF in CW) and BC always, the rarer ones only while
        // on, on every device (the user, 2026-12-02: the same flags
        // everywhere); a tap opens the chooser with them all.
        const base = ["NB", "NR", "ANF", "APF", "BC"]
        // NR2 / NR4 / RN2 / NNR: this device's own (381), shown while on.
        for (const k of ["NB", "NR", "ANF", "NRL", "ANFL", "ANFT", "NRS", "RNN", "NRF", "APF", "BC", "NR2", "NR4", "RN2", "NNR", "DFNR"]) {
            if (keys.indexOf(k) < 0) continue
            const on = Engine.dspOn(k)
            if (!on && base.indexOf(k) < 0) continue
            out.push({ text: k, on: on, idle: k === "BC" && !Engine.beatCancelAvailable })
        }
        if (Engine.cwMode) out.push({ text: "QSK", on: Engine.cwBreakIn })
        return out
    }
    // AGC-T set automatically (roadmap 112, Tommy Pierson W6TPR: his
    // Aurora shows AGC-A then): the radio's own Auto AGC-T, or the app's
    // Follow while it actually follows (not while it waits for a
    // measurement, transmits or measures). The one-off Auto measurement
    // leaves a fixed AGC-T, so the mode's letter stays; FM has no AGC.
    readonly property bool agcThresholdAuto: (!!Engine.agcAuto.radioOn || !!Engine.agcAuto.following)
                                             && !Engine.agcAuto.noAgc
    readonly property string agcText: {
        const m = Engine.agcMode.toLowerCase()
        if (m === "off") return "AGC-OFF"
        return agcThresholdAuto ? "AGC-A" : "AGC-" + m.charAt(0).toUpperCase()
    }

    implicitWidth: lines.implicitWidth
    implicitHeight: lines.implicitHeight

    // A tappable word: the row's full height, a little wider than the text,
    // pressed feedback. A button to a screen reader, named in words (the
    // word itself by default), a double tap acting as the tap.
    component Hit: Item {
        id: hit
        property alias text: label.text
        property alias color: label.color
        property string accessibleName: text
        property real fontPx: 16
        property real rowH: 40
        property real pad: 12
        signal tapped()
        signal held()
        implicitWidth: label.implicitWidth + pad
        implicitHeight: rowH
        Accessible.role: Accessible.Button
        Accessible.name: hit.accessibleName
        Accessible.ignored: info.measureOnly
        Accessible.onPressAction: hit.tapped()
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: Theme.light ? "#000000" : "#ffffff"
            opacity: area.pressed ? 0.15 : 0
        }
        Text {
            id: label
            Accessible.ignored: true
            anchors.centerIn: parent
            font.pixelSize: hit.fontPx
            font.bold: true
        }
        MouseArea {
            id: area
            anchors.fill: parent
            onClicked: hit.tapped()
            onPressAndHold: hit.held()
        }
    }

    Grid {
        id: lines
        anchors.verticalCenter: parent.verticalCenter
        columns: info.singleLine ? 2 : 1
        columnSpacing: info.gap
        rowSpacing: 0
        verticalItemAlignment: Grid.AlignVCenter

        // First row (272, the same order on every device): the step where
        // shown, the antennas, filter width and AGC, then SPLIT and the
        // DSP flags.
        Row {
            id: mainRow
            visible: info.showStep || info.showCore || info.showOptions
            spacing: 0
            // Tuning step (the desktop's STEP): tap to choose from the
            // radio's list. Tap-tune, the arrows and Pencil use it.
            Hit {
                id: stepHitItem
                objectName: "stepHit"
                visible: info.showStep
                text: info.stepLabel(Engine.stepHz)
                accessibleName: qsTr("Tuning step %1").arg(text)
                color: info.rxColor
                fontPx: info.fontPx
                rowH: info.rowH
                pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                onTapped: stepChooser.open()
            }
            // The antennas, filter width and AGC.
            Row {
                id: coreGroup
                visible: info.showCore
                spacing: 0
                Hit {
                    visible: (info.showCore) && (Engine.rxAntenna.length > 0)
                    text: Names.antennaShort(Engine.rxAntenna, Engine.antennaNames)
                    accessibleName: qsTr("Receive antenna %1").arg(Names.antennaFull(Engine.rxAntenna, Engine.antennaNames))
                    color: info.rxColor
                    fontPx: info.fontPx
                    rowH: info.rowH
                    pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                    onTapped: rxChooser.open()
                }
                Hit {
                    visible: (info.showCore) && (Engine.txAntenna.length > 0 && Engine.txAntennas.length > 0)
                    text: Names.antennaShort(Engine.txAntenna, Engine.antennaNames)
                    accessibleName: qsTr("Transmit antenna %1").arg(Names.antennaFull(Engine.txAntenna, Engine.antennaNames))
                    color: Theme.transmit
                    fontPx: info.fontPx
                    rowH: info.rowH
                    pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                    onTapped: txChooser.open()
                }
                Hit {
                    visible: (info.showCore) && (Engine.filterPresets.length > 0)
                    // Roadmap 382: A before the width while Auto fits it.
                    text: (Engine.adaptiveFilterActive ? "A" : "") + info.widthLabel(Engine.filterWidth)
                    accessibleName: Engine.adaptiveFilterActive ? qsTr("Filter width %1 Hz, fitted by Auto").arg(Engine.filterWidth)
                                                                : qsTr("Filter width %1 Hz").arg(Engine.filterWidth)
                    color: info.rxColor
                    fontPx: info.fontPx
                    rowH: info.rowH
                    pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                    onTapped: filterChooser.open()
                }
                Hit {
                    visible: info.showCore
                    text: info.agcText
                    accessibleName: info.agcThresholdAuto && Engine.agcMode.toLowerCase() !== "off"
                                    ? qsTr("AGC %1, AGC-T automatic").arg(Engine.agcMode)
                                    : qsTr("AGC %1").arg(Engine.agcMode)
                    color: info.rxColor
                    fontPx: info.fontPx
                    rowH: info.rowH
                    pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                    onTapped: agcChooser.open()
                }
            }
            // SPLIT and the DSP flags.
            Row {
                id: optionsRow
                visible: info.showOptions
                spacing: 0
                // Split, as the SPLIT badge of the SmartSDR/AetherSDR slice
                // flag: tap for a TX slice beside this one, tap again to end it.
                Hit {
                    objectName: "splitHit"
                    visible: (info.showOptions) && (Engine.splitAvailable)
                    text: "SPLIT"
                    accessibleName: Engine.splitActive ? qsTr("Split, on") : qsTr("Split, off")
                    color: Engine.splitActive ? Theme.warning : info.dim
                    fontPx: info.fontPx
                    rowH: info.rowH
                    pad: Math.round((info.singleLine ? 6 : 12) * info.fontScale)
                    onTapped: Engine.toggleSplit()
                    // Press and hold: split up 1, 5 or 10 kHz (the desktop's Split Up).
                    onHeld: splitChooser.open()
                }
                // DSP flags: tap for the filter/DSP chooser.
                Item {
                    implicitWidth: flagRow.implicitWidth + (info.singleLine ? 6 : 12)
                    implicitHeight: info.rowH
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("DSP: %1").arg(info.flags.map(f => f.on ? qsTr("%1 on").arg(f.text) : qsTr("%1 off").arg(f.text)).join(", "))
                    Accessible.ignored: info.measureOnly
                    Accessible.onPressAction: filterChooser.open()
                    Rectangle {
                        anchors.fill: parent
                        radius: 6
                        color: Theme.light ? "#000000" : "#ffffff"
                        opacity: flagArea.pressed ? 0.15 : 0
                    }
                    Row {
                        id: flagRow
                        anchors.centerIn: parent
                        spacing: info.gap
                        Repeater {
                            model: info.flags
                            delegate: Text {
                                required property var modelData
                                Accessible.ignored: true
                                text: modelData.text
                                font.pixelSize: info.fontPx
                                font.bold: modelData.on
                                color: modelData.on ? Theme.text : info.dim
                                opacity: modelData.idle ? 0.4 : 1
                            }
                        }
                    }
                    MouseArea { id: flagArea; anchors.fill: parent; onClicked: filterChooser.open() }
                }
            }
            // Record and play here while the flags row has room for them
            // (roadmap 399), else in the controls row: recPair below.
            Row {
                id: recRowUp
                visible: info.showOptions
            }
        }
        // Second row: the slice letter and TX, speaker, lock, record and
        // play, then TUNE, ATU and MEM.
        Row {
            id: secondRow
            visible: info.showIdentity || info.showControls || info.showTune
            spacing: 0
            Row {
                id: iconsGroup
                visible: info.showIdentity || info.showControls
                spacing: 0
                Row {
                    id: identityRow
                    visible: info.showIdentity
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    rightPadding: info.gap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: !info.activeSlice ? qsTr("No slice")
                                     : info.activeSlice.tx ? qsTr("Slice %1, the transmit slice").arg(info.activeSlice.letter)
                                     : qsTr("Slice %1").arg(info.activeSlice.letter)
                    Accessible.ignored: info.measureOnly
                    Rectangle {
                        width: letterText.implicitWidth + 10
                        height: letterText.implicitHeight + 4
                        radius: 4
                        color: Theme.sliceTag
                        Text {
                            id: letterText
                            Accessible.ignored: true
                            anchors.centerIn: parent
                            text: info.activeSlice ? info.activeSlice.letter : "–"
                            font.pixelSize: info.fontPx
                            font.bold: true
                            color: "#ffffff"
                        }
                    }
                    Rectangle {
                        visible: !!info.activeSlice && info.activeSlice.tx
                        width: txTagText.implicitWidth + 10
                        height: txTagText.implicitHeight + 4
                        radius: 4
                        color: Theme.transmitTag
                        Text {
                            id: txTagText
                            Accessible.ignored: true
                            anchors.centerIn: parent
                            text: "TX"
                            font.pixelSize: info.fontPx
                            font.bold: true
                            color: "#ffffff"
                        }
                    }
                }
                // Speaker: tap for the volume (AF gain) and mute. The slice's
                // volume beside it, as a phone shows its battery charge (testers
                // missed that a new slice plays at 50); written on the icon, the
                // number was cramped and 100 did not fit.
                Item {
                    id: controlsStart
                    objectName: "speakerHit"
                    visible: info.showControls
                    implicitWidth: (info.singleLine ? 10 : 12) + speaker.width + 3 + volumeText.implicitWidth
                    implicitHeight: info.rowH
                    Accessible.role: Accessible.Button
                    Accessible.name: (Engine.muted ? qsTr("Volume %1, muted") : qsTr("Volume %1")).arg(Math.round(Math.max(0, Math.min(100, Engine.afGain))))
                                     + (Engine.sleepLeft > 0 ? qsTr(", disconnects in %1 minutes").arg(Engine.sleepLeft) : "")
                    Accessible.ignored: info.measureOnly
                    Accessible.onPressAction: volumePopup.open()
                    Canvas {
                        id: speaker
                        x: (parent.width - width - 3 - volumeText.implicitWidth) / 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(info.fontPx * 1.4)
                        height: Math.round(info.fontPx * 1.2)
                        property bool muted: Engine.muted
                        onMutedChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const w = width, h = height
                            ctx.fillStyle = muted ? Theme.transmit : info.rxColor
                            ctx.strokeStyle = ctx.fillStyle
                            ctx.beginPath()
                            ctx.moveTo(0, h * 0.35); ctx.lineTo(w * 0.22, h * 0.35); ctx.lineTo(w * 0.5, h * 0.08)
                            ctx.lineTo(w * 0.5, h * 0.92); ctx.lineTo(w * 0.22, h * 0.65); ctx.lineTo(0, h * 0.65)
                            ctx.closePath(); ctx.fill()
                            ctx.lineWidth = Math.max(1.5, h * 0.1)
                            if (muted) {
                                ctx.beginPath(); ctx.moveTo(w * 0.62, h * 0.3); ctx.lineTo(w * 0.95, h * 0.7); ctx.stroke()
                                ctx.beginPath(); ctx.moveTo(w * 0.95, h * 0.3); ctx.lineTo(w * 0.62, h * 0.7); ctx.stroke()
                            } else {
                                ctx.beginPath(); ctx.arc(w * 0.5, h / 2, w * 0.25, -0.8, 0.8); ctx.stroke()
                                ctx.beginPath(); ctx.arc(w * 0.5, h / 2, w * 0.45, -0.8, 0.8); ctx.stroke()
                            }
                        }
                    }
                    Label {
                        id: volumeText
                        Accessible.ignored: true
                        anchors.left: speaker.right
                        anchors.leftMargin: 3
                        anchors.verticalCenter: parent.verticalCenter
                        text: Math.round(Math.max(0, Math.min(100, Engine.afGain)))
                              + (Engine.sleepLeft > 0 ? " z" + Engine.sleepLeft : "")
                        color: speaker.muted ? Theme.transmit : info.rxColor
                        font.pixelSize: Math.round(info.fontPx * 0.8)
                        font.bold: true
                    }
                    // Roadmap 407 A (Ian Gilchrist VK1HF: "a big mute button
                    // somewhere, rather than having to go into volume"): a
                    // press and hold mutes and unmutes, nothing new on screen.
                    Accessible.description: qsTr("hold to mute or unmute")
                    // Roadmap 533 (Pentti Pärnänen OH6PP, on a Mac): a right
                    // click does the same (takesRightClick: RightClick.h, iOS).
                    readonly property bool takesRightClick: true
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        function toggleMute(how) {
                            Engine.haptic("step")
                            Engine.muted = !Engine.muted
                            console.info("speaker:", how, Engine.muted ? "muted" : "unmuted")
                        }
                        onClicked: (mouse) => {
                            if (mouse.button === Qt.RightButton) toggleMute("right click,")
                            else volumePopup.open()
                        }
                        onPressAndHold: toggleMute("held,")
                    }
                }
                // Tuning lock: tap to lock; flashes when a tune is refused.
                Item {
                    id: lockItem
                    visible: info.showControls
                    implicitWidth: info.singleLine ? Math.max(info.slotMin, lockIcon.width + info.slotPad)
                                                   : Math.max(info.rowH * 0.9, lockIcon.width + 12)
                    implicitHeight: info.rowH
                    Accessible.role: Accessible.Button
                    Accessible.name: Engine.locked ? qsTr("Tuning lock, on") : qsTr("Tuning lock, off")
                    Accessible.ignored: info.measureOnly
                    Accessible.onPressAction: Engine.locked = !Engine.locked
                    Rectangle {
                        anchors.fill: parent
                        radius: 6
                        color: Theme.warning
                        opacity: 0
                        NumberAnimation on opacity { id: lockFlashAnim; from: 0.8; to: 0; duration: 500; running: false }
                    }
                    Canvas {
                        id: lockIcon
                        anchors.centerIn: parent
                        width: Math.round(info.fontPx * 1.0)
                        height: Math.round(info.fontPx * 1.25)
                        property bool locked: Engine.locked
                        onLockedChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const w = width, h = height
                            const col = locked ? Theme.warning : info.rxColor
                            ctx.strokeStyle = col
                            ctx.fillStyle = col
                            const lw = Math.max(1.5, w * 0.13)
                            ctx.lineWidth = lw
                            const bodyTop = h * 0.48
                            if (locked) {
                                ctx.fillRect(0, bodyTop, w, h - bodyTop)
                            } else {
                                ctx.strokeRect(lw / 2, bodyTop, w - lw, h - bodyTop - lw / 2)
                            }
                            // Shackle: closed over the body, or swung open.
                            const r = w * 0.3
                            // Open, the shackle stands as far right as its stroke stays inside
                            // the box (0.72 of the width put its right side 0.085 of it past
                            // the edge, cut off: roadmap 391, Ian Gilchrist VK1HF).
                            const cx = locked ? w / 2 : w - r - lw / 2
                            ctx.beginPath()
                            ctx.moveTo(cx - r, locked ? bodyTop : h * 0.36)
                            ctx.lineTo(cx - r, h * 0.3)
                            ctx.arc(cx, h * 0.3, r, Math.PI, 0, false)
                            ctx.lineTo(cx + r, bodyTop)
                            ctx.stroke()
                        }
                    }
                    MouseArea { anchors.fill: parent; onClicked: Engine.locked = !Engine.locked }
                    Connections {
                        target: Engine
                        function onTuneBlocked() { lockFlashAnim.restart() }
                    }
                }
                // Record and play here when the flags row has no room for
                // them (CW's APF and QSK, the SmartSDR+ filters on, a
                // narrow phone): where they were before build 255.
                Row {
                    id: recRowDown
                    visible: info.showControls
                }
            }
            // Roadmap 399 C (Larry Averbeck W9FLA: no Tuner meter in view while
            // receiving, so no tuner state; the user chose C): the amplifier's
            // and the tuner's state as small Pa and Tnr marks before TUNE, in
            // their state colours, each only while its device is there; a
            // tap opens its modes, as on a meter's name. Record and play go to
            // the flags row while it has room, to give the marks theirs (on a
            // 343 pt phone the marks pushed MEM off the screen).
            Item {
                id: devicesSlot
                objectName: "infoDevices"
                visible: info.showControls && (paMark.mode !== "" || tnrMark.mode !== "")
                implicitWidth: devicesRow.implicitWidth + (info.singleLine ? 6 : 12)
                implicitHeight: info.rowH
                Row {
                    id: devicesRow
                    anchors.centerIn: parent
                    spacing: 6
                    AmpStateChip {
                        id: paMark
                        objectName: "infoPa"
                        visible: mode !== ""
                        name: qsTr("Pa")
                        fontPx: Math.round(info.fontPx * 0.85)
                        roomWidth: 0
                    }
                    TunerStateChip {
                        id: tnrMark
                        objectName: "infoTnr"
                        visible: mode !== ""
                        name: qsTr("Tnr")
                        fontPx: Math.round(info.fontPx * 0.85)
                        roomWidth: 0
                    }
                }
            }
            // TUNE, ATU and MEM at the row's end (265), where the page asks
            // for them (a tablet's or a Mac's Classic; a phone gives them
            // its third top row's end).
            Item {
                id: tuneSlot
                visible: info.showTune
                implicitWidth: tuneGroup.implicitWidth + (info.singleLine ? 6 : 12)
                implicitHeight: info.rowH
                TuneGroup {
                    id: tuneGroup
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    fontScale: info.fontScale * 1.15
                    chipHeight: Math.round(info.rowH * 0.8)
                }
            }
        }
    }

    // ---- choosers ----
    FilterChooser {
        id: filterChooser
        y: info.height + 4
    }
    ChooserPopup {
        id: stepChooser
        objectName: "stepChooser"
        title: qsTr("Tuning step")
        options: Engine.stepList.map(hz => info.stepLabel(hz))
        current: info.stepLabel(Engine.stepHz)
        y: info.height + 4
        onPicked: (name) => {
            const list = Engine.stepList
            for (let i = 0; i < list.length; ++i) {
                if (info.stepLabel(list[i]) === name) {
                    Engine.setStepHz(list[i])
                }
            }
        }
    }
    ChooserPopup {
        id: splitChooser
        objectName: "splitChooser"
        title: Engine.splitActive ? qsTr("Split") : qsTr("Split up")
        // XIT reaches ±9.999 kHz: +2 there instead of +10.
        // Other…: any distance typed (roadmap 80), "up 1.34".
        options: Engine.splitActive ? [qsTr("Off")]
               : Engine.splitMethod === "xit" ? ["+1 kHz", "+2 kHz", "+5 kHz", qsTr("Other…")]
               : ["+1 kHz", "+5 kHz", "+10 kHz", qsTr("Other…")]
        y: info.height + 4
        onPicked: (name) => {
            if (Engine.splitActive) Engine.toggleSplit()
            else if (name === qsTr("Other…")) splitEditor.ask(qsTr("Split up"), 0)
            else Engine.toggleSplitUp(parseInt(name.replace("+", "")))
        }
    }
    OffsetEditor {
        id: splitEditor
        objectName: "splitOffsetEditor"
        showReset: false
        quick: [-1000, 1000, 2000, 3000, 5000]
        // XIT reaches ±9.999 kHz; a second slice anywhere near.
        limitHz: Engine.splitMethod === "xit" ? 9999 : 100000
        onApplied: (hz) => { if (hz !== 0) Engine.toggleSplitUpHz(hz) }
    }
    ChooserPopup {
        id: rxChooser
        objectName: "rxAntennaChooser"
        title: qsTr("RX antenna")
        options: Engine.rxAntennas
        label: (port) => Names.antennaFull(port, Engine.antennaNames)
        current: Engine.rxAntenna
        y: info.height + 4
        onPicked: (name) => Engine.rxAntenna = name
    }
    ChooserPopup {
        id: txChooser
        objectName: "txAntennaChooser"
        title: qsTr("TX antenna")
        options: Engine.txAntennas
        label: (port) => Names.antennaFull(port, Engine.antennaNames)
        current: Engine.txAntenna
        y: info.height + 4
        onPicked: (name) => Engine.txAntenna = name
    }
    // Volume: every slice's AF gain, mute and pan, from the speaker.
    Popup {
        id: volumePopup
        objectName: "volumePopup"
        modal: true
        dim: false
        y: info.height + 4
        // From the window, not the panel's parent: in the wrapped phone
        // header each group of the panel is a piece of its own, a few
        // icons wide (beta 45 squeezed the sliders and Mute into it).
        width: Math.min(420, Theme.windowWidth - 2 * Theme.spacing)
        margins: Theme.spacing
        // Above the window's unsafe bottom (Android's navigation bar or a
        // OnePlus taskbar; the home indicator), as the pages keep: a tall
        // panel scrolls instead of going under it.
        bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        // Every slice's audio, as the desktop's RX applet: AF gain, mute
        // and pan (left-right), the active slice marked.
        contentItem: PanelContent {
            title: qsTr("Volume")
            panel: volumePopup
            rowSpacing: Theme.spacing / 2
            // The rows follow the slice ids only: a status echo (each volume
            // change sends one) must not rebuild the rows mid-drag, or the
            // slider loses the finger and jumps to the echoed value.
            QtObject {
                id: sliceAudioIds
                property var ids: []
                function refresh() {
                    const now = Engine.slices.map(s => s.id)
                    if (JSON.stringify(now) !== JSON.stringify(ids)) {
                        ids = now
                    }
                }
                Component.onCompleted: refresh()
            }
            Connections {
                target: Engine
                function onSlicesChanged() { sliceAudioIds.refresh() }
            }
            TextMetrics {
                id: txBadgeWidth
                text: "W TX"
                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                font.bold: true
            }
            Repeater {
                model: sliceAudioIds.ids
                delegate: ColumnLayout {
                    id: sliceAudio
                    required property var modelData
                    readonly property int sliceId: modelData
                    readonly property var info: Engine.slices.find(s => s.id === sliceAudio.sliceId) || ({})
                    Layout.fillWidth: true
                    spacing: 0
                    RowLayout {
                        Layout.fillWidth: true
                        // One width for "A" and "C TX", so the rows' − / +
                        // line up.
                        Rectangle {
                            implicitWidth: Math.max(sliceLetter.implicitWidth, txBadgeWidth.width) + 10
                            implicitHeight: sliceLetter.implicitHeight + 4
                            radius: 4
                            color: sliceAudio.info.active ? Theme.sliceTag : Theme.surfaceRaised
                            Text {
                                id: sliceLetter
                                anchors.centerIn: parent
                                text: sliceAudio.info.letter + (sliceAudio.info.tx ? " TX" : "")
                                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                                font.bold: true
                                color: "#ffffff"
                            }
                        }
                        // − / + for the last step (Larry Averbeck).
                        FineSlider {
                            id: gainSlider
                            accessibleName: qsTr("Volume, slice %1").arg(sliceAudio.info.letter)
                            Layout.fillWidth: true
                            from: 0; to: 100
                            value: sliceAudio.info.gain || 0
                            onMoved: (v) => Engine.setSliceAudio(sliceAudio.sliceId, "gain", v)
                        }
                        Label {
                            text: Math.round(gainSlider.shown)
                            color: Theme.textDim
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                            Layout.preferredWidth: 28
                            horizontalAlignment: Text.AlignRight
                        }
                        AppButton {
                            text: sliceAudio.info.mute ? qsTr("Unmute") : qsTr("Mute")
                            checked: sliceAudio.info.mute
                            Layout.preferredHeight: Theme.touchTarget
                            onClicked: Engine.setSliceAudio(sliceAudio.sliceId, "mute",
                                                            sliceAudio.info.mute ? 0 : 1)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "L"; color: Theme.textDim; font.pixelSize: Math.round(Theme.buttonFont * 0.75) }
                        // − / + as the volume's (the user): one step left or
                        // right, held to keep going.
                        RepeatButton {
                            id: panLeft
                            text: "−"
                            Accessible.name: qsTr("Pan one step left")
                            Layout.preferredWidth: Theme.touchTarget
                            Layout.preferredHeight: Theme.touchTarget
                            onStepped: {
                                const v = Math.max(0, Math.round(panSlider.value) - 1)
                                panSlider.value = v
                                Engine.setSliceAudio(sliceAudio.sliceId, "pan", v)
                            }
                        }
                        AppSlider {
                            id: panSlider
                            Accessible.name: qsTr("Pan, slice %1").arg(sliceAudio.info.letter)
                            Accessible.onIncreaseAction: { increase(); moved() }
                            Accessible.onDecreaseAction: { decrease(); moved() }
                            Layout.fillWidth: true
                            from: 0; to: 100; stepSize: 1
                            focusPolicy: Qt.NoFocus
                            // Within 3 of the middle it snaps to centre, so
                            // centre is easy to find by feel.
                            onMoved: {
                                if (Math.abs(value - 50) <= 3 && value !== 50) {
                                    value = 50
                                }
                                Engine.setSliceAudio(sliceAudio.sliceId, "pan", value)
                            }
                            // Double-tap centres.
                            TapHandler {
                                onDoubleTapped: Engine.setSliceAudio(sliceAudio.sliceId, "pan", 50)
                            }
                            Binding on value {
                                when: !panSlider.pressed && !panLeft.pressed && !panRight.pressed
                                value: sliceAudio.info.pan
                                restoreMode: Binding.RestoreNone
                            }
                            // Centre mark, above and below the track.
                            Rectangle {
                                x: panSlider.leftPadding + panSlider.availableWidth / 2 - width / 2
                                y: panSlider.topPadding + panSlider.availableHeight / 2 - height / 2
                                width: 2
                                height: Math.round(panSlider.availableHeight * 0.9)
                                color: Math.round(panSlider.value) === 50 ? Theme.accent : Theme.textDim
                                z: -1
                            }
                        }
                        RepeatButton {
                            id: panRight
                            text: "+"
                            Accessible.name: qsTr("Pan one step right")
                            Layout.preferredWidth: Theme.touchTarget
                            Layout.preferredHeight: Theme.touchTarget
                            onStepped: {
                                const v = Math.min(100, Math.round(panSlider.value) + 1)
                                panSlider.value = v
                                Engine.setSliceAudio(sliceAudio.sliceId, "pan", v)
                            }
                        }
                        Label { text: "R"; color: Theme.textDim; font.pixelSize: Math.round(Theme.buttonFont * 0.75) }
                        // The balance as read: C at centre, else L/R and how far.
                        Label {
                            readonly property int v: Math.round(panSlider.value)
                            text: v === 50 ? qsTr("C") : (v < 50 ? qsTr("L %1").arg(50 - v) : qsTr("R %1").arg(v - 50))
                            color: v === 50 ? Theme.accent : Theme.text
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: Math.round(Theme.buttonFont * 2.6)
                        }
                    }
                }
            }
            // Roadmap 341 (Ian Gilchrist VK1HF): a sleep timer that
            // disconnects from the radio when its time is up.
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.spacing / 2
                spacing: 4
                Label {
                    text: Engine.sleepLeft > 0 ? qsTr("Sleep %1 min").arg(Engine.sleepLeft) : qsTr("Sleep")
                    color: Engine.sleepLeft > 0 ? Theme.accent : Theme.textDim
                    font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                    Layout.fillWidth: true
                }
                Repeater {
                    model: [0, 15, 30, 60, 90]
                    delegate: AppButton {
                        required property int modelData
                        objectName: "sleep" + modelData
                        text: modelData === 0 ? qsTr("Off") : modelData
                        Accessible.name: modelData === 0 ? qsTr("Sleep timer off") : qsTr("Disconnect in %1 minutes").arg(modelData)
                        checked: modelData === 0 ? Engine.sleepLeft === 0 : sleepPick.chosen === modelData && Engine.sleepLeft > 0
                        focusPolicy: Qt.NoFocus
                        Layout.preferredWidth: Math.round(Theme.buttonFont * 2.8)
                        onClicked: {
                            sleepPick.chosen = modelData
                            Engine.setSleepTimer(modelData)
                        }
                    }
                }
                QtObject { id: sleepPick; property int chosen: 0 }
            }
        }
    }
    AgcChooser {
        id: agcChooser
        y: info.height + 4
    }

    // Roadmap 399 (the user, 2026-12-15: "eikö alarivistä voi siirtää
    // jotain yläriville kun siellä on tyhjää"): the radio's quick record and
    // playback (SmartSDR's REC / PLAY) sit at the flags row's end while it
    // has room for them, and in the controls row (after the lock, as before
    // build 255) when the flags fill it: CW's APF and QSK, the SmartSDR+
    // filters on, a narrow phone. A page that shows the flags row in a
    // panel of its own gives its width as flagsRoom (and the same answer to
    // its controls row's panel; the tablet's panel beside the frequency its
    // room there); a panel with both rows and no room given (the tablet's
    // probes, an own layout's block) puts them where its wider row grows
    // least, so a probe never measures it narrower than it is; both rows
    // side by side on one line (singleLine), up.
    property real flagsRoom: -1
    // A phone's controls row with record and play down and the amplifier's
    // and tuner's marks too (a full flags row, a 343 pt phone at 115 %
    // text): the lock's, record's and play's slots only as wide as their
    // icons, so TUNE, ATU and MEM stay whole.
    property bool compactWhenCrowded: false
    // The same without the marks where the page's room for the row (controlsRoom)
    // is less than it takes: a 320 pt screen in a voice mode, where VOX, ATU
    // and MEM together ran over the edge and widened the whole page.
    property real controlsRoom: -1
    // Counted with the wide slots whatever they are now, so it never swings.
    readonly property real looseControlsW: identityRow.implicitWidth + controlsStart.implicitWidth + 3 * secondRow.spacing
                                           + Math.max(iconW, lockIcon.width + 12) + 2 * Math.max(iconW, recIconW + 12)
    // And with the slots only as wide as their icons: what the row cannot go under.
    readonly property real tightControlsW: identityRow.implicitWidth + controlsStart.implicitWidth + 3 * secondRow.spacing
                                           + lockIcon.width + 6 + 2 * (recIconW + 6)
                                           + (devicesSlot.visible ? devicesSlot.implicitWidth + secondRow.spacing : 0)
    readonly property bool compactIcons: compactWhenCrowded && !recPlayUp
        && (devicesSlot.visible || (controlsRoom >= 0 && looseControlsW > controlsRoom))
    readonly property real slotMin: compactIcons ? 0 : iconW
    readonly property int slotPad: compactIcons ? 6 : 12
    // The pair's width from its slots, not recPair.implicitWidth: in a
    // hidden row (the controls row of a panel showing only the flags) its
    // items count as hidden and the Row as 0 wide, and the choice swung up
    // and down each turn (classic-check, 667 x 375 DIGU).
    readonly property real recIconW: Math.round(info.fontPx * 0.9)
    readonly property real recPairW: 2 * (info.singleLine ? Math.max(info.slotMin, recIconW + info.slotPad) : recIconW + 16)
    readonly property real mainBaseW: (info.showStep ? stepHitItem.implicitWidth : 0)
                                      + (info.showCore ? coreGroup.implicitWidth : 0)
                                      + (info.showOptions ? optionsRow.implicitWidth : 0)
    readonly property real secondBaseW: (info.showIdentity ? identityRow.implicitWidth : 0)
                                        + (info.showControls ? controlsStart.implicitWidth + lockItem.implicitWidth : 0)
                                        + (devicesSlot.visible ? devicesSlot.implicitWidth : 0)
                                        + (tuneSlot.visible ? tuneSlot.implicitWidth : 0)
    // The panel showing the flags row, for a panel showing only the
    // controls row (the phone's): it follows that one's choice.
    property var recPlayFrom: null
    readonly property bool recPlayUp: recPlayFrom ? recPlayFrom.recPlayUp : recPlayPlaced
    // The panel's whole width with them up (what a layout gives it room
    // for), from where they are now: the rows' own sums missed the grid's
    // spacing and cut the phone on its side by 11 px (classic-check).
    // recPlayMargin: where the room is a layout's width that a wider flags
    // row narrows (the phone on its side: 323 px with them down, 305 with
    // them up, so they swung up and down every turn), down they go up only
    // with that share of their width to spare.
    property real recPlayMargin: 0
    readonly property real widthUp: recPlayUp ? info.implicitWidth : info.implicitWidth + recPairW * (1 + recPlayMargin)
    readonly property bool recPlayWanted: (info.showOptions && info.showControls)
                                          ? (info.singleLine ? true
                                             : flagsRoom >= 0 ? widthUp <= flagsRoom
                                             : Math.max(mainBaseW + recPairW, secondBaseW) <= Math.max(mainBaseW, secondBaseW + recPairW))
                                          // The flags row alone: only where a page pairs it with a
                                          // controls row (the phone's); an own layout's SPLIT and DSP
                                          // block leaves them to its Slice and icons block.
                                          : info.showOptions ? (flagsRoom >= 0 && widthUp <= flagsRoom)
                                          : false
    // Settled after the layout pass, not inside it: the room is a layout's
    // width, and moving the pair changes the rows' widths (bound directly,
    // a full flags row with the amplifier's and tuner's marks below sent
    // the phone's layout round in a loop).
    // A timer of each panel's own, not Qt.callLater: that runs a function
    // once however many callers asked for it in the same turn, and the
    // panels share the method, so with several panels changing at once
    // (the tablet's probes, a window resized) only one settled and the
    // phone on its side kept them up with no room (classic-check, 667 x 375).
    property bool recPlayPlaced: true
    onRecPlayWantedChanged: recPlaySettle.restart()
    Component.onCompleted: placeRecPlay()
    function placeRecPlay() {
        if (recPlayPlaced !== recPlayWanted)
            recPlayPlaced = recPlayWanted
    }
    Timer {
        id: recPlaySettle
        interval: 0
        onTriggered: info.placeRecPlay()
    }
    // A dot that records the slice's receive audio (red while it does), and
    // a triangle that plays it back (lit once there is a recording); played
    // while transmitting, it goes on the air.
    Row {
        id: recPair
        parent: info.recPlayUp ? recRowUp : recRowDown
        spacing: 0
        Item {
            id: recHit
            objectName: "recordHit"
            Accessible.ignored: info.measureOnly
            implicitWidth: info.singleLine ? Math.max(info.slotMin, recIcon.width + info.slotPad) : recIcon.width + 16
            implicitHeight: info.rowH
            Accessible.role: Accessible.Button
            Accessible.name: Engine.recordOn ? qsTr("Stop recording") : qsTr("Record")
            Accessible.onPressAction: Engine.toggleRecord()
            Canvas {
                id: recIcon
                anchors.centerIn: parent
                width: Math.round(info.fontPx * 0.9)
                height: width
                property bool on: Engine.recordOn
                property color col: on ? Theme.transmit : info.rxColor
                onColChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const lw = Math.max(1.5, width * 0.13)
                    ctx.beginPath()
                    ctx.arc(width / 2, height / 2, width / 2 - lw / 2, 0, Math.PI * 2)
                    if (on) {
                        ctx.fillStyle = col
                        ctx.fill()
                    } else {
                        ctx.strokeStyle = col
                        ctx.lineWidth = lw
                        ctx.stroke()
                    }
                }
                SequentialAnimation on opacity {
                    running: recIcon.on
                    loops: Animation.Infinite
                    onRunningChanged: if (!running) recIcon.opacity = 1
                    NumberAnimation { to: 0.35; duration: 600 }
                    NumberAnimation { to: 1; duration: 600 }
                }
            }
            // Roadmap 509 (Ranjith Unnikrishnan; the user's B, 2026-12-23): a
            // hold opens the receive recordings kept on this device.
            MouseArea {
                anchors.fill: parent
                onClicked: Engine.toggleRecord()
                onPressAndHold: rxRecList.open()
            }
            Popup {
                id: rxRecList
                objectName: "rxRecList"
                parent: Overlay.overlay
                width: Math.min(440, Theme.windowWidth - 2 * Theme.spacing)
                height: Math.min(recCol.implicitHeight + 2 * padding, Overlay.overlay.height - 16)
                modal: true
                padding: Theme.spacing
                onAboutToShow: {
                    const p = recHit.mapToItem(Overlay.overlay, recHit.width / 2, recHit.height)
                    x = Math.max(8, Math.min(Overlay.overlay.width - width - 8, p.x - width / 2))
                    y = Math.max(8, Math.min(p.y + 4, Overlay.overlay.height - height - 8))
                }
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
                contentItem: Flickable {
                    contentHeight: recCol.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ColumnLayout {
                        id: recCol
                        width: parent.width
                        spacing: Theme.spacing / 2
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("Recordings"); color: Theme.text; font.pixelSize: Theme.px(18); font.bold: true; Layout.fillWidth: true }
                            AppButton { text: qsTr("Close"); focusPolicy: Qt.NoFocus; onClicked: rxRecList.close() }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: qsTr("Keep a copy here"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true }
                            AppButton {
                                objectName: "rxRecKeepOff"
                                text: qsTr("Off")
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Keep a copy here")).arg(text)
                                checked: !Engine.rxRecKeepCopy
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.rxRecKeepCopy = false
                            }
                            AppButton {
                                objectName: "rxRecKeepOn"
                                text: qsTr("On")
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Keep a copy here")).arg(text)
                                checked: Engine.rxRecKeepCopy
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.rxRecKeepCopy = true
                            }
                        }
                        Repeater {
                            model: Engine.rxRecordings
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4
                                AppButton {
                                    objectName: "rxRecPlay_" + modelData.id
                                    text: Engine.rxRecPlaying === modelData.id ? "\u25A0" : "\u25B6"
                                    Accessible.name: (Engine.rxRecPlaying === modelData.id ? qsTr("Stop %1") : qsTr("Play %1")).arg(modelData.name)
                                    implicitHeight: Theme.touchTarget
                                    Layout.preferredWidth: Theme.touchTarget
                                    focusPolicy: Qt.NoFocus
                                    onClicked: Engine.rxRecPlay(modelData.id)
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Label { text: modelData.name; color: Theme.text; font.pixelSize: Theme.px(15); elide: Text.ElideRight; Layout.fillWidth: true }
                                    Label { text: modelData.date + " · " + qsTr("%1 s").arg(modelData.seconds); color: Theme.textDim; font.pixelSize: Theme.px(12) }
                                }
                                AppButton {
                                    objectName: "rxRecSend_" + modelData.id
                                    text: qsTr("Send")
                                    Accessible.name: qsTr("Send %1 (WAV)").arg(modelData.name)
                                    implicitHeight: Theme.touchTarget
                                    focusPolicy: Qt.NoFocus
                                    onClicked: Engine.rxRecShare(modelData.id)
                                }
                                AppButton {
                                    objectName: "rxRecDelete_" + modelData.id
                                    text: "\u2715"
                                    Accessible.name: qsTr("Delete %1").arg(modelData.name)
                                    implicitHeight: Theme.touchTarget
                                    Layout.preferredWidth: Theme.touchTarget
                                    focusPolicy: Qt.NoFocus
                                    onClicked: Engine.rxRecDelete(modelData.id)
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: (Engine.rxRecordings.length === 0 ? qsTr("Nothing kept yet.") + " " : "")
                                  + qsTr("The dot records what you hear in the radio, as before (▶ beside it plays it there, TX Playback sends it). With On, each recording is kept here too: ▶ plays it on this device, Send shares it as a WAV file (WhatsApp, mail), ✕ deletes it.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(12)
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
        Item {
            objectName: "playHit"
            Accessible.ignored: info.measureOnly
            implicitWidth: info.singleLine ? Math.max(info.slotMin, playIcon.width + info.slotPad) : playIcon.width + 16
            implicitHeight: info.rowH
            Accessible.role: Accessible.Button
            Accessible.name: Engine.playOn ? qsTr("Stop playback") : qsTr("Play the recording")
            Accessible.onPressAction: Engine.togglePlay()
            Canvas {
                id: playIcon
                anchors.centerIn: parent
                width: Math.round(info.fontPx * 0.9)
                height: width
                property bool on: Engine.playOn
                property color col: on ? Theme.accent : Engine.playAvailable ? info.rxColor : info.dim
                onColChanged: requestPaint()
                onOnChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const lw = Math.max(1.5, width * 0.13)
                    ctx.beginPath()
                    ctx.moveTo(lw, lw)
                    ctx.lineTo(width - lw / 2, height / 2)
                    ctx.lineTo(lw, height - lw)
                    ctx.closePath()
                    ctx.lineJoin = "round"
                    if (on) {
                        ctx.fillStyle = col
                        ctx.fill()
                    } else {
                        ctx.strokeStyle = col
                        ctx.lineWidth = lw
                        ctx.stroke()
                    }
                }
            }
            // Roadmap 454: a hold opens AetherSDR's PLAY menu, "TX Playback":
            // the radio's recording on the air, keyed for it and unkeyed at
            // its end (a tap on PLAY or the entry again stops it).
            MouseArea {
                anchors.fill: parent
                onClicked: Engine.togglePlay()
                onPressAndHold: txPlaybackMenu.popup(parent, 0, parent.height)
            }
            AppMenu {
                id: txPlaybackMenu
                MenuItem {
                    objectName: "txPlayback"
                    text: qsTr("TX Playback")
                    checkable: true
                    checked: Engine.txPlaybackOn
                    enabled: Engine.playAvailable || Engine.txPlaybackOn
                    Accessible.name: Engine.txPlaybackOn ? qsTr("Stop TX Playback") : qsTr("TX Playback: transmit the recording")
                    onTriggered: Engine.toggleTxPlayback()
                }
            }
        }
    }
}
