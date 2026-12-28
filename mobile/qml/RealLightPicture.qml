import QtQuick
import AetherMobile

// RealLight's picture: small, stretched by its middle, white or black with
// alpha only, so the colour under it stays the user's own. Drawn once; costs
// nothing after.
Item {
    id: light
    readonly property var of: parent
    readonly property int edge: of ? of.edge : 0
    // A low item (a small tag) takes the picture smaller, not squeezed.
    readonly property real k: !of || of.height <= 0 ? 0.5 : of.full ? of.height / 88 : Math.min(0.5, of.height / 88)
    readonly property real out: of ? of.pad * 2 * k : 0
    BorderImage {
        x: -light.out
        y: -light.out
        width: (light.width + 2 * light.out) / light.k
        height: (light.height + 2 * light.out) / light.k
        scale: light.k
        transformOrigin: Item.TopLeft
        source: light.of ? Theme.realDir + light.of.pic + ".png" : ""
        border { left: light.edge; right: light.edge; top: light.edge; bottom: light.edge }
        smooth: true
    }
}
