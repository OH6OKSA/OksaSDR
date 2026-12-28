import QtQuick

// Digits as a display's segments, the unlit ones faint behind them.
Canvas {
    id: st
    property string text: ""
    property color ink: "#1a1206"
    property real ghost: 0.07
    property real digitH: height * 0.8
    readonly property real dw: digitH * 0.54
    readonly property real gap: digitH * 0.16
    readonly property real dotW: digitH * 0.14
    implicitWidth: { let w = 0; for (const c of text) w += (c === "." || c === ":" ? dotW : dw) + gap; return w }
    onTextChanged: requestPaint()
    onInkChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    readonly property var map: ({ "0": 0x3f, "1": 0x06, "2": 0x5b, "3": 0x4f, "4": 0x66, "5": 0x6d, "6": 0x7d, "7": 0x07, "8": 0x7f, "9": 0x6f, "-": 0x40, " ": 0 })
    onPaint: {
        const c = getContext("2d"); c.reset()
        const h = digitH, w = dw, t = h * 0.115, y0 = (height - h) / 2, g = t * 0.12, sl = 0.09
        c.fillStyle = ink
        c.setTransform(1, 0, -sl, 1, sl * height * 0.9, 0)
        const H = (x, y) => { c.beginPath(); c.moveTo(x + t / 2 + g, y); c.lineTo(x + t + g, y - t / 2); c.lineTo(x + w - t - g, y - t / 2); c.lineTo(x + w - t / 2 - g, y); c.lineTo(x + w - t - g, y + t / 2); c.lineTo(x + t + g, y + t / 2); c.closePath(); c.fill() }
        const V = (x, y, l) => { c.beginPath(); c.moveTo(x, y + g); c.lineTo(x + t / 2, y + t / 2 + g); c.lineTo(x + t / 2, y + l - t / 2 - g); c.lineTo(x, y + l - g); c.lineTo(x - t / 2, y + l - t / 2 - g); c.lineTo(x - t / 2, y + t / 2 + g); c.closePath(); c.fill() }
        let x = 0
        for (const ch of text) {
            if (ch === ":") { c.globalAlpha = 1; c.fillRect(x, y0 + h * 0.28, t, t); c.fillRect(x, y0 + h * 0.66, t, t); x += dotW + gap; continue }
            if (ch === ".") { c.globalAlpha = 1; c.fillRect(x, y0 + h - t, t, t); x += dotW + gap; continue }
            const m = map[ch] === undefined ? 0 : map[ch], half = (h - t) / 2, top = y0 + t / 2, L = x + t / 2, R = x + w - t / 2
            const seg = (b, f) => { c.globalAlpha = (m & b) ? 1 : ghost; f() }
            seg(0x01, () => H(x, top)); seg(0x40, () => H(x, top + half)); seg(0x08, () => H(x, top + 2 * half))
            seg(0x02, () => V(R, top, half)); seg(0x04, () => V(R, top + half, half))
            seg(0x20, () => V(L, top, half)); seg(0x10, () => V(L, top + half, half))
            x += w + gap
        }
    }
}
