import QtQuick
import AetherMobile
import "MeterMarks.js" as MeterMarks

// Bar meter face: the reading's name (blue) and value over a bar with the
// analog face's scale under it (S1…S9 then +20/+40/+60 in red; other
// meters five labels from min to max, red from the alarm level), and a
// peak hold marker that stays at the highest recent reading and falls back
// as the chosen peak hold says. A low face keeps the ticks, not the labels.
Item {
    id: gauge
    property string kind: "S"
    property real value: 0
    property real min: 0
    property real max: 1
    property real red: 1e9
    property bool live: false
    property string text: ""
    // Peak hold value; the marker shows while showPeak and reading.
    property real peak: min
    property bool showPeak: false
    // Roadmap 496 (Larry Averbeck): a reading kept from transmit, shown in
    // receive as a thin mark on the scale, and the header's text then.
    property real lastMark: NaN
    property string idleText: ""
    // A scale to read numbers from, in an amplifier's or a tuner's own panel
    // (the user, 2026-12-29, of the RF2K-S: "nuo värit ovat kyllä aivan liian
    // vääränlaiset. Noista ei saa mitään selvää"): the empty bar and its red
    // zone stand out from the panel, and the numbers are of a size to read.
    property bool panel: false
    // The red zone in full fire red, and a mark at the reading: everywhere
    // but on the S meter, where a strong signal is no danger (roadmap 598).
    readonly property bool danger: panel || kind !== "S"
    // Room the host keeps at the header's right (the chooser's caret).
    property real headerRightInset: 0

    // Size unit from the height (40 px = 1) and the width (110 px = 1):
    // text, bar and scale follow it.
    readonly property real unit: Math.max(0.75, Math.min(1.4, height / 40, width / 110))
    readonly property real headerFont: Math.max(10, Math.round(12 * unit))
    readonly property real headerHeight: Math.round(headerFont * 1.2)
    readonly property bool labels: height >= 28
    readonly property real labelFont: panel ? Math.max(11, Theme.px(12)) : Math.max(7, Math.round(8 * unit))
    readonly property real tickLength: 3
    readonly property real scaleHeight: tickLength + (labels ? labelFont + 1 : 0)
    readonly property real barHeight: Math.max(4, Math.min(14, height - headerHeight - 2 - scaleHeight))
    readonly property real barY: headerHeight + 2
    readonly property real span: (max - min) || 1
    function xOf(v) {
        return width * Math.max(0, Math.min(1, (v - min) / span))
    }
    readonly property var marks: MeterMarks.marks(kind, min, max, red)
    readonly property real redFrom: MeterMarks.redFrom(kind, red)

    // The reading the face shows, eased toward each new value as it comes
    // (roadmap 311, the user 2026-12-05: "Tee tasoitus"): half the way at
    // each reading, so jitter still reads as a movement, but nothing in
    // between. The 120 ms animation it replaces drew every screen refresh
    // while a needle moved (~70 frames a second while only receiving,
    // against ~30 the data itself needs). A reading that then stays put
    // is reached 150 ms later; a hidden face or no reading jumps at once.
    readonly property real target: live ? Math.max(min, Math.min(max, value)) : min
    property real shown: target
    onTargetChanged: {
        if (!gauge.visible || !live) {
            settle.stop()
            shown = target
            return
        }
        shown += 0.5 * (target - shown)
        settle.restart()
    }
    Timer {
        id: settle
        interval: 150
        onTriggered: gauge.shown = gauge.target
    }

    // The track, its red zone and the scale: painted when the size or the
    // meter changes, not on every reading (the fill and the peak marker
    // are items).
    onWidthChanged: track.requestPaint()
    onHeightChanged: track.requestPaint()
    onMarksChanged: track.requestPaint()
    onLiveChanged: track.requestPaint()
    // The track's colours follow the theme (roadmap 118).
    readonly property bool lightFace: Theme.light || Theme.lcd || Theme.warm
    onLightFaceChanged: track.requestPaint()
    onLabelFontChanged: track.requestPaint()
    // The real look's KX3 and Radio face have their own (roadmap 566).
    readonly property int realFace: Theme.lcd ? 1 : Theme.warm ? 2 : 0
    onRealFaceChanged: track.requestPaint()
    Canvas {
        id: track
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d")
            const w = width
            ctx.reset()
            const top = gauge.barY, bh = gauge.barHeight
            ctx.fillStyle = Theme.lcd ? "#d98516" : Theme.warm ? "#d9b97c" : gauge.lightFace ? (gauge.panel ? "#c3cdd8" : "#d9e0e8") : gauge.panel ? "#3a4857" : "#1f2a36"
            ctx.fillRect(0, top, w, bh)
            // The red zone: full red, where the reading's own mark tells how
            // far it is; dim under the fill on the S meter.
            const rx = gauge.xOf(gauge.redFrom)
            if (rx < w) {
                ctx.fillStyle = Theme.lcd ? "#c96a10" : gauge.danger ? Theme.danger : gauge.lightFace ? "#f4d0d2" : "#4a1f24"
                ctx.fillRect(rx, top, w - rx, bh)
            }
            // Ticks under the bar, labels under the ticks: first and last
            // first, then the rest where they do not touch a drawn one.
            const ticksY = top + bh
            ctx.font = "bold " + gauge.labelFont + "px sans-serif"
            ctx.textBaseline = "top"
            const m = gauge.marks
            const order = m.length > 1 ? [0, m.length - 1].concat(m.map((_, i) => i).slice(1, -1)) : [0]
            const drawn = []
            for (const i of order) {
                const x = gauge.xOf(m[i][0])
                const col = m[i][2] ? (gauge.lightFace ? (gauge.danger ? Theme.danger : "#b3202a") : "#ff5a5f") : (gauge.lightFace ? "#1a2430" : "#e6edf3")
                ctx.fillStyle = col
                ctx.fillRect(Math.max(0, Math.min(w - 1.5, x - 0.75)), ticksY, 1.5, gauge.tickLength)
                if (!gauge.labels) continue
                const tw = ctx.measureText(m[i][1]).width
                const left = Math.max(0, Math.min(w - tw, x - tw / 2))
                if (drawn.some(d => left < d[1] + 3 && left + tw + 3 > d[0])) continue
                drawn.push([left, left + tw])
                ctx.fillText(m[i][1], left, ticksY + gauge.tickLength + 1)
            }
        }
    }

    // The fill: blue, red past the alarm level.
    Rectangle {
        x: 0
        y: gauge.barY
        height: gauge.barHeight
        width: gauge.xOf(Math.min(gauge.shown, gauge.redFrom))
        visible: gauge.live
        color: Theme.lcd ? "#1a1206" : Theme.warm ? "#0b4a8f" : Theme.accent
    }
    Rectangle {
        readonly property real from: gauge.xOf(gauge.redFrom)
        x: from
        y: gauge.barY
        height: gauge.barHeight
        width: Math.max(0, gauge.xOf(gauge.shown) - from)
        visible: gauge.live && gauge.shown > gauge.redFrom
        color: gauge.danger ? Theme.danger : Theme.transmit
    }
    // The reading's own mark: seen on the blue and on the red.
    Rectangle {
        visible: gauge.danger && gauge.live && gauge.shown > gauge.min
        width: 4
        height: gauge.barHeight + 6
        y: gauge.barY - 3
        x: Math.max(0, Math.min(gauge.width - width, gauge.xOf(gauge.shown) - width / 2))
        radius: 2
        color: Theme.lcd || Theme.warm ? "#1a1206" : Theme.text
        border.width: 1
        border.color: gauge.lightFace ? "white" : "#10161c"
    }
    // Peak hold: an amber marker over the bar's edges.
    Rectangle {
        visible: gauge.showPeak && gauge.live && gauge.peak > gauge.min + gauge.span * 0.01
        width: 3
        height: gauge.barHeight + 4
        y: gauge.barY - 2
        x: Math.max(0, Math.min(gauge.width - width, gauge.xOf(gauge.peak) - width / 2))
        radius: 1
        color: gauge.lightFace ? "#8a5500" : "#f0b429"   // 4.67 : 1 on a light track (roadmap 230)
    }

    Rectangle {
        objectName: "barLastMark"
        visible: !gauge.live && !isNaN(gauge.lastMark)
        width: 2
        height: gauge.barHeight + 6
        y: gauge.barY - 3
        x: Math.max(0, Math.min(gauge.width - width, gauge.xOf(gauge.lastMark) - width / 2))
        color: Theme.text
    }
    // Header: the S unit or the meter's name (left, blue), the value alone
    // (right), as on the analog face.
    readonly property string shortName: MeterMarks.meterName(kind, width < 120)
    readonly property var parts: text.trim().split(/\s+/)
    readonly property string valueText: {
        if (!live) return idleText.length > 0 ? idleText : "–"
        if (kind === "S") return parts.slice(1).join(" ")
        return /^[A-Za-z]+$/.test(parts[0]) ? parts.slice(1).join(" ") : parts.join(" ")
    }

    // The reading in words for a screen reader. Both texts are ignored and
    // the bar is drawn, so a bar on its own (the amplifier's and tuners'
    // forward power, reflected power and SWR, which are nowhere else) gave
    // VoiceOver and TalkBack nothing: an item with no name is left out.
    // The red zone is said, as it is not only a colour. A host that is one
    // button with the reading in its name (MeterView) ignores the face.
    Accessible.role: Accessible.StaticText
    Accessible.name: {
        const name = gauge.kind === "S" ? qsTr("S meter") : MeterMarks.meterName(gauge.kind, false)
        if (!gauge.live || gauge.valueText === "–")
            return qsTr("%1: no reading").arg(name)
        const reading = gauge.kind === "S" ? gauge.parts[0] + " " + gauge.valueText : gauge.valueText
        return qsTr("%1: %2").arg(name).arg(reading)
               + (gauge.value >= gauge.red ? qsTr(", in the red") : "")
    }
    // Where "-91 dBm" does not fit beside the S unit: "-91" (not "… dBm").
    readonly property string valueShort: kind === "S" ? valueText.replace(/\s*dBm$/, "")
                                         : kind === "Fan" ? valueText.replace(/\s*RPM$/, "") : valueText
    TextMetrics {
        id: valueMetrics
        font.pixelSize: gauge.headerFont
        font.bold: true
        text: gauge.valueText
    }
    Text {
        id: nameText
        Accessible.ignored: true
        visible: !ampChip.visible && !tunerChip.visible
        x: 0
        height: gauge.headerHeight
        verticalAlignment: Text.AlignVCenter
        text: gauge.kind === "S" && gauge.live ? gauge.parts[0] : gauge.shortName
        color: Theme.lcd ? "#1a1206" : Theme.warm ? "#0b4a8f" : gauge.lightFace ? Theme.accent : "#3fb6ff"
        font.pixelSize: gauge.headerFont
        font.bold: true
    }
    // An amplifier reading's name filled with the amplifier's state; a tap
    // on it opens the amplifier's modes (roadmap 202).
    AmpStateChip {
        id: ampChip
        active: gauge.visible && gauge.kind.indexOf("Amp ") === 0
        visible: active && mode !== ""
        x: 0
        y: (gauge.headerHeight - height) / 2
        name: gauge.shortName
        fontPx: gauge.headerFont
        lightFace: gauge.lightFace
        roomWidth: gauge.width - gauge.headerRightInset - valueMetrics.advanceWidth - 12
    }
    // A Tuner reading's name filled with the tuner's state (roadmap 284).
    TunerStateChip {
        id: tunerChip
        active: gauge.visible && gauge.kind.indexOf("Tuner ") === 0
        visible: active && mode !== ""
        x: 0
        y: (gauge.headerHeight - height) / 2
        name: gauge.shortName
        fontPx: gauge.headerFont
        lightFace: gauge.lightFace
        roomWidth: gauge.width - gauge.headerRightInset - valueMetrics.advanceWidth - 12
    }
    Text {
        Accessible.ignored: true
        anchors.right: parent.right
        anchors.rightMargin: gauge.headerRightInset
        height: gauge.headerHeight
        verticalAlignment: Text.AlignVCenter
        // Never over the name: at most the space left of it.
        readonly property real room: Math.max(0, gauge.width - gauge.headerRightInset - nameText.implicitWidth - 6)
        width: Math.min(implicitWidth, room)
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideLeft
        text: valueMetrics.advanceWidth <= room ? gauge.valueText : gauge.valueShort
        color: gauge.live && gauge.value >= gauge.red ? (gauge.panel && gauge.lightFace ? Theme.danger : Theme.transmitText) : Theme.lcd || Theme.warm ? "#1a1206" : Theme.text
        font.pixelSize: gauge.headerFont
        font.bold: true
    }
}
