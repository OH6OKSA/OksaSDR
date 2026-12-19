import QtQuick
import AetherMobile

// Roadmap 444: a small picture of where the sound goes, drawn as the info
// panel's speaker: "speaker", "headphones", "headset" (headphones with a
// microphone boom) or "mic".
Canvas {
    id: icon
    property string kind: "speaker"
    property color ink: Theme.buttonText
    property real px: Theme.buttonFont
    width: Math.round(px * (kind === "mic" ? 0.8 : 1.35))
    height: Math.round(px * 1.15)
    Accessible.ignored: true
    onInkChanged: requestPaint()
    onKindChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const w = width, h = height
        ctx.fillStyle = ink
        ctx.strokeStyle = ink
        ctx.lineWidth = Math.max(1.5, h * 0.11)
        if (kind === "speaker") {
            ctx.beginPath()
            ctx.moveTo(0, h * 0.35); ctx.lineTo(w * 0.22, h * 0.35); ctx.lineTo(w * 0.5, h * 0.08)
            ctx.lineTo(w * 0.5, h * 0.92); ctx.lineTo(w * 0.22, h * 0.65); ctx.lineTo(0, h * 0.65)
            ctx.closePath(); ctx.fill()
            ctx.beginPath(); ctx.arc(w * 0.5, h / 2, w * 0.25, -0.8, 0.8); ctx.stroke()
            ctx.beginPath(); ctx.arc(w * 0.5, h / 2, w * 0.45, -0.8, 0.8); ctx.stroke()
        } else if (kind === "mic") {
            const cx = w / 2
            ctx.beginPath(); ctx.moveTo(cx - w * 0.22, h * 0.2); ctx.lineTo(cx - w * 0.22, h * 0.45)
            ctx.arc(cx, h * 0.45, w * 0.22, Math.PI, 0, true); ctx.lineTo(cx + w * 0.22, h * 0.2)
            ctx.arc(cx, h * 0.2, w * 0.22, 0, Math.PI, true); ctx.fill()
            ctx.beginPath(); ctx.arc(cx, h * 0.45, w * 0.42, Math.PI * 0.05, Math.PI * 0.95); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(cx, h * 0.84); ctx.lineTo(cx, h); ctx.stroke()
        } else {
            const headset = kind === "headset"
            const top = headset ? 0.5 : 0.6
            ctx.beginPath(); ctx.arc(w / 2, h * top, w * 0.38, Math.PI * 1.05, Math.PI * 1.95); ctx.stroke()
            ctx.fillRect(w * 0.08, h * (top - 0.08), w * 0.2, h * 0.36)
            ctx.fillRect(w * 0.72, h * (top - 0.08), w * 0.2, h * 0.36)
            if (headset) {
                // The microphone boom from the left cup to the mouth.
                ctx.beginPath(); ctx.moveTo(w * 0.18, h * (top + 0.28)); ctx.quadraticCurveTo(w * 0.2, h * 0.9, w * 0.52, h * 0.88); ctx.stroke()
                ctx.beginPath(); ctx.arc(w * 0.6, h * 0.87, h * 0.11, 0, Math.PI * 2); ctx.fill()
            }
        }
    }
}
