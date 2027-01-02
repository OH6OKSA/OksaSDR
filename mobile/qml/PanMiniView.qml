import QtQuick
import QtQuick.Controls
import AetherMobile

// Roadmap 269: a panadapter not in focus, in a view of its own beside the
// focused one on a large screen (OperatePage's panHost arranges them,
// PanLayout.js). Its own spectrum (2D or 3D) and waterfall, frequency scale and
// band plan strip, a dBm scale, its slices' passbands and flags and its RF
// GAIN. A tap puts it in focus (the slice last active on it; a tap on a
// slice's flag, that slice) and tunes nothing; everything else (zoom, Band,
// the bottom row, the slice chips) acts on the view in focus, as with one.
Rectangle {
    id: view
    required property string panId
    // Roadmap 413 (a): the display of the other of two radios, whose page a tap
    // brings into view.
    property bool otherRadio: false
    // Width of the right meter above (from the page), as the main display's
    // RF GAIN label.
    property real rfLabelWidth: 0
    // Roadmap 602: its place among the views not in focus. The first ones
    // are 3D with the main display, as many as this device has the power for.
    property int sideIndex: 0
    readonly property bool is3D: !otherRadio && Engine.spectrum3DShown && sideIndex < Engine.sideViews3D
    readonly property var info: {
        const list = Engine.panViews
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === panId) return list[i]
        }
        return ({})
    }
    readonly property real centerMhz: info.centerMhz || 0
    readonly property real spanMhz: info.bandwidthMhz || 0
    readonly property int rfGain: info.rfGain || 0
    readonly property var slices: Engine.slices.filter(s => s.panId === panId)
    readonly property string letters: slices.map(s => s.letter).join(" ")
    objectName: "panView" + (slices.length > 0 ? slices[0].letter : "")
    color: Theme.dark.surface
    radius: Theme.radius
    clip: true
    Accessible.role: Accessible.Button
    Accessible.name: spanMhz > 0
                     ? qsTr("Panadapter %1, %2 to %3 MHz").arg(letters)
                           .arg((centerMhz - spanMhz / 2).toFixed(3)).arg((centerMhz + spanMhz / 2).toFixed(3))
                     : qsTr("Panadapter %1").arg(letters)
    Accessible.description: qsTr("Not in focus; tap to tune it")
    Accessible.onPressAction: otherRadio ? Engine.showRadio() : Engine.focusPan(panId)

    SpectrumItem {
        id: spectrum
        anchors.fill: parent
        engine: Engine
        // That radio's own shown one: the whole engine's frames, not a side pan's.
        panId: view.otherRadio ? "" : view.panId
        sideView3D: view.is3D
        // The main display's 2D split (PanadapterView), so the views'
        // spectrum and waterfall meet at the same height.
        readonly property real minFraction: Math.min(0.5, (bandPlanHeight + 40) / Math.max(1, height))
        readonly property real maxFraction: Math.max(minFraction, 1 - (Theme.touchTarget + 16) / Math.max(1, height))
        spectrumFraction: Math.max(minFraction, Math.min(maxFraction,
            Engine.spectrumSplit > 0 ? Engine.spectrumSplit / 100 : autoFraction))
        readonly property real autoFraction: view.is3D
            ? Math.min(0.5, (Math.max(width * 0.158, Theme.touchTarget * 2) + bandPlanHeight) / Math.max(1, height))
            : 0.4
    }

    // The 3D trace over it, as the main display's (PanadapterView). Made only
    // where it is shown: a view that stays 2D costs nothing.
    Loader {
        id: surface3D
        readonly property real floor: spectrum.noiseFloorDbm - Engine.spectrum3DFloorDepth
        readonly property real span: Math.max(10, Math.min(120, Engine.traceRangeDb))
        active: view.is3D
        visible: !Engine.bigButtons
        width: parent.width
        height: Math.round(parent.height * spectrum.spectrumFraction - spectrum.bandPlanHeight)
        sourceComponent: Spectrum3DItem {
            objectName: "panView3D"
            engine: Engine
            panId: view.panId
            floorDbm: surface3D.floor
            rangeDb: surface3D.span
            colorGain: Engine.spectrum3DGain
        }
    }

    // The dBm scale at the left of the spectrum, read only (the focused
    // view's drags it).
    Item {
        id: scaleStrip
        width: 40
        height: parent.height * spectrum.spectrumFraction - (view.is3D ? spectrum.bandPlanHeight : 0)
        readonly property real topDbm: view.is3D ? surface3D.floor + surface3D.span : spectrum.traceTopDbm
        readonly property real bottomDbm: view.is3D ? surface3D.floor : spectrum.traceBottomDbm
        readonly property real range: Math.max(1, topDbm - bottomDbm)
        readonly property int step: {
            for (const st of [10, 20, 30, 50, 100]) {
                if (st / range * height >= 18) return st
            }
            return 100
        }
        Rectangle { anchors.fill: parent; color: Theme.dark.surface; opacity: 0.55 }
        Repeater {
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
                Accessible.ignored: true
                x: 3
                y: (scaleStrip.topDbm - modelData) / scaleStrip.range * scaleStrip.height - height / 2
                visible: y > 0 && y < scaleStrip.height - height
                text: modelData
                color: Theme.dark.textDim
                font.pixelSize: 11
            }
        }
    }

    // Each slice on this pan: its passband (a fill over the spectrum, edges
    // through the waterfall, as the focused view draws the active slice's)
    // and a flag with its letter and frequency.
    Repeater {
        id: flags
        model: view.spanMhz > 0 ? view.slices : []
        delegate: Item {
            id: mark
            required property var modelData
            readonly property real pxPerMhz: view.width / view.spanMhz
            readonly property real lineX: (modelData.frequency - view.centerMhz) * pxPerMhz + view.width / 2
            readonly property bool placed: lineX >= 0 && lineX <= view.width
            readonly property Item flagItem: flag
            anchors.fill: parent
            Item {
                visible: mark.modelData.filterHigh > mark.modelData.filterLow
                x: mark.lineX + mark.modelData.filterLow / 1e6 * mark.pxPerMhz
                width: Math.max(2, (mark.modelData.filterHigh - mark.modelData.filterLow) / 1e6 * mark.pxPerMhz)
                // In 3D the surface itself darkens the passband; the edges go
                // through the waterfall only, as on the main display.
                y: view.is3D ? parent.height * spectrum.spectrumFraction : 0
                height: parent.height - y
                Rectangle {
                    visible: !view.is3D
                    width: parent.width
                    height: parent.height * spectrum.spectrumFraction
                    color: Theme.passband
                    opacity: 0.22
                }
                Rectangle { x: 0; width: 1.5; height: parent.height; color: Theme.passband; opacity: 0.9 }
                Rectangle { x: parent.width - width; width: 1.5; height: parent.height; color: Theme.passband; opacity: 0.9 }
            }
            Label {
                id: flag
                objectName: "panViewFlag" + mark.modelData.letter
                visible: mark.placed
                readonly property int sliceId: mark.modelData.id
                x: Math.max(scaleStrip.width, Math.min(view.width - width, mark.lineX - width / 2))
                // Under the radio's name where the two would lie on each other.
                y: nameTag.visible && x < nameTag.x + nameTag.width + 4 ? nameTag.y + nameTag.height + 4 : 4
                text: (mark.modelData.letter || "") + (mark.modelData.tx ? " TX" : "") + "  "
                      + Theme.shortMhz(mark.modelData.frequency)
                color: Theme.dark.text
                font.pixelSize: 13
                font.bold: true
                padding: 3
                leftPadding: 5
                rightPadding: 5
                background: Rectangle { color: Theme.dark.surfaceRaised; radius: 4; opacity: 0.9 }
            }
        }
    }

    // RF gain at the top right, as the focused view shows it (its chooser
    // is the focused view's: a tap here puts this one in focus).
    Rectangle {
        objectName: "panViewRfGain"
        z: 5
        visible: Engine.connectionState === "connected"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 6
        anchors.rightMargin: view.rfLabelWidth > 0 ? 0 : 6
        width: view.rfLabelWidth > 0 ? Math.max(rfText.implicitWidth * 0.6 + 12, view.rfLabelWidth * 0.5) : rfText.implicitWidth + 16
        height: Math.max(rfText.implicitHeight + 8, Math.round(Theme.touchTarget * 0.7))
        radius: 4
        color: Theme.dark.surface
        opacity: 0.9
        Text {
            id: rfText
            anchors.centerIn: parent
            width: parent.width - 10
            horizontalAlignment: Text.AlignHCenter
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9
            text: qsTr("RF GAIN %1%2 dB").arg(view.rfGain > 0 ? "+" : "").arg(view.rfGain)
            color: view.rfGain > 0 ? "#3fb6ff" : view.rfGain < 0 ? Theme.dark.warning : Theme.dark.text
            font.pixelSize: Theme.buttonFont
            font.bold: true
        }
    }

    RadioNameTag {
        id: nameTag
        visible: view.otherRadio && Engine.radioLabel.length > 0
        x: scaleStrip.width + 6
        y: 8
        z: 6
    }

    // The slice whose flag is at (x, y), or -1.
    function flagAt(x, y) {
        for (let i = 0; i < flags.count; ++i) {
            const m = flags.itemAt(i)
            if (!m) continue
            const f = m.flagItem
            if (f && f.visible && x >= f.x && x <= f.x + f.width && y >= f.y && y <= f.y + f.height)
                return f.sliceId
        }
        return -1
    }
    TapHandler {
        onTapped: (eventPoint) => {
            const id = view.flagAt(eventPoint.position.x, eventPoint.position.y)
            Engine.logUi("pan view " + view.panId + " tapped" + (id >= 0 ? ": slice flag" : ""))
            if (view.otherRadio) Engine.showRadio(id)
            else if (id >= 0) Engine.chooseSlice(id)
            else Engine.focusPan(view.panId)
        }
    }
}
