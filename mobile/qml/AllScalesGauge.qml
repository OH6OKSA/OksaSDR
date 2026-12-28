import QtQuick
import AetherMobile
import "MeterMarks.js" as MeterMarks

// Roadmap 582 (Leon Singh 9Z4BM): one needle face with every scale on it,
// one arc under another, as on a radio's own front panel. The needle reads
// the picked quantity on its own arc; in transmit each other arc shows its
// own reading with a small mark, so all of them are read at one look.
Item {
    id: face
    // The picked quantity and its reading's text, as MeterView's.
    property string kind: "S"
    property bool live: false
    property string text: ""
    // The picked quantity's own reading and scale, from the meter: also one
    // that has no arc of its own here (Mic, a temperature, an amplifier's
    // or a tuner's reading), which then gets the lowest arc.
    property real value: 0
    property real min: 0
    property real max: 1
    property real red: 1e9
    property string shortName: ""
    // An amplifier's current, an arc of its own while one is set up.
    property bool ampSet: false
    property real ampAmps: 0
    property real ampMax: 60
    property bool ampLive: false
    // The picked quantity's held peak (NaN: none).
    property real peak: NaN
    clip: true

    readonly property bool lightFace: Theme.light || Theme.lcd || Theme.warm
    readonly property color ink: lightFace ? "#1a2430" : "#e6edf3"
    readonly property color redInk: lightFace ? "#b3202a" : "#ff5a5f"
    readonly property bool tx: Engine.radioTransmitting

    // The scale of the output power, as the Power meter's.
    readonly property real rated: Engine.ratedPowerW
    readonly property real powerMax: rated > 100 ? 600 : rated > 0 && rated <= 20 ? rated * 1.2 : 120
    readonly property var allScales: {
        const step = powerMax === 600 ? 100 : powerMax === 120 ? 25 : powerMax / 4
        const po = []
        for (let v = 0; v <= powerMax; v += step) po.push([v, Math.round(v).toString(), v > powerMax * 5 / 6])
        const swr = [[1, "1", false], [1.5, "1.5", false], [2, "2", false], [2.5, "2.5", true], [3, "3", true]]
        const comp = [[0, "0", false], [5, "5", false], [10, "10", false], [15, "15", false], [20, "20", false], [25, "25", false]]
        const alc = [[-20, "-20", false], [-15, "-15", false], [-10, "-10", false], [-5, "-5", false], [0, "0", true]]
        const list = [
            { kind: "S", name: "S", min: -127, max: -13, red: -73, marks: MeterMarks.marks("S", -127, -13, 1e9) },
            { kind: "Power", name: "PO", min: 0, max: powerMax, red: powerMax * 5 / 6, marks: po },
            { kind: "SWR", name: "SWR", min: 1, max: 3, red: 2.5, marks: swr },
            { kind: "ALC", name: "ALC", min: -20, max: 0, red: alcRed, marks: alc },
            { kind: "Comp", name: "COMP", min: 0, max: 25, red: 1e9, marks: comp }
        ]
        if (ampSet) list.push({ kind: "Amp current", name: "Id", min: 0, max: ampMax, red: 1e9, marks: MeterMarks.marks("Amp current", 0, ampMax, 1e9) })
        return list
    }
    // Red only where the radio's ALC acts in the data modes (roadmap 474).
    readonly property real alcRed: ["DIGU", "DIGL", "RTTY"].indexOf(Engine.mode) >= 0 ? 0 : -3
    // The picked quantity's arc: one of the list when it has the same
    // scale, else one made from the meter's own (a PGXL's power to 2000 W).
    readonly property var pickedScale: {
        const own = allScales.find(s => s.kind === kind)
        if (own && Math.abs(own.max - max) < 0.01 && Math.abs(own.min - min) < 0.01) return own
        return { kind: kind, name: own ? own.name : shortName, min: min, max: max, red: MeterMarks.redFrom(kind, red),
                 marks: MeterMarks.marks(kind, min, max, red) }
    }
    // As many arcs as the face's height holds at a readable size; the
    // picked quantity is always among them.
    readonly property int count: Math.max(1, Math.min(allScales.length + (allScales.some(s => s.kind === kind) ? 0 : 1), 1 + Math.floor((height - 4 - arcTop - sag) / 15)))
    readonly property var scales: {
        const all = allScales.some(s => s.kind === kind) ? allScales.map(s => s.kind === kind ? pickedScale : s)
                                                         : allScales.concat([pickedScale])
        const first = all.slice(0, count)
        return first.some(s => s.kind === kind) ? first : first.slice(0, count - 1).concat([pickedScale])
    }
    readonly property real step: count > 1 ? Math.min(27, (height - 4 - arcTop - sag) / (count - 1)) : 20
    readonly property int fontPx: Math.max(8, Math.min(13, Math.round(step * 0.5)))
    readonly property real nameRoom: Math.max(24, fontPx * 2.9)
    readonly property real halfAngle: 38 * Math.PI / 180
    readonly property real arcTop: 16
    readonly property real radius: Math.max(20, (width / 2 - 26) / Math.sin(halfAngle))
    readonly property real sag: radius * (1 - Math.cos(halfAngle))
    readonly property real pivotX: width / 2 + 8
    readonly property real pivotY: arcTop + radius
    function angleOf(s, v) {
        return -Math.PI / 2 - halfAngle + 2 * halfAngle * Math.max(0, Math.min(1, (v - s.min) / (s.max - s.min)))
    }
    function valueOf(k) {
        switch (k) {
        case "S": return Engine.sMeterDbm
        case "Power": return Engine.forwardPowerW
        case "SWR": return Engine.swrValid ? Engine.swr : 1
        case "ALC": return Engine.alcDbfs
        case "Comp": return Engine.compressionDb
        case "Amp current": return ampAmps
        }
        return 0
    }
    function liveOf(k) {
        return k === "S" ? !tx : !tx ? false : k === "SWR" ? Engine.swrValid : k === "ALC" ? Engine.alcAvailable
             : k === "Comp" ? Engine.procEnabled : k === "Amp current" ? ampLive : true
    }
    readonly property var picked: scales.find(s => s.kind === kind) || scales[0]
    readonly property real target: angleOf(picked, live ? value : picked.min)
    property real shown: target
    // Eased as the single face's needle (roadmap 311).
    onTargetChanged: { shown += 0.5 * (target - shown); settle.restart() }
    Timer { id: settle; interval: 150; onTriggered: face.shown = face.target }

    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()
    onScalesChanged: canvas.requestPaint()
    onPickedChanged: canvas.requestPaint()
    onLightFaceChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = face.pivotX, cy = face.pivotY
            ctx.textBaseline = "middle"
            for (let i = 0; i < face.scales.length; ++i) {
                const s = face.scales[i], r = face.radius - i * face.step
                if (r < 1) break
                const lit = s.kind === face.picked.kind
                ctx.globalAlpha = lit ? 1 : 0.62
                const start = -Math.PI / 2 - face.halfAngle, end = -Math.PI / 2 + face.halfAngle
                const redA = s.red > s.max ? end : face.angleOf(s, s.red)
                ctx.lineWidth = lit ? 3 : 1.5
                ctx.strokeStyle = lit ? "#2f7fd6" : face.ink
                ctx.beginPath(); ctx.arc(cx, cy, r, start, redA, false); ctx.stroke()
                if (redA < end) {
                    ctx.strokeStyle = "#e5484d"
                    ctx.beginPath(); ctx.arc(cx, cy, r, redA, end, false); ctx.stroke()
                }
                ctx.font = (lit ? "bold " : "") + face.fontPx + "px sans-serif"
                ctx.textAlign = "center"
                for (const m of s.marks) {
                    const a = face.angleOf(s, m[0]), c = Math.cos(a), n = Math.sin(a)
                    ctx.strokeStyle = ctx.fillStyle = m[2] ? face.redInk : face.ink
                    ctx.lineWidth = 1.2
                    ctx.beginPath(); ctx.moveTo(cx + c * r, cy + n * r); ctx.lineTo(cx + c * (r + 3), cy + n * (r + 3)); ctx.stroke()
                    ctx.fillText(m[1], cx + c * (r + 4 + face.fontPx * 0.6), cy + n * (r + 4 + face.fontPx * 0.6))
                }
                // The arc's name at its left end.
                ctx.textAlign = "right"
                ctx.fillStyle = lit ? (face.lightFace ? Theme.accent : "#3fb6ff") : face.ink
                ctx.fillText(s.name, cx + Math.cos(start) * r - 5, cy + Math.sin(start) * r + 1)
            }
            ctx.globalAlpha = 1
        }
    }
    // The other arcs' own readings, a small mark on each.
    Repeater {
        model: face.scales.length
        delegate: Item {
            required property int index
            readonly property var s: face.scales[index]
            readonly property real r: face.radius - index * face.step
            visible: s !== undefined && s.kind !== face.picked.kind && face.liveOf(s.kind)
            x: face.pivotX; y: face.pivotY
            rotation: s ? face.angleOf(s, face.valueOf(s.kind)) * 180 / Math.PI : 0
            Rectangle {
                x: parent.r - 6; y: -1.5
                width: 9; height: 3
                radius: 1
                color: face.lightFace ? "#8a5500" : "#f0b429"
            }
        }
    }
    // The held peak, a mark over the picked arc.
    Item {
        visible: !isNaN(face.peak) && face.angleOf(face.picked, face.peak) > face.shown + 0.01
        x: face.pivotX; y: face.pivotY
        rotation: isNaN(face.peak) ? 0 : face.angleOf(face.picked, face.peak) * 180 / Math.PI
        Rectangle {
            x: face.radius - Math.max(0, face.scales.indexOf(face.picked)) * face.step - 7; y: -1
            width: 13; height: 2
            color: face.lightFace ? "#8a5500" : "#f0b429"
        }
    }
    // The needle, from under the lowest arc to over the highest.
    Item {
        x: face.pivotX; y: face.pivotY
        rotation: face.shown * 180 / Math.PI
        Rectangle {
            readonly property real from: face.radius - (face.scales.length - 1) * face.step - 14
            x: from; y: -height / 2
            width: face.radius + 5 - from
            height: 2
            antialiasing: true
            color: face.live ? (face.lightFace ? "#c2202a" : "#ff4d52") : "#8b98a5"
        }
    }
    // The picked reading in figures, in the room under the arcs' middle.
    Text {
        Accessible.ignored: true
        x: face.pivotX - width / 2
        y: face.height - height
        text: face.live ? face.text.trim().split(/\s+/).join(" ") : "–"
        color: Theme.lcd || Theme.warm ? "#1a1206" : Theme.text
        font.pixelSize: Math.max(11, Math.min(22, Math.round(face.height * 0.13)))
        font.bold: true
    }
}
