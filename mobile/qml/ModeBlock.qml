import QtQuick
import AetherMobile

// The mode (a tap chooses another) for an own layout's block (roadmap 113):
// its type follows the block ("DIGU ▾" about 3.4 times its type wide).
Item {
    id: mb

    // Classic's font and size (268): the size Classic gives it shows it as
    // Classic does, and scales from there.
    property var ref: null
    function fontFor(w, h) {
        if (ref && ref.font > 0 && ref.w > 0 && ref.h > 0)
        {
            const sc = Math.min((w + 1) / ref.w, (h + 1) / ref.h)
            // Within 4 % of Classic's size: Classic's font exactly.
            return Math.min(48, ref.font * (Math.abs(sc - 1) < 0.04 ? 1 : sc))
        }
        return Math.min(h * 0.62, (w - 8) / 3.4, 48)
    }
    function fits(w, h) { return fontFor(w, h) >= 14 }

    ModeButton {
        objectName: "blockMode"
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        fontSize: Math.max(12, Math.round(mb.fontFor(mb.width, mb.height)))
    }
}
