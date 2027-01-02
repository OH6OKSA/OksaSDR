import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "CallsModes.js" as CallsModes

// Panadapter and waterfall of the active pan with the slice marker, filter
// passband and all tuning gestures (tap, drag, Pencil, pinch, wheel). Shared
// by the tablet and phone layouts.
Rectangle {
    id: panArea
    // Width of the right meter above (from the page): the RF GAIN label
    // matches it; 0 sizes the label to its text.
    property real rfLabelWidth: 0
    // Roadmap 417 / 449: the calls pad's box at the spectrum's top left
    // corner, across from RF GAIN, where the page's top leaves it no room
    // (the page says when). One place for the tablet and the phone, so the
    // rule cannot drift apart between them again.
    property bool callsFallback: false
    // The CW tuning indicator (roadmap 238) in the same corner, where the
    // page has no place for it either.
    property bool tuneFallback: false
    // The rotator has a block of its own in the layout: its label is not
    // needed on the display.
    property bool rotatorElsewhere: false
    // The live translation too (roadmap 585).
    property bool captionsElsewhere: false
    function openRotator() { rotatorPanel.open() }
    property real callsBoxWidth: 130
    property real callsBoxHeight: 40
    // Items over the display (from the page: the controls drawer). Qt passes
    // a drag inside a popup on to the drag handlers under it (taps it
    // blocks), so a sideways swipe in the open drawer tuned the radio (a
    // tester's report). The display and each drag area below leave the
    // covered part out of their area; the part still in view works as usual.
    property var covers: []
    function uncovered(item, point) {
        // The spot's held box too (issue 39): a swipe in it is not for the
        // display. A resting mouse's lets all through.
        const b = spotBox.background
        if (spotBox.held && b && b.visible && b.contains(item.mapToItem(b, point.x, point.y))) return false
        return clearOf(covers, item, point)
    }
    function clearOf(items, item, point) {
        for (const c of items) {
            if (c && c.visible && c.contains(item.mapToItem(c, point.x, point.y)))
                return false
        }
        return true
    }
    // An item's own rectangle less the covers, as its containmentMask.
    component CoverMask: QtObject {
        required property Item owner
        function contains(point: point): bool {
            return point.x >= 0 && point.y >= 0 && point.x < owner.width && point.y < owner.height
                   && panArea.uncovered(owner, point)
        }
    }
    containmentMask: CoverMask { owner: panArea }
    color: Theme.dark.surface
    radius: Theme.radius
    clip: true

    SpectrumItem {
        id: spectrum
        objectName: "panadapter"
        anchors.fill: parent
        engine: Engine
        // Roadmap 498: FTx periods on the waterfall's edge while it decodes.
        periodMs: eoStrip.wanted ? Math.round((Engine.digi.slotSeconds || 15) * 1000) : 0
        // Auto AGC-T's clear-spot check compares the S meter with it.
        onNoiseFloorDbmChanged: Engine.noteSpectrumFloor(noiseFloorDbm)
        // To a screen reader: what is shown (tuning by it is to come).
        Accessible.role: Accessible.Graphic
        Accessible.name: Engine.panBandwidthMhz > 0
                         ? qsTr("Spectrum and waterfall, %1 to %2 MHz")
                               .arg((Engine.panCenterMhz - Engine.panBandwidthMhz / 2).toFixed(3))
                               .arg((Engine.panCenterMhz + Engine.panBandwidthMhz / 2).toFixed(3))
                         : qsTr("Spectrum and waterfall")
        // The 3D surface needs height; the desktop gives it about half. It
        // stretches with its area, so it keeps iPad landscape's shape (height
        // 0.158 of the width) in every orientation and the waterfall takes
        // the rest; never lower than two touch targets (phones in portrait).
        // A split dragged at the divider (Engine.spectrumSplit) replaces it,
        // within limits that keep the band plan and the waterfall's buttons.
        readonly property real autoFraction: Engine.spectrum3DShown
            ? Math.min(0.5, (Math.max(width * 0.158, Theme.touchTarget * 2) + bandPlanHeight)
                            / Math.max(1, height))
            : 0.4
        readonly property real minFraction: Math.min(0.5, (bandPlanHeight + 40) / Math.max(1, height))
        readonly property real maxFraction: Math.max(minFraction, 1 - (Theme.touchTarget + 16) / Math.max(1, height))
        spectrumFraction: Math.max(minFraction, Math.min(maxFraction,
            Engine.spectrumSplit > 0 ? Engine.spectrumSplit / 100 : autoFraction))
    }

    // 3D stacked trace on the GPU in place of the trace (the waterfall stays
    // below), as the desktop's 3DSS. As there, its levels are automatic
    // whatever the 2D trace's mode: the floor (its zero) follows the noise,
    // 3D Floor dB under it, so the noise reads dark blue.
    Spectrum3DItem {
        id: surface3D
        objectName: "panadapter"
        readonly property real floor: spectrum.noiseFloorDbm - Engine.spectrum3DFloorDepth
        // Fixed height span, the spectrum's Range (the desktop's dynamic
        // range, 10-120 dB): ridges do not rescale as stations come and go.
        readonly property real span: Math.max(10, Math.min(120, Engine.traceRangeDb))
        // Rests while Big buttons covers the page (its knob view draws its
        // own 3D: one 3D view on the GPU at a time, roadmap 303).
        visible: Engine.spectrum3DShown && !Engine.bigButtons
        engine: Engine
        x: 0
        y: 0
        width: parent.width
        // Ends above the band plan strip, which stays visible under it.
        height: Math.round(parent.height * spectrum.spectrumFraction - spectrum.bandPlanHeight)
        floorDbm: floor
        rangeDb: span
        colorGain: Engine.spectrum3DGain
    }

    // The noise floor (roadmap 48): a dashed line at the engine's noise
    // estimate, its dBm at the right edge, over the 2D trace or at the 3D
    // surface's front row (the shader's height there: ((noise - the 3D zero)
    // / range)^zCurve of the front's ridge height). Two pixels, longer
    // dashes, fully opaque: one pixel at 0.9 all but vanished into the 2D
    // trace's own noise.
    Item {
        id: floorLine
        objectName: "noiseFloorMark"
        visible: Engine.noiseFloorLine && Engine.panBandwidthMhz > 0 && Engine.noiseFloorEstimateDbm > -999
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        readonly property real traceH: spectrum.height * spectrum.spectrumFraction
        readonly property real frac2D: (Engine.noiseFloorEstimateDbm - spectrum.traceBottomDbm)
                                       / Math.max(1, spectrum.traceTopDbm - spectrum.traceBottomDbm)
        readonly property real frac3D: Math.pow(Math.max(0, Math.min(1, (Engine.noiseFloorEstimateDbm - surface3D.floor)
                                                                        / Math.max(1, surface3D.span))), 0.70) * 0.46
        y: Engine.spectrum3DShown ? Math.round(surface3D.height * (1 - frac3D))
                             : Math.round(traceH * (1 - Math.max(0, Math.min(1, frac2D))))
        Row {
            y: -1
            spacing: 5
            Repeater {
                model: Math.ceil(floorLine.width / 13)
                Rectangle { width: 8; height: 2; color: "#f2c94c" }
            }
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.bottom: parent.top
            anchors.bottomMargin: 2
            width: floorLabel.implicitWidth + 8
            height: floorLabel.implicitHeight + 2
            radius: 3
            color: Qt.rgba(0, 0, 0, 0.55)
            Label {
                id: floorLabel
                anchors.centerIn: parent
                text: qsTr("noise %1 dBm").arg(Math.round(Engine.noiseFloorEstimateDbm))
                color: "#f2c94c"
                font.pixelSize: Theme.px(11)
            }
        }
    }

    // FT8 / FT4: the transmit tone's band in red, dragged (1 Hz, no steps)
    // or set by a tap to place the TX audio frequency by eye.
    Item {
        id: digiOverlay
        anchors.fill: parent
        visible: panArea.digiPick && Engine.panBandwidthMhz > 0
        readonly property real pxPerMhz: width / Math.max(1e-6, Engine.panBandwidthMhz)
        readonly property real hzSign: Engine.digi.sliceMode === "DIGL" ? -1 : 1
        function xForHz(hz) {
            const rf = Engine.digi.sliceMhz + hzSign * hz / 1e6
            return (rf - Engine.panCenterMhz) * pxPerMhz + width / 2
        }
        readonly property real markTop: Engine.spectrum3DShown ? height * spectrum.spectrumFraction : 0
        Rectangle {
            objectName: "digiTxMarker"
            readonly property real hzWidth: Engine.digiProtocol === "FT4" ? 90 : 50
            x: Math.min(digiOverlay.xForHz(Engine.digiTxHz), digiOverlay.xForHz(Engine.digiTxHz + hzWidth))
            width: Math.max(2, hzWidth / 1e6 * digiOverlay.pxPerMhz)
            y: digiOverlay.markTop
            height: digiOverlay.height - digiOverlay.markTop
            color: Qt.rgba(0.9, 0.28, 0.3, 0.45)
            border.color: "#ff5a5f"
            border.width: 2
            // A finger-wide grab around the band: drag it to any Hz.
            Item {
                id: txGrab
                objectName: "digiTxGrab"
                containmentMask: CoverMask { owner: txGrab }
                x: parent.width / 2 - width / 2
                width: Math.max(44, parent.width)
                height: parent.height
                DragHandler {
                    id: txDrag
                    target: null
                    xAxis.enabled: true
                    yAxis.enabled: false
                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                    property int startHz: 0
                    onActiveChanged: if (active) startHz = Engine.digiTxHz
                    onTranslationChanged: {
                        if (!active) return
                        const dHz = digiOverlay.hzSign * translation.x / digiOverlay.pxPerMhz * 1e6
                        Engine.digiTxHz = Math.round(startHz + dHz)
                    }
                }
            }
            // Beside the band, on the side with room (clear of the RF GAIN
            // badge at the right edge), on a solid ground so it reads over
            // the waterfall's colours.
            Rectangle {
                x: parent.x + parent.width + width + 90 > digiOverlay.width ? -width - 3 : parent.width + 3
                y: 58  // under the state banner
                width: txLabel.implicitWidth + 10
                height: txLabel.implicitHeight + 4
                radius: 4
                color: "#d7262d"
                border.color: "#ffffff"
                border.width: 1
                Label {
                    id: txLabel
                    anchors.centerIn: parent
                    text: qsTr("TX %1").arg(Engine.digiTxHz)
                    color: "#ffffff"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
        // Where the other station is heard (WSJT-X's green RX mark), always
        // shown: the station in or after the QSO, else our own TX frequency.
        Rectangle {
            objectName: "digiRxMarker"
            readonly property int rxHz: Engine.digi.rxHz || 0
            readonly property real hzWidth: Engine.digiProtocol === "FT4" ? 90 : 50
            visible: rxHz > 0
            x: Math.min(digiOverlay.xForHz(rxHz), digiOverlay.xForHz(rxHz + hzWidth))
            width: Math.max(2, hzWidth / 1e6 * digiOverlay.pxPerMhz)
            y: digiOverlay.markTop
            height: digiOverlay.height - digiOverlay.markTop
            color: Qt.rgba(0.2, 0.85, 0.35, 0.25)
            border.color: "#3ddc5a"
            border.width: 2
            Rectangle {
                x: parent.x + parent.width + width + 90 > digiOverlay.width ? -width - 3 : parent.width + 3
                y: 82
                width: rxLabel.implicitWidth + 10
                height: rxLabel.implicitHeight + 4
                radius: 4
                color: "#2fb84a"
                border.color: "#ffffff"
                border.width: 1
                Label {
                    id: rxLabel
                    anchors.centerIn: parent
                    text: qsTr("RX %1").arg(parent.parent.rxHz)
                    color: "#0b1a0e"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
    }

    // PSK31 / PSK63: where the decoder listens (AFC's frequency), a green
    // band as wide as the signal (twice the baud rate) with its audio
    // frequency; text goes out there too. A tap on a signal moves it.
    Item {
        id: pskOverlay
        anchors.fill: parent
        // Over the passband's edge lines, which covered its label.
        z: 1
        visible: Engine.pskActive && Engine.panBandwidthMhz > 0
        readonly property real pxPerMhz: width / Math.max(1e-6, Engine.panBandwidthMhz)
        readonly property real markTop: Engine.spectrum3DShown ? height * spectrum.spectrumFraction : 0
        Rectangle {
            objectName: "pskMarker"
            readonly property real hzWidth: 2 * (Engine.psk.baud || 31.25)
            readonly property real centreX: (Engine.psk.carrierMhz - Engine.panCenterMhz) * pskOverlay.pxPerMhz + pskOverlay.width / 2
            width: Math.max(3, hzWidth / 1e6 * pskOverlay.pxPerMhz)
            x: centreX - width / 2
            y: pskOverlay.markTop
            height: pskOverlay.height - pskOverlay.markTop
            color: Qt.rgba(0.2, 0.85, 0.35, 0.22)
            border.color: Engine.psk.locked ? "#3ddc5a" : "#2a8f3d"
            border.width: 2
            Rectangle {
                x: parent.x + parent.width + width + 90 > pskOverlay.width ? -width - 3 : parent.width + 3
                y: 58  // under the state banner
                width: pskLabel.implicitWidth + 10
                height: pskLabel.implicitHeight + 4
                radius: 4
                color: Engine.textTransmitting ? "#d7262d" : "#2fb84a"
                border.color: "#ffffff"
                border.width: 1
                Label {
                    id: pskLabel
                    anchors.centerIn: parent
                    text: qsTr("%1 %2").arg(Engine.psk.mode).arg(Math.round(Engine.psk.trackedHz))
                    color: Engine.textTransmitting ? "#ffffff" : "#0b1a0e"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
    }

    // Filter passband between the slice's filter edges (Hz offsets from the
    // carrier, so it sits on the correct side for USB/LSB and centred for
    // CW/AM): a fill over the spectrum and bright edge lines through the
    // waterfall, where a fill would vanish into the colours.
    Item {
        id: passband
        visible: Engine.panBandwidthMhz > 0 && Engine.filterHigh > Engine.filterLow && !panArea.hideSlices
        readonly property real pxPerMhz: parent.width / Engine.panBandwidthMhz
        x: (Engine.frequencyMhz + Engine.filterLow / 1e6 - Engine.panCenterMhz) * pxPerMhz
           + parent.width / 2
        width: Math.max(2, (Engine.filterHigh - Engine.filterLow) / 1e6 * pxPerMhz)
        height: parent.height

        // In 3D the surface itself darkens the passband in perspective (as
        // the desktop's slice shadow), so the flat fill and the edges over
        // the 3D view go; the edges stay through the waterfall.
        readonly property real edgeTop: Engine.spectrum3DShown ? panArea.height * spectrum.spectrumFraction : 0
        // The fill goes on the FT8 / FT4 slice (its red TX band shows the
        // place); the edges stay.
        Rectangle {
            visible: !Engine.spectrum3DShown && !(panArea.digiMode && Engine.digi.sliceActive)
            width: parent.width
            height: parent.height * spectrum.spectrumFraction
            color: Theme.passband
            opacity: 0.22
        }
        Rectangle {
            x: 0
            y: parent.edgeTop
            width: 1.5
            height: parent.height - y
            color: Theme.passband
            opacity: 0.9
        }
        Rectangle {
            x: parent.width - width
            y: parent.edgeTop
            width: 1.5
            height: parent.height - y
            color: Theme.passband
            opacity: 0.9
        }

        // Drag an edge to set the filter (10 Hz steps), as on the desktop; a
        // finger's width around each edge. Hidden when the passband is too
        // narrow to leave room for the tuning drag between them.
        component EdgeHandle: Item {
            id: edge
            property bool high: false
            readonly property bool active: edgeDrag.active
            visible: passband.width >= 60
            containmentMask: CoverMask { owner: edge }
            width: 28
            height: passband.height
            x: (high ? passband.width : 0) - width / 2
            z: 3
            property int startLow: 0
            property int startHigh: 0
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: passband.edgeTop
                width: edge.active ? 4 : 0
                height: parent.height - y
                color: Theme.passband
            }
            DragHandler {
                id: edgeDrag
                target: null
                xAxis.enabled: true
                yAxis.enabled: false
                // Kept from the display's own drag: Qt lets a handler with
                // properties of its own (that one's "tuning") take the finger
                // from a plain one, and the edge's drag tuned instead.
                grabPermissions: PointerHandler.CanTakeOverFromAnything
                onActiveChanged: {
                    if (active) {
                        edge.startLow = Engine.filterLow
                        edge.startHigh = Engine.filterHigh
                    }
                }
                onTranslationChanged: {
                    if (!active) return
                    const hz = Math.round(translation.x / passband.pxPerMhz * 1e6 / 10) * 10
                    if (edge.high) Engine.setFilterEdges(edge.startLow, edge.startHigh + hz)
                    else Engine.setFilterEdges(edge.startLow + hz, edge.startHigh)
                }
            }
        }
        EdgeHandle { objectName: "filterEdgeLow"; high: false }
        EdgeHandle { objectName: "filterEdgeHigh"; high: true }

        // Roadmap 603: where the passband is too narrow for its edges to be
        // taken hold of (a wide span, a phone, several panadapters in view),
        // a grip beside each edge sets it. A pixel is then hundreds of Hz, so
        // the edge moves slower than the finger, at most 50 Hz a pixel, and
        // the width is shown meanwhile.
        component EdgeGrip: Item {
            id: grip
            property bool high: false
            readonly property bool active: gripDrag.active
            visible: (passband.width < 60 || active) && Engine.connectionState === "connected"
                     && !(panArea.digiMode && Engine.digi.sliceActive)
            containmentMask: CoverMask { owner: grip }
            width: 34
            height: 56
            x: high ? passband.width : -width
            // In the spectrum's lower part, over the tag of the slice line.
            y: Math.max(0, panArea.height * spectrum.spectrumFraction - spectrum.bandPlanHeight - 24 - height)
            z: 6
            property int startLow: 0
            property int startHigh: 0
            Rectangle {
                x: grip.high ? 4 : parent.width - width - 4
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                height: 30
                radius: 4
                color: grip.active ? Theme.passband : Theme.dark.surfaceRaised
                opacity: 0.92
                border.width: 1
                border.color: Theme.passband
                Text {
                    anchors.centerIn: parent
                    text: grip.high ? "\u203a" : "\u2039"
                    color: grip.active ? Theme.dark.surface : Theme.passband
                    font.pixelSize: 18
                    font.bold: true
                }
            }
            Label {
                visible: grip.active
                anchors.bottom: parent.top
                anchors.bottomMargin: 6
                x: Math.max(4 - passband.x - grip.x,
                            Math.min(panArea.width - 4 - width - passband.x - grip.x, (parent.width - width) / 2))
                text: qsTr("%1 Hz (%2 to %3)").arg(Engine.filterHigh - Engine.filterLow).arg(Engine.filterLow).arg(Engine.filterHigh)
                color: Theme.dark.text
                font.pixelSize: 15
                font.bold: true
                padding: 5
                background: Rectangle { color: Theme.dark.surfaceRaised; radius: 4; border.color: Theme.passband }
            }
            // A tap here tunes nothing (overlayHit).
            DragHandler {
                id: gripDrag
                target: null
                yAxis.enabled: false
                grabPermissions: PointerHandler.CanTakeOverFromAnything
                onActiveChanged: {
                    if (active) {
                        grip.startLow = Engine.filterLow
                        grip.startHigh = Engine.filterHigh
                    }
                }
                onTranslationChanged: {
                    if (!active) return
                    const perPixel = Math.min(50, 1e6 / passband.pxPerMhz)
                    const hz = Math.round(translation.x * perPixel / 10) * 10
                    if (grip.high) Engine.setFilterEdges(grip.startLow, grip.startHigh + hz)
                    else Engine.setFilterEdges(grip.startLow + hz, grip.startHigh)
                }
            }
        }
        EdgeGrip { id: gripLow; objectName: "filterGripLow"; high: false }
        EdgeGrip { id: gripHigh; objectName: "filterGripHigh"; high: true }
    }

    // The other slices on this pan: dim markers with their letter; a tap
    // near one selects it.
    readonly property string activePanId: {
        const list = Engine.slices
        for (let i = 0; i < list.length; ++i) {
            if (list[i].active) return list[i].panId
        }
        return ""
    }
    // By the slice's id: a tuning step moves the markers instead of making
    // them again.
    Repeater {
        model: Engine.sliceIds
        delegate: Item {
            required property var modelData
            readonly property var sl: Engine.slices.find(s => s.id === modelData) || ({})
            visible: !sl.active && sl.panId === panArea.activePanId && Engine.panBandwidthMhz > 0
                     && !panArea.hideSlices
            x: (sl.frequency - Engine.panCenterMhz) / Engine.panBandwidthMhz * panArea.width
               + panArea.width / 2 - width / 2
            width: 36
            height: panArea.height
            z: 2
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 2
                y: Engine.spectrum3DShown ? panArea.height * spectrum.spectrumFraction : 0
                height: parent.height - y
                color: Theme.dark.textDim
                opacity: 0.8
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 4
                text: (sl.letter || "") + (sl.tx ? " TX" : "")
                color: Theme.dark.text
                font.pixelSize: 13
                font.bold: true
                background: Rectangle { color: Theme.dark.surfaceRaised; radius: 4; opacity: 0.9 }
                padding: 3
            }
            TapHandler { onTapped: Engine.chooseSlice(modelData) }
        }
    }

    // Tracking notch filters (TNF), as the desktop draws them: a band of the
    // notch's width through spectrum and waterfall (temporary yellow,
    // permanent green, dimmer while TNF is off) with a handle on top, deeper
    // notches a bigger one, outlined so it shows over the waterfall. A tap opens its settings; holding a finger on
    // the display opens a new one's settings there, added only by Add.
    // Drawn here only (nothing sent): that new notch until Add
    // (tnfPopup.create()), and for screenshots without a notch on the radio
    // a sample one (tnfPopup.preview()).
    property var previewTnfs: []
    readonly property var shownTnfs: Engine.tnfs.concat(previewTnfs)
    Repeater {
        // By number, so that a notch's item stays while its settings change: a
        // new list made new items, and a drag ended at its first step.
        model: Engine.panBandwidthMhz > 0 ? panArea.shownTnfs.length : 0
        delegate: Item {
            id: notch
            required property int index
            readonly property var modelData: panArea.shownTnfs[index]
                                             || ({ id: -1, freq: 0, width: 0, depth: 1, permanent: false })
            readonly property real pxPerMhz: panArea.width / Engine.panBandwidthMhz
            readonly property real cx: (modelData.freq - Engine.panCenterMhz) * pxPerMhz + panArea.width / 2
            readonly property real bandWidth: Math.max(3, modelData.width / 1e6 * pxPerMhz)
            readonly property color tint: modelData.permanent ? "#3fb950" : Theme.dark.warning
            readonly property real bandTop: Engine.spectrum3DShown ? panArea.height * spectrum.spectrumFraction : 0
            visible: cx + bandWidth / 2 >= 0 && cx - bandWidth / 2 <= panArea.width
            // A finger's width to tap, however narrow the notch.
            width: Math.max(bandWidth, 32)
            height: panArea.height
            x: cx - width / 2
            z: 2
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: notch.bandTop
                width: notch.bandWidth
                height: parent.height - y
                // The edges at full strength, so the band reads over a busy
                // waterfall; the fill stays light.
                color: Qt.alpha(notch.tint, Engine.tnfEnabled ? 0.22 : 0.06)
                border.color: Qt.alpha(notch.tint, Engine.tnfEnabled ? 1 : 0.6)
                border.width: Engine.tnfEnabled ? 2 : 1
            }
            // The handle: a triangle outlined in black so it stands out from
            // the waterfall's colours. On: filled with the notch's colour.
            // TNF off: hollow, the colour as its outline only.
            Canvas {
                anchors.horizontalCenter: parent.horizontalCenter
                y: notch.bandTop
                width: 26
                height: 18 + notch.modelData.depth * 4
                readonly property bool on: Engine.tnfEnabled
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const m = 2
                    ctx.beginPath()
                    ctx.moveTo(m, m)
                    ctx.lineTo(width - m, m)
                    ctx.lineTo(width / 2, height - m)
                    ctx.closePath()
                    ctx.lineJoin = "round"
                    ctx.lineWidth = 3
                    ctx.strokeStyle = "#000000"
                    ctx.stroke()
                    ctx.fillStyle = on ? notch.tint : "#0d1117"
                    ctx.fill()
                    if (!on) {
                        ctx.lineWidth = 2
                        ctx.strokeStyle = notch.tint
                        ctx.stroke()
                    }
                }
                onOnChanged: requestPaint()
                onHeightChanged: requestPaint()
                Connections {
                    target: notch
                    function onTintChanged() { parent.requestPaint() }
                }
            }
            TapHandler {
                enabled: notch.modelData.id >= 0
                onTapped: notch.edit()
            }
            function edit() {
                tnfPopup.creating = false
                tnfPopup.tnfId = notch.modelData.id
                tnfPopup.anchorX = notch.cx
                tnfPopup.open()
            }
            // A screen reader's double tap opens the notch as a tap on its
            // handle does (roadmap 233, issue 17).
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Notch at %1 MHz").arg(Number(notch.modelData.freq).toFixed(4))
            Accessible.onPressAction: if (notch.modelData.id >= 0) notch.edit()
            // Drag it along the spectrum (the handle's part; on the waterfall a
            // drag still moves the view), in 10 Hz steps.
            Item {
                id: notchGrab
                containmentMask: CoverMask { owner: notchGrab }
                width: parent.width
                height: panArea.height * spectrum.spectrumFraction
                property real startMhz: 0
                property int dragId: -1
                DragHandler {
                    target: null
                    xAxis.enabled: true
                    yAxis.enabled: false
                    enabled: notch.modelData.id >= 0
                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                    onActiveChanged: {
                        if (!active) return
                        parent.startMhz = notch.modelData.freq
                        parent.dragId = notch.modelData.id
                    }
                    onTranslationChanged: {
                        if (!active || notch.modelData.id !== parent.dragId) return
                        const hz = Math.round(translation.x / notch.pxPerMhz * 1e6 / 10) * 10
                        Engine.setTnf(notch.modelData.id, "freq", parent.startMhz + hz / 1e6)
                    }
                }
            }
        }
    }

    // Spots the radio holds (the DX cluster's and other programs'):
    // callsigns along the top of the spectrum at their frequency, in up to
    // four rows so they do not overlap (the rest wait for a zoom), clear of
    // the RF GAIN badge; a tap tunes to the spot. A needed DXCC (roadmap 555)
    // gets its place first: from left to right alone, a new spot on its left
    // took its place on a full band, and it came and went.
    readonly property var spotLayout: {
        const out = []
        const bw = Engine.panBandwidthMhz
        const list = Engine.spots
        if (!(bw > 0) || list.length === 0) return out
        const rows = Math.max(1, Math.min(4, Math.floor((panArea.height * spectrum.spectrumFraction - 30) / 24)))
        const taken = []
        for (let r = 0; r < rows; ++r) taken.push([])
        const items = []
        for (let i = 0; i < list.length; ++i) {
            const x = (list[i].freq - Engine.panCenterMhz) / bw * panArea.width + panArea.width / 2
            if (x >= 0 && x <= panArea.width)
                items.push({ spot: list[i], x: x, w: list[i].call.length * 7.5 + 12 })
        }
        // A full band leaves some out: needed DXCC first, then parks not
        // hunted yet (roadmap 569; parkFirst only while the app knows some
        // of the hunted ones), then a DXCC new on the band in this mode only
        // (issue 43), then the rest by frequency.
        const rank = s => s.need === 2 ? 4 : s.need === 1 ? 3 : s.parkFirst ? 2 : s.need === 3 ? 1 : 0
        items.sort((a, b) => rank(b.spot) - rank(a.spot)
                             || (b.spot.parkFirst ? 1 : 0) - (a.spot.parkFirst ? 1 : 0) || a.x - b.x)
        // The RF GAIN badge at the top right: rows it covers end before it.
        const badgeLeft = rotatorLabel.visible ? rotatorLabel.x - 3 : rfLabel.visible ? rfLabel.x - 3 : 1e9
        const badgeBottom = rfLabel.y + rfLabel.height
        for (let i = 0; i < items.length && out.length < 80; ++i) {
            const it = items[i]
            for (let r = 0; r < rows; ++r) {
                if (it.x + it.w / 2 > badgeLeft && 4 + r * 24 < badgeBottom) continue
                const left = it.x - it.w / 2
                const right = it.x + it.w / 2
                if (taken[r].every(t => left > t.right + 3 || right + 3 < t.left)) {
                    taken[r].push({ left: left, right: right })
                    out.push({ spot: it.spot, x: it.x, w: it.w, row: r })
                    break
                }
            }
        }
        return out
    }
    Repeater {
        model: panArea.spotLayout
        delegate: SpotTag {
            id: spotTag
            required property var modelData
            spot: modelData.spot
            objectName: "spot:" + modelData.spot.call
            x: modelData.x - modelData.w / 2
            y: 4 + modelData.row * 24
            width: modelData.w
            height: 20
            z: 2
            // The right button opens the box (spotRight), also on a Mac
            // (takesRightClick: RightClick.h, iOS).
            readonly property bool takesRightClick: true
            TapHandler { onTapped: Engine.tuneToSpot(spotTag.modelData.spot.index) }
            // A screen reader's double tap does the tap (roadmap 233, Justin
            // Mann's issue 17: a spot could be tuned only by a touch on it).
            // It says the box's words on the log and the park without a hold.
            Accessible.role: Accessible.Button
            Accessible.name: [qsTr("Spot %1, %2 MHz").arg(spotTag.modelData.spot.call).arg(Number(spotTag.modelData.spot.freq).toFixed(4))]
                             .concat(spotBox.wordsOf(spotTag.modelData.spot)).join(", ")
            Accessible.onPressAction: Engine.tuneToSpot(spotTag.modelData.spot.index)
        }
    }

    // ---- Issue 39: what a spot is, in words ----
    // A hold (panTap), the right button or a resting mouse opens the box. All
    // three are the display's, not the tag's: the tags are made anew as spots
    // come and the view moves, and a hold on one was lost with it.
    SpotBox { id: spotBox }
    // Another band, or the view moved off the spot (also from another program
    // or a knob): its box goes with it.
    Connections {
        target: Engine
        enabled: spotBox.visible
        function onPanGeometryChanged() { if (!panArea.spotInView(spotBox.spot)) spotBox.close() }
    }
    function spotInView(s) { return Math.abs(s.freq - Engine.panCenterMhz) <= Engine.panBandwidthMhz / 2 }
    // The finger that opened the box is still down: it drags nothing, also
    // when the box has closed under it, until it is lifted (or a new press).
    property bool spotHoldDown: false
    PointHandler { onActiveChanged: if (!active) panArea.spotHoldDown = false }
    // The spotLayout entry at a point of the display, null when none.
    function spotAt(x, y) {
        for (const t of spotLayout) {
            const top = 4 + t.row * 24
            if (Math.abs(x - t.x) <= t.w / 2 && y >= top && y <= top + 20) return t
        }
        return null
    }
    function showSpot(t, hold) {
        // The band changed during the hold.
        if (!spotInView(t.spot)) return
        if (hold) {
            console.info("spot box:", t.spot.call)
            Engine.haptic("step")
        }
        const p = panArea.mapToItem(Overlay.overlay, t.x - t.w / 2, 4 + t.row * 24)
        spotBox.show(t.spot, Qt.rect(p.x, p.y, t.w, 20), hold)
    }
    HoverHandler {
        id: spotHover
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        // The radio's number of the spot under the pointer, -1 none: the same
        // while the tags are made anew under a resting mouse.
        // (Not uncovered(): that asks the box, which opens and closes by this.)
        readonly property var at: hovered && !drag.active && panArea.clearOf(panArea.covers, panArea, point.position)
                                  ? panArea.spotAt(point.position.x, point.position.y) : null
        readonly property int index: at ? at.spot.index : -1
        onIndexChanged: {
            if (spotBox.visible && !spotBox.held) spotBox.close()
            if (index >= 0) spotRest.restart()
            else spotRest.stop()
        }
    }
    Timer {
        id: spotRest
        interval: 500
        onTriggered: if (spotHover.at && !spotBox.visible) panArea.showSpot(spotHover.at, false)
    }
    TapHandler {
        id: spotRight
        acceptedButtons: Qt.RightButton
        // A finger has no buttons: without this its every tap came here too.
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onTapped: (eventPoint) => {
            const t = panArea.spotAt(eventPoint.position.x, eventPoint.position.y)
            if (t) panArea.showSpot(t, true)
        }
    }

    // Latest decoded CW, or RTTY, along the top of the waterfall (just under
    // its frequency scale, which stays readable), where no layout's bottom
    // bar can cover it. Two lines that fill
    // as writing does: the top line first, then the bottom one; when that is
    // full, it moves up and a new bottom line starts. Lines break between
    // words (a word longer than the line is cut), as the text comes in, so
    // a line once written stays as it is; the monospace font's width gives
    // the line's length (the decoder's line breaks stacked a column of text
    // over the spectrum, eliding works on single lines only).
    Rectangle {
        id: decodeStrip
        // RTTY and PSK: shown whenever one is received (the RTTY mode, DIGL /
        // DIGU chosen for RTTY, or PSK), empty or not, decoding on or off, as
        // the way to its panel (a tap; with decoding off it was gone, and
        // with it the only way to turn decoding back on); CW once there is
        // text.
        // SSTV has no text: the waterfall keeps the room (roadmap 327).
        // JS8 (roadmap 468) has its own band activity on the Digi tab.
        readonly property bool rtty: Engine.textModeActive && Engine.textMode !== "SSTV" && Engine.textMode !== "JS8"
        readonly property string stream: rtty ? Engine.rttyStrip : Engine.cwStrip
        readonly property real streamStart: rtty ? Engine.rttyStripStart : Engine.cwStripStart
        onRttyChanged: cwLine.rewrap()
        visible: rtty || (Engine.cwDecoderEnabled && Engine.cwMode && Engine.cwDecodedText.length > 0)
        objectName: "decodeStrip"
        Accessible.role: rtty ? Accessible.Button : Accessible.StaticText
        Accessible.name: rtty ? qsTr("%1 text: %2").arg(Engine.textMode).arg(cwLine.text) : qsTr("CW text: %1").arg(cwLine.text)
        Accessible.onPressAction: if (rtty) rttyPanel.open()
        // Takes the tap (a TapHandler let it through to the display, which
        // tuned there too).
        MouseArea {
            anchors.fill: parent
            enabled: decodeStrip.rtty
            onClicked: rttyPanel.open()
        }
        // In a low panadapter (a phone in landscape) it would lie under the
        // zoom / Band and + Slice / + Pan buttons: then between them.
        // Roadmap 465 (the user's A): Text at top puts it at the spectrum's
        // top, left of RF GAIN; not in a panadapter that low (a phone on its
        // side), where it would cover the whole spectrum.
        readonly property real waterfallTop: parent.height * spectrum.spectrumFraction + spectrum.axisHeight
        readonly property bool atTop: !!Engine.rtty.textAtTop && !(!panArea.buttonsBelow && waterfallTop + height > zoomRow.y - 2)
        readonly property bool besideButtons: !atTop && !panArea.buttonsBelow && y + height > zoomRow.y - 2
        readonly property Item leftRow: Engine.displayButtonsRight ? addRow : zoomRow
        readonly property Item rightRow: Engine.displayButtonsRight ? zoomRow : addRow
        x: besideButtons ? leftRow.x + leftRow.width + 4 : 0
        width: (atTop && rfLabel.visible ? rfLabel.x - 6 : besideButtons ? rightRow.x - 4 : parent.width) - x
        y: atTop ? 6 : waterfallTop
        // Room for two lines from the first letter, so the bar keeps its height.
        height: 2 * cwFont.height + 8
        color: "#cc000000"
        z: 3
        clip: true
        TextMetrics {
            id: cwChar
            font: cwLine.font
            text: "M"
        }
        FontMetrics {
            id: cwFont
            font: cwLine.font
        }
        Label {
            id: cwLine
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: 4
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            readonly property int columns: Math.max(8, Math.floor(width / Math.max(1, cwChar.advanceWidth)))
            // The line above (full) and the line being written; seen is the
            // stream place up to which the strip has been read.
            property string upper: ""
            property string current: ""
            property real seen: 0
            // RTTY before its first letter: what it listens for, and that a
            // tap opens its panel.
            readonly property string idle: !decodeStrip.rtty ? ""
                : !Engine.rttyDecoderEnabled ? qsTr("%1 decoding is off. Tap for its settings.").arg(Engine.textMode)
                : upper.length === 0 && current.length === 0
                ? (Engine.pskActive
                   ? qsTr("%1: listening at %2 Hz. Tap a signal on the display; tap here for the settings.")
                         .arg(Engine.psk.mode).arg(Math.round(Engine.psk.trackedHz))
                   : qsTr("RTTY (%1): listening, mark %2 Hz, space %3 Hz. Tap for its settings.")
                         .arg(Engine.rtty.via).arg(Engine.rtty.markTone).arg(Engine.rtty.spaceTone))
                : ""
            text: idle.length > 0 ? idle : upper.length > 0 ? upper + "\n" + current : current
            function feed(chars) {
                for (const c of chars) {
                    if (c === " " && current.length === 0)
                        continue
                    current += c
                    if (current.length > columns) {
                        const cut = current.lastIndexOf(" ")
                        upper = cut > 0 ? current.slice(0, cut) : current.slice(0, columns)
                        current = cut > 0 ? current.slice(cut + 1) : current.slice(columns)
                    }
                }
            }
            // From scratch: the tail of the strip, from a word's start.
            function rewrap() {
                upper = ""
                current = ""
                const strip = decodeStrip.stream
                let tail = strip.slice(-3 * columns)
                if (tail.length < strip.length && tail.indexOf(" ") >= 0)
                    tail = tail.slice(tail.indexOf(" ") + 1)
                feed(tail)
                seen = decodeStrip.streamStart + strip.length
            }
            function follow() {
                const start = decodeStrip.streamStart
                const end = start + decodeStrip.stream.length
                // Cleared, or the away mark taken back: start over.
                if (end < seen || seen < start || decodeStrip.stream.length === 0) {
                    rewrap()
                    return
                }
                feed(decodeStrip.stream.slice(seen - start))
                seen = end
            }
            onColumnsChanged: rewrap()
            Component.onCompleted: rewrap()
            Connections {
                target: Engine
                function onCwDecoderChanged() { if (!decodeStrip.rtty) cwLine.follow() }
                function onRttyDecoderChanged() { if (decodeStrip.rtty) cwLine.follow() }
            }
            wrapMode: Text.NoWrap
            maximumLineCount: 2
            clip: true
            color: idle.length > 0 ? Theme.dark.textDim : "white"
            font.family: "monospace"
            font.pixelSize: 15
            verticalAlignment: Text.AlignTop
        }
    }

    // Slice marker: where the active slice sits inside the pan (in 3D through
    // the waterfall only; the surface draws its own cue in perspective). A
    // white dashed line with the frequency on top, apart from the filter's
    // solid yellow edges (an orange line beside them read as a third edge).
    Item {
        id: sliceMarker
        // Not in voice modes: the passband's edge is the carrier there (the
        // user: the line is not needed in phone); the frequency stays.
        readonly property bool voice: ["USB", "LSB", "AM", "SAM", "DSB", "FM", "NFM", "DFM"].indexOf(Engine.mode) >= 0
        readonly property bool placed: Engine.panBandwidthMhz > 0 && !panArea.hideSlices
        visible: placed && !voice
        z: 2
        readonly property real lineX: (Engine.frequencyMhz - Engine.panCenterMhz) / Engine.panBandwidthMhz * parent.width
                                      + parent.width / 2
        x: lineX - 1
        width: 2
        y: Engine.spectrum3DShown ? parent.height * spectrum.spectrumFraction : 0
        height: parent.height - y
        // Painted when its height changes, not as it moves.
        Canvas {
            id: dashes
            anchors.fill: parent
            onHeightChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = "#ffffff"
                for (let y = 0; y < height; y += 10) {
                    ctx.fillRect(0, y, width, Math.min(6, height - y))
                }
            }
        }
    }
    // The frequency beside the line, at the foot of the spectrum (clear of
    // the spots along its top), on the side away from the passband; in 3D at
    // the top of the waterfall.
    Label {
        id: sliceFlag
        visible: sliceMarker.placed && sliceMarker.lineX >= 0 && sliceMarker.lineX <= panArea.width
        z: 2
        readonly property bool passbandLeft: Engine.filterHigh <= 0
        x: Math.max(scaleStrip.width, Math.min(panArea.width - width,
               passbandLeft ? sliceMarker.lineX + 4 : sliceMarker.lineX - width - 4))
        y: Engine.spectrum3DShown ? sliceMarker.y + 20
                             : panArea.height * spectrum.spectrumFraction - spectrum.bandPlanHeight - height - 4
        text: Theme.shortMhz(Engine.frequencyMhz)
        color: "#ffffff"
        font.pixelSize: 12
        font.bold: true
        padding: 2
        leftPadding: 5
        rightPadding: 5
        background: Rectangle { color: "#0b1118"; opacity: 0.85; radius: 4; border.color: "#ffffff"; border.width: 1 }
    }

    // dBm scale on the left of the spectrum (the reference level control of
    // SmartSDR/AetherSDR): drag it up or down to move the trace. A drag
    // switches the trace to manual; Auto in the View tab gives it back. In 3D
    // it is the desktop's 3D dBm scale: floor to top, and a drag sets 3D Floor
    // (how far under the noise the zero sits, 0-24 dB) instead.
    Item {
        id: scaleStrip
        z: 4
        width: 40
        height: parent.height * spectrum.spectrumFraction
                - (Engine.spectrum3DShown ? spectrum.bandPlanHeight : 0)
        readonly property real topDbm: Engine.spectrum3DShown ? surface3D.floor + surface3D.span
                                                         : spectrum.traceTopDbm
        readonly property real bottomDbm: Engine.spectrum3DShown ? surface3D.floor : spectrum.traceBottomDbm
        readonly property real range: Math.max(1, topDbm - bottomDbm)
        // The smallest round step that keeps labels at least 18 px apart.
        readonly property int step: {
            for (const st of [10, 20, 30, 50, 100]) {
                if (st / range * height >= 18) return st
            }
            return 100
        }
        Rectangle { anchors.fill: parent; color: Theme.dark.surface; opacity: scaleDrag.pressed ? 0.85 : 0.55 }
        Repeater {
            // Bounded: a non-finite scale (no data yet) must never spin here.
            model: {
                const ticks = []
                const top = scaleStrip.topDbm
                const bottom = scaleStrip.bottomDbm
                if (!isFinite(top) || !isFinite(bottom) || top <= bottom) return ticks
                for (let d = Math.ceil(bottom / scaleStrip.step) * scaleStrip.step;
                     d <= top && ticks.length < 30; d += scaleStrip.step) ticks.push(d)
                return ticks
            }
            delegate: Label {
                required property int modelData
                // The scale's numbers one by one say nothing to a screen reader.
                Accessible.ignored: true
                x: 3
                y: (scaleStrip.topDbm - modelData) / scaleStrip.range * scaleStrip.height - height / 2
                visible: y > 0 && y < scaleStrip.height - height
                text: modelData
                color: Theme.dark.textDim
                font.pixelSize: 11
            }
        }
        MouseArea {
            id: scaleDrag
            anchors.fill: parent
            preventStealing: true
            property real startTop: 0
            property real startY: 0
            property real span: 90
            property int startDepth: 0
            onPressed: (mouse) => {
                startY = mouse.y
                if (Engine.spectrum3DShown) {
                    startDepth = Engine.spectrum3DFloorDepth
                    return
                }
                startTop = scaleStrip.topDbm
                span = scaleStrip.range
                if (Engine.traceAutoRange) {
                    Engine.traceRangeDb = Math.round(span)
                    Engine.traceRefDbm = Math.round(startTop)
                    Engine.traceAutoRange = false
                }
            }
            // The trace follows the finger: dragging down raises the top level.
            // In 3D the surface follows it: up lowers the floor (24 dB over the
            // strip's height, as the desktop) and the noise rises.
            onPositionChanged: (mouse) => {
                if (Engine.spectrum3DShown) {
                    Engine.spectrum3DFloorDepth = Math.round(startDepth + (startY - mouse.y) / height * 24)
                    return
                }
                Engine.traceRefDbm = Math.round(startTop + (mouse.y - startY) / height * span)
            }
        }
    }


    // Roadmap 499 (Pentti Pärnänen OH6PP): the SWR sweep's curves, yellow
    // the antenna alone, green with the ATU, the antenna's best point
    // marked; Clear on the TX tab takes them away.
    // Roadmap 518 (the user on the iPad: the spectrum's top is full of data,
    // the most in 3D): in a dark strip at the waterfall's foot, over its
    // oldest rows, a third of the waterfall high (76-120 px); on a phone
    // above the zoom / + Slice buttons that lie on the waterfall. A
    // panadapter too low for it (a phone on its side) keeps them over the
    // spectrum.
    Canvas {
        id: sweepCanvas
        objectName: "swrSweepCurves"
        readonly property var sw: Engine.swrSweep
        // The measured part's ends; the strip goes when none of it is in view
        // (another band, roadmap 604: an empty dark strip stayed there).
        readonly property var ends: {
            const f = (sw.ant || []).concat(sw.atu || []).map(p => p[0])
            return f.length > 0 ? [Math.min.apply(null, f), Math.max.apply(null, f)] : []
        }
        readonly property bool inView: ends.length === 2 && Engine.panBandwidthMhz > 0
                                       && ends[1] >= Engine.panCenterMhz - Engine.panBandwidthMhz / 2
                                       && ends[0] <= Engine.panCenterMhz + Engine.panBandwidthMhz / 2
        visible: !!sw.shown && inView
        readonly property real wfTop: parent.height * spectrum.spectrumFraction + spectrum.axisHeight
        readonly property real stripH: Math.round(Math.min(Theme.px(120), Math.max(Theme.px(76), (parent.height - wfTop) * 0.34)))
        readonly property real stripBottom: panArea.buttonsBelow ? parent.height : zoomRow.y - 4
        readonly property bool inStrip: stripBottom - wfTop >= stripH + 20
        x: 0
        y: inStrip ? stripBottom - stripH : 0
        width: parent.width
        height: inStrip ? stripH : parent.height * spectrum.spectrumFraction
        z: 4
        onVisibleChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onSwChanged: requestPaint()
        Connections {
            target: Engine
            function onFrequencyChanged() { sweepCanvas.requestPaint() }
            // Roadmap 515 (the user on the iPad, 2026-12-23): the display
            // dragged sideways or zoomed left the curves where they were.
            function onPanGeometryChanged() { sweepCanvas.requestPaint() }
        }
        function xOf(f) { return (f - Engine.panCenterMhz) / Math.max(1e-6, Engine.panBandwidthMhz) * width + width / 2 }
        // The scale's top: 3, or up to 5 for an antenna that reads more.
        readonly property real scaleTop: {
            let m = 3
            for (const p of (sw.ant || []).concat(sw.atu || [])) m = Math.max(m, p[1])
            return Math.min(5, Math.ceil(m))
        }
        // Over the spectrum: above the band plan strip at its foot.
        readonly property real foot: inStrip ? 6 : spectrum.bandPlanHeight + 10
        function yOf(s) { return height - foot - (Math.min(scaleTop, Math.max(1, s)) - 1) / (scaleTop - 1) * (height - foot - (inStrip ? 18 : 16)) }
        onInStripChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            if (!visible)
                return
            if (inStrip) {
                ctx.fillStyle = "rgba(0,0,0,0.62)"
                ctx.fillRect(0, 0, width, height)
                ctx.fillStyle = "rgba(255,255,255,0.35)"
                ctx.fillRect(0, 0, width, 1)
            }
            const ant = sw.ant || [], atu = sw.atu || []
            const lo = ends[0], hi = ends[1]
            ctx.lineWidth = 1
            ctx.font = Math.round(Theme.px(11)) + "px sans-serif"
            // The strip is low: SWR 2 and the top only.
            for (const s of (inStrip ? [2, scaleTop] : scaleTop > 3 ? [1.5, 2, 3, scaleTop] : [1.5, 2, 3])) {
                ctx.strokeStyle = "rgba(255,255,255,0.18)"
                ctx.beginPath(); ctx.moveTo(xOf(lo), yOf(s)); ctx.lineTo(xOf(hi), yOf(s)); ctx.stroke()
                ctx.fillStyle = "rgba(255,255,255,0.7)"
                ctx.fillText("SWR " + s, xOf(lo) + 4, yOf(s) - 3)
            }
            ctx.lineWidth = 2
            for (const c of [{ pts: ant, col: "#e3b341" }, { pts: atu, col: "#3fb950" }]) {
                if (c.pts.length < 2)
                    continue
                ctx.strokeStyle = c.col
                ctx.beginPath()
                c.pts.forEach((p, i) => { if (i === 0) ctx.moveTo(xOf(p[0]), yOf(p[1])); else ctx.lineTo(xOf(p[0]), yOf(p[1])) })
                ctx.stroke()
            }
            if (ant.length > 0) {
                let best = ant[0]
                for (const p of ant) if (p[1] < best[1]) best = p
                ctx.fillStyle = "#e3b341"
                ctx.beginPath(); ctx.arc(xOf(best[0]), yOf(best[1]), 4, 0, 2 * Math.PI); ctx.fill()
                // Roadmap 513: the resonance outside the band, toward its side.
                const edge = sw.edge || 0
                const mark = edge < 0 ? "  \u25C0 " + (sw.edgeMhz > 0 ? "\u2248" + sw.edgeMhz.toFixed(2) : qsTr("below the band"))
                           : edge > 0 ? "  \u25B6 " + (sw.edgeMhz > 0 ? "\u2248" + sw.edgeMhz.toFixed(2) : qsTr("above the band")) : ""
                const label = best[1].toFixed(2) + " @ " + best[0].toFixed(3) + mark
                const w = ctx.measureText(label).width
                const lx = xOf(best[0]) + 6 + w > width - 4 ? xOf(best[0]) - 6 - w : xOf(best[0]) + 6
                ctx.fillText(label, lx, yOf(best[1]) - 6)
            }
        }
    }
    // Roadmap 498 (Vesa Laulumaa OH6HPS; the user: "ehdottomasti tuo merkki
    // näkyviin", "koko sana mahtumaan"): while FT8 / FT4 decodes, a narrow
    // strip at the waterfall's left edge, each period a band of its own named
    // Even / Odd, its bounds from each waterfall row's own time; our own
    // transmit period (the CQ slot or the QSO's) with an amber edge and text.
    Item {
        id: eoStrip
        objectName: "eoStrip"
        readonly property bool wanted: Engine.digiRunning
        visible: wanted && spectrum.wfPeriods.length > 0
        readonly property real wfTop: parent.height * spectrum.spectrumFraction + spectrum.axisHeight
        x: 0
        y: wfTop
        width: Theme.px(38)
        height: parent.height - wfTop
        clip: true
        z: 5
        Repeater {
            model: spectrum.wfPeriods
            delegate: Rectangle {
                required property var modelData
                readonly property bool odd: modelData.odd
                readonly property bool ours: (odd ? "odd" : "even") === Engine.digi.parity
                // Rows start under the frequency scale, which covers the
                // waterfall's top axisHeight pixels.
                y: modelData.y - spectrum.axisHeight
                height: modelData.h
                width: eoStrip.width
                color: odd ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.35)
                Rectangle { visible: parent.ours; width: 3; height: parent.height; color: Theme.warning }
                Rectangle { width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.5) }
                Text {
                    visible: parent.height >= font.pixelSize + 2
                    anchors.centerIn: parent
                    text: parent.odd ? qsTr("Odd") : qsTr("Even")
                    color: parent.ours ? Theme.warning : "white"
                    font.pixelSize: Theme.px(11)
                    font.bold: parent.ours
                }
            }
        }
    }
    // Divider between the spectrum and the waterfall, as the desktop's: drag
    // it up or down to give either more room; a double tap goes back to the
    // automatic split. The new split applies when the finger lifts (resizing
    // restarts the waterfall's history); a line shows where it will be.
    Item {
        id: divider
        z: 6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: scaleStrip.width   // the dBm scale keeps its own drag
        height: Math.round(Theme.touchTarget * 0.5)
        y: Math.round(parent.height * spectrum.spectrumFraction - height / 2)
        // The grip sits off centre, clear of the slice and its passband.
        Rectangle {
            id: dividerGrip
            anchors.verticalCenter: parent.verticalCenter
            x: Math.round(parent.width * 0.75 - width / 2)
            width: 44
            height: 4
            radius: 2
            color: Theme.dark.text
            opacity: dividerDrag.pressed ? 0.9 : 0.4
        }
        MouseArea {
            id: dividerDrag
            anchors.fill: parent
            preventStealing: true
            cursorShape: Qt.SizeVerCursor
            property real grabOffset: 0
            property real target: -1   // fraction under the finger while dragging
            onPressed: (mouse) => {
                grabOffset = mouse.y - divider.height / 2
                target = spectrum.spectrumFraction
            }
            onPositionChanged: (mouse) => {
                const y = divider.mapToItem(panArea, 0, mouse.y - grabOffset).y
                target = Math.max(spectrum.minFraction, Math.min(spectrum.maxFraction, y / Math.max(1, panArea.height)))
            }
            onReleased: {
                if (target > 0 && Math.abs(target - spectrum.spectrumFraction) * panArea.height >= 4) {
                    Engine.spectrumSplit = Math.round(target * 100)
                }
                target = -1
            }
            onCanceled: target = -1
            onDoubleClicked: Engine.spectrumSplit = 0
        }
    }
    // Where the divider goes, while it is dragged.
    Rectangle {
        visible: dividerDrag.pressed && dividerDrag.target > 0
        z: 6
        anchors.left: parent.left
        anchors.right: parent.right
        height: 2
        y: Math.round(dividerDrag.target * parent.height) - 1
        color: Theme.dark.accent
    }

    // Zoom out / in, bottom left of the waterfall as in AetherSDR. Together
    // the size of one step button below (eight across the same width), each
    // half of it. View › Display buttons › Right (Larry Averbeck, a right
    // hand) mirrors the corners: this row at the right, B/S nearest the
    // middle and − + at the edge, + Slice / + Pan at the left.
    Row {
        id: zoomRow
        readonly property real stepWidth: (panArea.width - 7 * Theme.spacing / 2) / 8
        visible: !panArea.buttonsBelow
        z: 5
        // By x, not by swapping anchors at run time: a phone that switched
        // kept + Pan over the zoom buttons.
        x: Engine.displayButtonsRight ? parent.width - width - 6 : 6
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6
        spacing: 2
        layoutDirection: Engine.displayButtonsRight ? Qt.RightToLeft : Qt.LeftToRight
        Repeater {
            // Right to left the first is rightmost: + then −, read − +.
            model: Engine.displayButtonsRight
                   ? [{ label: "+", factor: 0.5 }, { label: "−", factor: 2.0 }]
                   : [{ label: "−", factor: 2.0 }, { label: "+", factor: 0.5 }]
            delegate: AppButton {
                required property var modelData
                text: modelData.label
                Accessible.name: modelData.factor > 1 ? qsTr("Zoom out") : qsTr("Zoom in")
                font.pixelSize: Math.round(Theme.buttonFont * 1.3)
                width: Math.max(32, zoomRow.stepWidth / 2 - 1)
                height: Theme.touchTarget
                padding: 0
                opacity: 0.85
                focusPolicy: Qt.NoFocus
                onClicked: Engine.zoom(modelData.factor)
            }
        }
        // Band zoom (the desktop's): the radio fits the pan to the whole
        // band; tap again to leave it. Where the page has no band row (very
        // low landscape) it opens the bands, with the band zoom there too.
        AppButton {
            id: bandButton
            objectName: "bandZoomButton"
            text: qsTr("Band")
            checked: !!Engine.panDisplay.bandZoom
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
            height: Theme.touchTarget
            leftPadding: 8
            rightPadding: 8
            opacity: 0.85
            onClicked: panArea.bandPicker ? bandChooser.open() : Engine.setPanDisplay("bandZoom", checked ? 0 : 1)
        }
        // B/S (bands / steps, Larry Averbeck's name; F/R before): the band row
        // and the step buttons, or hidden so the waterfall has their height;
        // Band then opens the bands. On a page that has those rows.
        // Hidden, it says so: an amber frame and ▲, as a tap hid them
        // unnoticed and they seemed gone (Michael Walker, in his car).
        AppButton {
            objectName: "tuneRowsButton"
            visible: panArea.tuneRowsToggle
            text: Engine.tuneRowsShown ? qsTr("B/S") : qsTr("B/S ▲")
            Accessible.name: qsTr("Band row and step buttons")
            Accessible.description: Engine.tuneRowsShown ? qsTr("Shown; tap to hide them") : qsTr("Hidden; tap to show them")
            checked: Engine.tuneRowsShown
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
            height: Theme.touchTarget
            leftPadding: 8
            rightPadding: 8
            opacity: 0.85
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.logUi("B/S pressed: the waterfall's button"); Engine.tuneRowsShown = !Engine.tuneRowsShown }
            Rectangle {
                anchors.fill: parent
                visible: !Engine.tuneRowsShown
                radius: Theme.radius
                color: "transparent"
                border.color: Theme.dark.warning
                border.width: 2
            }
        }
    }

    // Roadmap 585: what a station says in another language, as English text at
    // the waterfall's foot: over the buttons there on an upright phone, beside
    // them where there is room between them, alone where they are in a row of
    // their own. Never over the frequency scale: fewer rows in a low waterfall.
    // Nothing in a build without it, and nothing while it is off.
    Loader {
        id: captions
        readonly property var t: Engine.translation || null
        readonly property Item leftRow: Engine.displayButtonsRight ? addRow : zoomRow
        readonly property Item rightRow: Engine.displayButtonsRight ? zoomRow : addRow
        readonly property real between: rightRow.x - (leftRow.x + leftRow.width) - 8
        readonly property bool beside: !panArea.buttonsBelow && between >= 340
        readonly property real roomX: beside ? leftRow.x + leftRow.width + 4 : 0
        readonly property real roomWidth: beside ? between : panArea.width
        readonly property real ceiling: panArea.height * spectrum.spectrumFraction + spectrum.axisHeight + 2
        readonly property real foot: Math.min(beside || panArea.buttonsBelow ? panArea.height - 5 : zoomRow.y - 4,
                                              // The SWR sweep's strip keeps its place.
                                              sweepCanvas.visible && sweepCanvas.inStrip ? sweepCanvas.y - 4 : panArea.height)
        active: !!t && t.shown && !panArea.captionsElsewhere && !Engine.bigButtons && !panArea.hideSlices
        source: "CaptionBox.qml"
        z: 6
        width: Math.min(roomWidth, Theme.px(780))
        x: Math.round(roomX + (roomWidth - width) / 2)
        y: Math.round(foot - height)
        Binding { target: captions.item; when: captions.item !== null; property: "room"; value: captions.foot - captions.ceiling }
    }

    // Set by a page that leaves its band row out (no band could be picked
    // there before).
    property bool bandPicker: false
    // Set by a page whose band row and step buttons B/S hides.
    property bool tuneRowsToggle: false
    // The Maestro layout has its own arrow for the second panadapter
    // (roadmap 566).
    property bool maestroArrow: false
    // Set by a page that carries − + Band B/S and + Slice / + Pan in its own
    // row below (a phone in landscape with B/S off, Evgeny R0ACS): the
    // waterfall is then free its whole height.
    property bool buttonsBelow: false
    // The width of − and + (and the least of + Slice / + Pan), for that row.
    readonly property real cornerButtonWidth: Math.max(32, zoomRow.stepWidth / 2 - 1)
    function openBandChooser() { bandChooser.open() }
    Popup {
        id: bandChooser
        objectName: "bandChooser"
        modal: true
        dim: false
        x: 6
        y: Math.max(0, panArea.height - height - Theme.touchTarget - 16)
        margins: Theme.spacing
        // Above the window's unsafe bottom (Android's navigation bar or a
        // OnePlus taskbar; the home indicator), as the pages keep: a tall
        // panel scrolls instead of going under it.
        bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        padding: Theme.spacing
        background: Rectangle {
            color: Theme.surface
            border.color: Theme.surfaceRaised
            radius: Theme.radius
            RealPaint {}
        }
        // Whole band in the title row, beside Close (a tap outside closes it
        // too; Larry Averbeck).
        contentItem: PanelContent {
            title: qsTr("Band")
            panel: bandChooser
            rowSpacing: 4
            extras: AppButton {
                text: qsTr("Whole band")
                checked: !!Engine.panDisplay.bandZoom
                focusPolicy: Qt.NoFocus
                leftPadding: 12
                rightPadding: 12
                Layout.preferredHeight: Theme.touchTarget
                onClicked: {
                    Engine.setPanDisplay("bandZoom", checked ? 0 : 1)
                    bandChooser.close()
                }
            }
            GridLayout {
                columns: Math.min(8, Math.max(4, Math.floor((panArea.width - 40) / (Theme.buttonWidth + 4))))
                columnSpacing: 4
                rowSpacing: 4
                Repeater {
                    model: Engine.bands
                    delegate: AppButton {
                        required property string modelData
                        text: modelData
                        checked: Engine.activeBand === modelData
                        focusPolicy: Qt.NoFocus
                        Layout.preferredWidth: Theme.buttonWidth
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: {
                            Engine.selectBand(modelData)
                            bandChooser.close()
                        }
                    }
                }
            }
        }
    }

    // RF gain at the top right of the spectrum, under the right meter, as
    // the desktop shows the preamp/attenuator; tap for the AGC / AGC-T /
    // RF gain chooser (the same as the info panel's AGC).
    Rectangle {
        id: rfLabel
        objectName: "rfGainLabel"
        z: 5
        visible: Engine.connectionState === "connected"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 6
        // Under the meter, edge to edge with it.
        anchors.rightMargin: panArea.rfLabelWidth > 0 ? 0 : 6
        // Half the right meter above it (the page passes its width), but never
        // narrower than the text at its smallest size, 9 px (320 pt phones).
        width: panArea.rfLabelWidth > 0
               ? Math.max(rfText.implicitWidth * 9 / Theme.buttonFont + 12, panArea.rfLabelWidth * 0.5) : rfText.implicitWidth + 16
        height: Math.max(rfText.implicitHeight + 8, Math.round(Theme.touchTarget * 0.7))
        radius: 4
        color: rfArea.pressed ? Theme.dark.surfaceRaised : Theme.dark.surface
        opacity: 0.9
        Text {
            id: rfText
            anchors.centerIn: parent
            width: parent.width - 10
            horizontalAlignment: Text.AlignHCenter
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9
            text: qsTr("RF GAIN %1%2 dB").arg(Engine.rfGain > 0 ? "+" : "").arg(Engine.rfGain)
            color: Engine.rfGain > 0 ? "#3fb6ff" : Engine.rfGain < 0 ? Theme.dark.warning : Theme.dark.text
            font.pixelSize: Theme.buttonFont
            font.bold: true
        }
        MouseArea {
            id: rfArea
            anchors.fill: parent
            anchors.margins: -6
            onClicked: rfChooser.open()
        }
        AgcChooser {
            id: rfChooser
            objectName: "rfGainChooser"
            width: Math.min(420, panArea.width - 24)
            x: rfLabel.width - width
            y: rfLabel.height + 4
        }
    }
    // Roadmap 184: the antenna's heading left of RF GAIN, the rotator's panel
    // and the question after a tapped spot. Nothing without a rotator.
    RotatorLabel {
        id: rotatorLabel
        elsewhere: panArea.rotatorElsewhere
        anchors.top: rfLabel.top
        anchors.right: rfLabel.visible ? rfLabel.left : parent.right
        anchors.rightMargin: 4
        itemHeight: rfLabel.height
        z: rfLabel.z
        onOpened: rotatorPanel.open()
    }
    RotatorPanel { id: rotatorPanel }
    RotatorOffer {
        anchors.top: rfLabel.bottom
        anchors.topMargin: 6
        anchors.right: parent.right
        anchors.rightMargin: 6
        width: Math.min(parent.width - 12, Theme.px(520))
        // Over the bar that shares the room with the waterfall: on a phone
        // on its side it lies under these buttons.
        z: 9
    }

    // "+ Slice" / "+ Pan", bottom right of the waterfall, the size of the
    // zoom buttons (wider only where the label needs it, iPhone).
    Row {
        id: addRow
        z: 5
        x: Engine.displayButtonsRight ? 6 : parent.width - width - 6
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6
        spacing: 2
        layoutDirection: Engine.displayButtonsRight ? Qt.RightToLeft : Qt.LeftToRight
        readonly property real cellWidth: Math.max(32, zoomRow.stepWidth / 2 - 1)
        // The app shows one panadapter; any others still stream to the device
        // (bandwidth, packet loss) and hold the radio's panadapter slots.
        AppButton {
            visible: Engine.panCount > 1 && !panArea.maestroArrow
            text: qsTr("Close %1 other pans").arg(Engine.panCount - 1)
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
            leftPadding: 6
            rightPadding: 6
            height: Theme.touchTarget
            opacity: 0.85
            focusPolicy: Qt.NoFocus
            onClicked: Engine.closeOtherPanadapters()
        }
        Repeater {
            model: [{ label: qsTr("+ Slice"), pan: false }, { label: qsTr("+ Pan"), pan: true }]
            delegate: AppButton {
                required property var modelData
                visible: !panArea.buttonsBelow && (modelData.pan ? Engine.canAddPanadapter : Engine.canAddSlice)
                text: modelData.label
                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                leftPadding: 2
                rightPadding: 2
                width: Math.max(addRow.cellWidth, implicitContentWidth + 6)
                height: Theme.touchTarget
                opacity: 0.85
                focusPolicy: Qt.NoFocus
                onClicked: modelData.pan ? Engine.addPanadapter() : Engine.addSlice()
            }
        }
    }

    // Notices and refusals (Engine.lastError) pop up in the middle of the
    // display, where they cannot be missed; a tap or 6 s dismisses them.
    // A popup, so it also shows over an open controls drawer.
    Popup {
        id: noticePopup
        objectName: "noticePopup"
        property string text: ""
        parent: panArea
        x: Math.round((panArea.width - width) / 2)
        y: Math.round((panArea.height - height) / 2)
        width: Math.min(panArea.width - 24, Math.max(240, noticeText.implicitWidth + 2 * Theme.spacing + 2))
        padding: Theme.spacing
        modal: false
        focus: false
        // Never closes on a press elsewhere: that press may be PTT or a
        // tune, and must reach it. A tap on the notice or 6 s closes it.
        closePolicy: Popup.NoAutoClose
        background: Rectangle {
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.warning
            border.width: 2
            opacity: 0.97
            RealPaint {}
        }
        contentItem: Text {
            id: noticeText
            text: noticePopup.text
            color: Theme.text
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Math.round(Theme.buttonFont * 1.05)
            MouseArea { anchors.fill: parent; onClicked: noticePopup.close() }
        }
        Timer {
            id: noticeTimer
            interval: 6000
            onTriggered: noticePopup.close()
        }
        Connections {
            target: Engine
            function onLastErrorChanged() {
                // The no-slice notice already says it, with a retry.
                if (Engine.lastError.length > 0 && !noSliceNotice.visible) {
                    noticePopup.text = Engine.lastError
                    noticePopup.open()
                    noticeTimer.restart()
                } else if (Engine.lastError.length === 0) {
                    noticePopup.close()
                }
            }
        }
    }

    // Connected but without a slice (the radio refused one, e.g. all its
    // slices held by other programs): nothing can tune, so say so over the
    // display, with a retry. A moment's grace while the first slice arrives.
    readonly property bool sliceless: Engine.connectionState === "connected" && Engine.slices.length === 0
    // The No slice preview (screenshots) draws no slice behind its notice.
    readonly property bool hideSlices: noSliceNotice.preview
    Timer {
        id: slicelessGrace
        interval: 4000
        running: panArea.sliceless
        onRunningChanged: if (!running) noSliceNotice.shown = false
        onTriggered: noSliceNotice.shown = true
    }
    Rectangle {
        id: noSliceNotice
        objectName: "noSliceNotice"
        property bool shown: false
        property bool preview: false   // screenshots (--preview-no-slice)
        visible: (shown && panArea.sliceless) || preview
        z: 8
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 460)
        height: noSliceColumn.implicitHeight + 2 * Theme.spacing
        radius: Theme.radius
        color: Theme.dark.surface
        border.color: Theme.dark.warning
        ColumnLayout {
            id: noSliceColumn
            anchors.fill: parent
            anchors.margins: Theme.spacing
            spacing: Theme.spacing / 2
            Label {
                Layout.fillWidth: true
                text: qsTr("No slice")
                color: Theme.dark.warning
                font.pixelSize: Math.round(Theme.buttonFont * 1.2)
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.dark.text
                text: Engine.lastError.length > 0 ? Engine.lastError
                      : qsTr("The radio has not given this app a slice yet, so it cannot tune.")
            }
            RowLayout {
                AppButton {
                    text: qsTr("Try again")
                    leftPadding: 16
                    rightPadding: 16
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: Engine.addSlice()
                }
                // Another program often holds the radio's slices.
                AppButton {
                    text: qsTr("Stations…")
                    leftPadding: 16
                    rightPadding: 16
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: stationsDialog.open()
                }
            }
        }
    }
    // A notch's settings: width, depth, permanent, a fine move, remove.
    // Over the whole window (a short landscape pan could not hold it), near
    // the notch; four rows of buttons, the row labels only where there is
    // height for them.
    Popup {
        id: tnfPopup
        objectName: "tnfPopup"
        // Opened by a tap on a notch or a hold: the screen reader goes in.
        property bool screenReaderFollows: true
        property int tnfId: -1
        property real anchorX: panArea.width / 2
        // A new notch to confirm (a hold on the display, + TNF): drawn here
        // only until Add creates it on the radio with the settings chosen;
        // Close or a tap outside leaves none (a stray hold added one at once).
        property bool creating: false
        // A setting of the new notch chosen (roadmap 299: Add lights up).
        property bool touched: false
        function create(mhz) {
            panArea.previewTnfs = [{ id: -1, freq: mhz, width: 100, depth: 1, permanent: false }]
            creating = true
            touched = false
            tnfId = -1
            anchorX = (mhz - Engine.panCenterMhz) / Engine.panBandwidthMhz * panArea.width + panArea.width / 2
            if (opened) place()
            else open()
        }
        // A setting: the new notch's (drawn here) or the radio's.
        function set(key, value) {
            if (creating) {
                const t = Object.assign({}, panArea.previewTnfs[0])
                t[key] = value
                panArea.previewTnfs = [t]
                touched = true
            } else {
                Engine.setTnf(tnfId, key, value)
            }
        }
        readonly property var tnf: {
            const list = panArea.shownTnfs
            for (let i = 0; i < list.length; ++i) {
                if (list[i].id === tnfId) return list[i]
            }
            return null
        }
        // Held -/+: 10 Hz a step, counted from the press (not the echo).
        property real nudgeMhz: 0
        function nudge(n, dir) {
            if (!tnf) return
            if (n === 0) nudgeMhz = tnf.freq
            nudgeMhz += dir * 10e-6
            set("freq", nudgeMhz)
        }
        // Gone (removed here or by another client): close.
        onTnfChanged: if (opened && !tnf) close()
        // The new or the screenshot's sample notch goes with its popup.
        // Only when there is one: closed because Remove took its notch from
        // shownTnfs, a write here would loop on that binding. creating stays
        // (each open sets it): cleared here, the popup stopped being modal
        // before Qt decided to stop the press that closed it, and that press
        // tuned the slice.
        onClosed: if (panArea.previewTnfs.length > 0) panArea.previewTnfs = []
        // Screenshots (--popup tnfPopup): the first notch in view, or a
        // sample one in the passband (the radio's notches can all be on
        // other bands; the manual's picture showed none).
        function preview() {
            const half = Engine.panBandwidthMhz / 2
            let first = Engine.tnfs.find(t => Math.abs(t.freq - Engine.panCenterMhz) < half)
            if (!first) {
                panArea.previewTnfs = [{ id: -1, width: 200, depth: 2, permanent: false,
                                         freq: Engine.frequencyMhz + (Engine.filterLow + Engine.filterHigh) / 2e6 }]
                first = panArea.previewTnfs[0]
            }
            creating = false
            tnfId = first.id
            anchorX = (first.freq - Engine.panCenterMhz) / Engine.panBandwidthMhz * panArea.width + panArea.width / 2
            open()
        }
        readonly property bool roomy: !Theme.compactHeight
        parent: Overlay.overlay
        width: Math.min(parent.width - 16, 420)
        // Placed when it opens (mapToItem is not a live binding), so that the
        // notch and the signals next to it stay in sight while it is set
        // (roadmap 107, Larry Averbeck W9FLA): beside the notch, on the side
        // with room, a finger's width from the notch's band, and within the
        // pan's own width (not over a pinned side panel); where neither side
        // has room, under the pan or above it (the spectrum and waterfall
        // whole: the OnePlus Open's inner screen in beta 103 put it over the
        // notch at the pan's foot); only where none of that fits, above or
        // below the notch's handle, which the 3D view draws on the strip
        // under its picture (in 2D at the spectrum's top): the foot of the
        // pan covered it there (the OnePlus Open's cover screen in 3D).
        // Dragged by its title, it stays where it was put for the rest of
        // the session.
        property bool userMoved: false
        property point userPos: Qt.point(0, 0)
        function place() {
            const room = parent
            const h = implicitHeight
            if (userMoved) {
                x = Math.max(8, Math.min(room.width - width - 8, userPos.x))
                y = Math.max(8, Math.min(room.height - h - 8, userPos.y))
                return
            }
            const p = panArea.mapToItem(Overlay.overlay, anchorX, panArea.height * 0.12)
            const topLeft = panArea.mapToItem(Overlay.overlay, 0, 0)
            const bottomRight = panArea.mapToItem(Overlay.overlay, panArea.width, panArea.height)
            const t = tnf
            const halfBand = t && Engine.panBandwidthMhz > 0
                ? t.width / 1e6 / Engine.panBandwidthMhz * panArea.width / 2 : 0
            const gap = halfBand + Theme.touchTarget / 2
            const minX = Math.max(8, topLeft.x)
            const maxX = Math.min(room.width - 8, bottomRight.x)
            const right = p.x + gap
            const left = p.x - gap - width
            const fitsRight = right + width <= maxX
            const fitsLeft = left >= minX
            const besideY = Math.max(8, Math.min(room.height - h - 8, p.y))
            if (fitsRight && (!fitsLeft || maxX - p.x >= p.x - minX)) {
                x = right
                y = besideY
                return
            }
            if (fitsLeft) {
                x = left
                y = besideY
                return
            }
            x = Math.max(8, Math.min(room.width - width - 8, p.x - width / 2))
            // Where the notch's handle is (see notch.bandTop), and below it
            // a finger's height that stays clear.
            const handle = panArea.mapToItem(Overlay.overlay, 0,
                Engine.spectrum3DShown ? panArea.height * spectrum.spectrumFraction : 0).y
            const handleEnd = handle + Theme.touchTarget
            if (room.height - bottomRight.y - 8 >= h) {
                y = bottomRight.y + 4
            } else if (topLeft.y - 8 >= h) {
                y = topLeft.y - h - 4
            } else if (handle - 8 >= h) {
                y = handle - h - 4
            } else if (room.height - handleEnd - 8 >= h) {
                y = handleEnd + 4
            } else {
                y = Math.max(8, Math.min(room.height - h - 8, bottomRight.y - h - 8))
            }
        }
        onAboutToShow: place()
        padding: Theme.spacing
        // Kept inside the window, scrolling where it is lower than the panel.
        margins: 8
        // A new notch: a tap outside only cancels (it does not tune there).
        modal: creating
        dim: false
        background: Rectangle {
            color: Theme.surface
            border.color: Theme.surfaceRaised
            radius: Theme.radius
            opacity: 0.97
            RealPaint {}
        }
        contentItem: PanelContent {
            // To 10 Hz, so the −10 / +10 Hz steps show.
            title: !tnfPopup.tnf ? ""
                   : tnfPopup.creating ? qsTr("New notch %1 MHz").arg(tnfPopup.tnf.freq.toFixed(5))
                   : qsTr("Notch %1 MHz").arg(tnfPopup.tnf.freq.toFixed(5))
            panel: tnfPopup
            rowSpacing: Theme.spacing / 2
            draggable: true
            onDragged: (x, y) => {
                tnfPopup.userPos = Qt.point(x, y)
                tnfPopup.userMoved = true
            }
            // The radio's global switch: notches only work while it is on.
            extras: AppButton {
                text: Engine.tnfEnabled ? qsTr("TNF on") : qsTr("TNF off")
                checked: Engine.tnfEnabled
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 10
                rightPadding: 10
                onClicked: Engine.tnfEnabled = !Engine.tnfEnabled
            }
            Label {
                visible: tnfPopup.roomy
                text: qsTr("Width")
                color: Theme.textDim
                font.pixelSize: Theme.smallFont
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: [50, 100, 200, 500]
                    delegate: AppButton {
                        required property int modelData
                        objectName: "tnfWidth" + modelData
                        text: modelData + " Hz"
                        checked: !!tnfPopup.tnf && tnfPopup.tnf.width === modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: tnfPopup.set("width", modelData)
                    }
                }
            }
            Label {
                visible: tnfPopup.roomy
                text: Engine.tnfHasDepth ? qsTr("Depth") : ""
                color: Theme.textDim
                font.pixelSize: Theme.smallFont
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: Engine.tnfHasDepth
                           ? [{ d: 1, label: qsTr("Normal") }, { d: 2, label: qsTr("Deep") }, { d: 3, label: qsTr("Very deep") }]
                           : []
                    delegate: AppButton {
                        required property var modelData
                        objectName: "tnfDepth" + modelData.d
                        text: modelData.label
                        checked: !!tnfPopup.tnf && tnfPopup.tnf.depth === modelData.d
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: tnfPopup.set("depth", modelData.d)
                    }
                }
                AppButton {
                    objectName: "tnfPermanent"
                    text: qsTr("Permanent")
                    checked: !!tnfPopup.tnf && tnfPopup.tnf.permanent
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: tnfPopup.set("permanent", !checked)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                RepeatButton {
                    objectName: "tnfDown"
                    text: "−10 Hz"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    onStepped: (n) => tnfPopup.nudge(n, -1)
                }
                RepeatButton {
                    objectName: "tnfUp"
                    text: "+10 Hz"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    onStepped: (n) => tnfPopup.nudge(n, 1)
                }
                // A new notch: Add puts it on the radio. One there: Remove.
                AppButton {
                    objectName: tnfPopup.creating ? "tnfAdd" : "tnfRemove"
                    text: tnfPopup.creating ? qsTr("Add") : qsTr("Remove")
                    // Roadmap 299 (the user, 2026-12-04): once a setting
                    // of the new notch is chosen, Add lights up, so it is
                    // pressed (closing leaves no notch). Lit as an action,
                    // not a selection, for a screen reader.
                    primary: tnfPopup.creating && tnfPopup.touched
                    checked: primary
                    enabled: !tnfPopup.creating || Engine.canAddTnf
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: {
                        const t = tnfPopup.tnf
                        if (tnfPopup.creating) {
                            if (t) Engine.addTnfWith(t.freq, t.width, t.depth, t.permanent)
                        } else {
                            Engine.removeTnf(tnfPopup.tnfId)
                        }
                        tnfPopup.close()
                    }
                }
            }
        }
    }
    StationsDialog { id: stationsDialog }
    // RTTY's panel (a tap on its strip): RttyControls over the display, the
    // Controls RTTY tab's settings and text.
    Popup {
        id: rttyPanel
        objectName: "rttyPanel"
        parent: Overlay.overlay
        width: Math.min(parent.width - 16, 460)
        x: (parent.width - width) / 2
        y: Math.max(8, (parent.height - implicitHeight) / 3)
        margins: 8
        padding: Theme.spacing
        modal: false
        background: Rectangle {
            color: Theme.surface
            border.color: Theme.surfaceRaised
            radius: Theme.radius
            opacity: 0.97
            RealPaint {}
        }
        contentItem: PanelContent {
            title: Engine.textMode
            panel: rttyPanel
            rowSpacing: Theme.spacing / 2
            extras: AppButton {
                objectName: "rttyDecode"
                text: Engine.rttyDecoderEnabled ? qsTr("Decode on") : qsTr("Decode off")
                checked: Engine.rttyDecoderEnabled
                Layout.preferredHeight: Theme.touchTarget
                leftPadding: 10
                rightPadding: 10
                onClicked: Engine.rttyDecoderEnabled = !Engine.rttyDecoderEnabled
            }
            // The same settings as the Controls RTTY tab.
            RttyControls {
                inPanel: true
                Layout.fillWidth: true
            }
        }
    }
    // The RTTY panel's Autotune, and a tap on an RTTY spot.
    Connections {
        target: Engine
        function onPskCentreRequested(nearMhz, halfHz) {
            const centre = spectrum.pskCentreNear(nearMhz, halfHz, Engine.psk.baud)
            if (centre > 0)
                Engine.pskTap(centre)
        }
        function onRttyAutotuneRequested(nearMhz, halfHz, notify) {
            Engine.rttyAutotuneNow(spectrum.rttyMarkNear(nearMhz, halfHz, Engine.rtty.shiftHz), notify)
        }
    }
    // The CW tab's Autotune: the strongest CW signal in the passband, for
    // when the decoder has not heard one (Engine.cwAutotuneNow).
    Connections {
        target: Engine
        function onCwAutotuneRequested() {
            const centre = Engine.frequencyMhz + (Engine.filterLow + Engine.filterHigh) / 2e6
            const half = Math.max(60, (Engine.filterHigh - Engine.filterLow) / 2)
            Engine.cwAutotuneNow(spectrum.cwPeakNear(centre, half))
        }
    }
    Connections {
        target: Engine
        function onStationsRequested() { stationsDialog.open() }
        // The DSP tab's + TNF: a new notch at the passband's centre, to confirm.
        function onTnfCreateRequested(mhz) {
            if (Engine.panBandwidthMhz > 0) tnfPopup.create(mhz)
        }
    }

    function mhzAt(x) {
        return Engine.panCenterMhz + (x / panArea.width - 0.5) * Engine.panBandwidthMhz
    }
    // Whether a drag that starts at x tunes: in the passband, widened to a
    // finger's width; never in the FT8 / FT4 slice's.
    function dragTunes(x) {
        const half = Math.max(passband.width, 48) / 2
        const mid = passband.x + passband.width / 2
        return passband.visible && Math.abs(x - mid) <= half && !(panArea.digiMode && Engine.digi.sliceActive)
    }
    // Whether (x, y) is on something of its own (a spot, a notch, another
    // slice's marker, a grip of the filter): the display's tap and hold leave
    // it to that.
    function overlayHit(x, y) {
        const bw = Engine.panBandwidthMhz
        if (!(bw > 0)) return false
        if (spotAt(x, y)) return true
        for (const g of [gripLow, gripHigh])
            if (g.visible && g.contains(panArea.mapToItem(g, x, y))) return true
        for (const n of shownTnfs) {
            const cx = (n.freq - Engine.panCenterMhz) / bw * panArea.width + panArea.width / 2
            if (Math.abs(x - cx) <= Math.max(16, n.width / 1e6 / bw * panArea.width / 2)) return true
        }
        for (const sl of Engine.slices) {
            if (sl.active || sl.panId !== activePanId) continue
            const sx = (sl.frequency - Engine.panCenterMhz) / bw * panArea.width + panArea.width / 2
            if (Math.abs(x - sx) <= 18) return true
        }
        return false
    }

    // FT8 / FT4 decoding in DIGU / DIGL: the passband is the audio band the
    // tones are in, so a tap there picks the transmit audio frequency
    // instead of retuning (outside it, a tap tunes as always).
    // FT8 / FT4 run on one slice (Engine.digi.slice*), not always the
    // active one.
    readonly property bool digiMode: Engine.digiRunning && !Engine.rade
        && (Engine.digi.sliceMode === "DIGU" || Engine.digi.sliceMode === "DIGL")
    readonly property bool digiPick: digiMode
    function digiHzAt(x) {
        const hz = (mhzAt(x) - Engine.digi.sliceMhz) * 1e6
        return Engine.digi.sliceMode === "DIGL" ? -hz : hz
    }
    function activeHzAt(x) {
        const hz = (mhzAt(x) - Engine.frequencyMhz) * 1e6
        return Engine.mode === "DIGL" ? -hz : hz
    }

    // Tap (finger, Pencil or pointer) tunes to the touched point on
    // the tuning-step grid.
    TapHandler {
        id: panTap
        // Whether the press was on a spot tag, a notch or another slice, as
        // they lay then: a spot's own tap tunes first and the view can follow
        // the slice before this tap is seen, moving the tag from under the
        // finger, which retuned to the tapped point (2 kHz off, a spot near
        // the view's edge in DIGU, 2026-11-20).
        property bool pressOnOverlay: false
        // The spot pressed, for the hold: another one can lie there, or none,
        // by the time it is told.
        property var pressSpot: null
        onPressedChanged: {
            if (!pressed) return
            panArea.spotHoldDown = false
            pressOnOverlay = panArea.overlayHit(point.position.x, point.position.y)
            pressSpot = panArea.spotAt(point.position.x, point.position.y)
            // A press is for the display: the resting mouse's box goes.
            spotRest.stop()
            if (!spotBox.held) spotBox.close()
        }
        onTapped: (eventPoint) => {
            if (Engine.panBandwidthMhz > 0 && !pressOnOverlay
                    && !panArea.overlayHit(eventPoint.position.x, eventPoint.position.y)) {
                if (panArea.digiPick) {
                    // In another DIGU / DIGL slice's passband: FT8 / FT4
                    // move there, the tone where tapped.
                    const ahz = panArea.activeHzAt(eventPoint.position.x)
                    if (!Engine.digi.sliceActive && (Engine.mode === "DIGU" || Engine.mode === "DIGL")
                            && ahz >= 200 && ahz <= 3000) {
                        Engine.digiBindActiveSlice()
                        Engine.digiTxHz = Math.round(ahz)
                        return
                    }
                    const hz = panArea.digiHzAt(eventPoint.position.x)
                    if (hz >= 200 && hz <= 3000) {
                        Engine.digiTxHz = Math.round(hz)
                        return
                    }
                }
                // In CW: on the CW signal nearest the tap, heard at the
                // pitch (a tap that misses it by a little still finds it);
                // where there is none, the touched point to the hertz.
                if (Engine.cwMode) {
                    const tapped = panArea.mhzAt(eventPoint.position.x)
                    const peak = spectrum.cwPeakNear(tapped)
                    Engine.tuneToCw(peak > 0 ? peak : tapped, peak > 0)
                } else if (Engine.pskActive) {
                    // In PSK: the decoder to the signal's centre near the tap
                    // (the slice stays; AFC finds the last hertz).
                    const tapped = panArea.mhzAt(eventPoint.position.x)
                    // Olivia (roadmap 453): its tones fill the band, so the
                    // tap is the centre as touched; its decoder finds the
                    // signal within the band's width.
                    const centre = Engine.psk.olivia ? 0 : spectrum.pskCentreNear(tapped, 0, Engine.psk.baud)
                    Engine.pskTap(centre > 0 ? centre : tapped)
                } else if (Engine.rttyActive) {
                    // In RTTY: the signal nearest the tap (either of its two
                    // traces, or between them) tuned in by its mark.
                    const tapped = panArea.mhzAt(eventPoint.position.x)
                    const mark = spectrum.rttyMarkNear(tapped, 0, Engine.rtty.shiftHz)
                    Engine.tuneToRtty(mark > 0 ? mark : tapped, mark > 0)
                } else {
                    Engine.tuneToSnapped(panArea.mhzAt(eventPoint.position.x))
                }
            }
        }
        // Press and hold: a new notch (TNF) at that point, to set and
        // confirm in its panel (Add); nothing is sent before that. On a spot:
        // what it is (issue 39).
        onLongPressed: {
            if (pressSpot) {
                panArea.spotHoldDown = true
                panArea.showSpot(pressSpot, true)
                return
            }
            const p = panTap.point.position
            if (Engine.panBandwidthMhz > 0 && Engine.canAddTnf && !panArea.overlayHit(p.x, p.y)) {
                tnfPopup.create(panArea.mhzAt(p.x))
            }
        }
    }

    // Finger drag, as on the desktop (SpectrumWidget): started inside the
    // filter passband it tunes (the slice follows the finger); started
    // anywhere else it grabs the display and moves the view, slice
    // unchanged. While tuning, holding the finger in either edge zone keeps
    // going, faster the closer to the edge.
    DragHandler {
        id: drag
        target: null
        // Not the finger that opened a spot's box, still down.
        enabled: !(spotBox.held && spotBox.visible) && !panArea.spotHoldDown
        acceptedDevices: PointerDevice.TouchScreen | PointerDevice.Mouse | PointerDevice.TouchPad
        xAxis.enabled: true
        yAxis.enabled: false
        property bool tuning: false
        property real startMhz: 0
        property real edgeMhz: 0
        readonly property real span: Engine.panBandwidthMhz > 0 ? Engine.panBandwidthMhz : 0.2
        readonly property real edgeZone: 0.12
        // -1..1: how deep the finger is in the left/right edge zone.
        readonly property real edgeDepth: {
            if (!active || !tuning) return 0
            const f = centroid.position.x / panArea.width
            if (f < edgeZone) return -Math.min(1, (edgeZone - f) / edgeZone)
            if (f > 1 - edgeZone) return Math.min(1, (f - 1 + edgeZone) / edgeZone)
            return 0
        }
        // Tuning lands on the tuning step, as the desktop's VFO drag does
        // (a tester had to round off with the step buttons after each drag).
        function apply() {
            const shift = translation.x / panArea.width * span
            if (tuning) Engine.tuneToSnapped(startMhz + shift + edgeMhz)
            else Engine.panTo(startMhz - shift)
        }
        onActiveChanged: {
            if (!active) return
            // The finger moves the view now, not a chosen frequency's centring.
            Engine.cancelCentring()
            tuning = panArea.dragTunes(centroid.pressPosition.x)
            startMhz = tuning ? Engine.frequencyMhz : Engine.panCenterMhz
            edgeMhz = 0
        }
        onTranslationChanged: apply()
    }
    // Edge auto-scroll while tuning: from a quarter span per second at the
    // zone's inner border up to three spans per second at the very edge.
    Timer {
        interval: 50
        repeat: true
        running: drag.edgeDepth !== 0
        onTriggered: {
            const d = drag.edgeDepth
            const spansPerSecond = 0.25 + 2.75 * d * d
            drag.edgeMhz += Math.sign(d) * spansPerSecond * drag.span * interval / 1000
            drag.apply()
        }
    }

    // Apple Pencil drags as a finger's: inside the passband they tune, ten
    // times finer, for zero-beating (not on the step: exact); anywhere else
    // they move the view (roadmap 587, Vesa Laulumaa OH6HPS: until build 277
    // every Pencil drag tuned, and the frequency crept).
    DragHandler {
        objectName: "pencilDrag"
        target: null
        enabled: !(spotBox.held && spotBox.visible) && !panArea.spotHoldDown
        acceptedDevices: PointerDevice.Stylus
        xAxis.enabled: true
        yAxis.enabled: false
        property bool tuning: false
        property real startMhz: 0
        onActiveChanged: {
            if (!active) return
            Engine.cancelCentring()
            tuning = panArea.dragTunes(centroid.pressPosition.x)
            startMhz = tuning ? Engine.frequencyMhz : Engine.panCenterMhz
        }
        onTranslationChanged: {
            const span = Engine.panBandwidthMhz > 0 ? Engine.panBandwidthMhz : 0.2
            const shift = translation.x / panArea.width * span
            if (tuning) Engine.tuneTo(startMhz + shift / 10)
            else Engine.panTo(startMhz - shift)
        }
    }

    // Pinch changes the span around the slice; applied on release
    // so the radio gets one request per gesture.
    PinchHandler {
        target: null
        rotationAxis.enabled: false
        // A second finger takes the gesture over from the one-finger
        // tuning drag.
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        // activeScale is back to 1 by the time active turns false, so
        // remember the last value seen during the gesture.
        property real lastScale: 1.0
        onActiveScaleChanged: if (active) lastScale = activeScale
        onActiveChanged: {
            if (active) {
                lastScale = 1.0
            } else if (lastScale > 0 && Math.abs(lastScale - 1.0) > 0.05) {
                Engine.zoom(1.0 / lastScale)
            }
        }
    }

    // Trackpad or mouse wheel: tune by steps; with Ctrl or Cmd, zoom.
    // TouchPad for mice too: on Linux (Wayland with touchpad gestures, and
    // X11) Qt can give a mouse's wheel to a touchpad, which a WheelHandler
    // ignores unless told.
    WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        property real notch: 0          // part notches
        property bool zooms: false
        onWheel: (event) => {
            // A trackpad's glide after the fingers have left it does nothing.
            if (event.phase === Qt.ScrollMomentum) return
            const dy = event.angleDelta.y !== 0 ? event.angleDelta.y : -event.angleDelta.x
            if (event.phase === Qt.ScrollBegin) notch = 0
            if (dy === 0) return
            const zoom = (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0
            let steps = dy > 0 ? 1 : -1
            // A mouse: a step an event. What may be a trackpad (it tells
            // pixels) sends many small ones: a step a whole notch, as on the
            // knobs (KnobWheel).
            if (event.device.type !== PointerDevice.Mouse || event.phase !== Qt.NoScrollPhase
                    || event.pixelDelta.x !== 0 || event.pixelDelta.y !== 0) {
                if (zoom !== zooms || notch * dy < 0) notch = 0
                zooms = zoom
                notch += dy
                steps = Math.trunc(notch / 120)
                if (steps === 0) return
                notch -= steps * 120
            }
            if (zoom) {
                Engine.zoom(Math.pow(steps > 0 ? 0.8 : 1.25, Math.abs(steps)))
            } else {
                // Setup › App › Mouse wheel (roadmap 360).
                Engine.tuneBySteps(Engine.wheelReversed ? -steps : steps)
            }
        }
    }

    // The QSO's state at the top of the display, where it stays in view
    // however the Digi tab is scrolled (asked by a tester): amber while
    // waiting, red while transmitting.
    Rectangle {
        objectName: "digiStateBanner"
        readonly property var qso: Engine.digi
        // Above the slice flags and marks (z), in FT8 / FT4 only.
        z: 100
        // Also while a spotted station is waited for (roadmap 224): the
        // tap on its spot is answered here, where the tap was made.
        visible: panArea.digiMode && (qso.state !== "idle" || !!qso.waitFor) && (qso.status || qso.txMsg)
        anchors.horizontalCenter: parent.horizontalCenter
        y: 30  // below the slice flags
        width: Math.min(parent.width - 16, bannerText.implicitWidth + 16)
        height: bannerText.implicitHeight + 8
        radius: 6
        color: qso.transmitting ? "#d7262d" : "#ffbf00"
        border.color: "#ffffff"
        border.width: 1
        Label {
            id: bannerText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.parent.width - 32)
            text: parent.qso.transmitting && parent.qso.txMsg ? qsTr("TX: %1").arg(parent.qso.txMsg)
                  : (parent.qso.status || "") + (parent.qso.txMsg ? "  ·  " + qsTr("Next: %1").arg(parent.qso.txMsg) : "")
            color: parent.qso.transmitting ? "#ffffff" : "#101010"
            font.pixelSize: 13
            font.bold: true
            elide: Text.ElideRight
        }
    }
    CallChip {
        id: cornerCalls
        objectName: "callsOverSpectrum"
        x: Theme.spacing / 2
        y: Theme.spacing / 2
        z: 50
        width: panArea.callsBoxWidth
        height: panArea.callsBoxHeight
        visible: panArea.callsFallback && Engine.callsPad && CallsModes.shown(Engine.mode) && !Engine.bigButtons
    }
    // Whose display this is, with two radios (413 a); on a phone the slice
    // buttons say it. Under the calls box or the CW indicator in this corner.
    RadioNameTag {
        visible: !!Engine.other && !Theme.phoneLayout && !Engine.bigButtons && Engine.radioLabel.length > 0
        active: true
        x: 46
        y: 8 + (cornerCalls.visible || cwCornerMark.visible ? panArea.callsBoxHeight + 10 : 0)
        z: 49
    }
    CwTuneMark {
        id: cwCornerMark
        x: Theme.spacing / 2 + 5
        y: Theme.spacing / 2 + 5
        z: 50
        plate: true
        place: panArea.tuneFallback && !Engine.callsPad && !Engine.bigButtons
    }

    // The display sunk into the panel (real look, roadmap 574): a shadow on
    // its edge, no room taken.
    RealLight { z: 500; pic: "screen"; pad: 5; edge: 44 }
}
