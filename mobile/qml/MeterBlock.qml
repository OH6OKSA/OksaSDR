import QtQuick
import QtQuick.Layouts
import AetherMobile

// An own layout's Meter 1 or Meter 2 block (roadmap 117, Larry Averbeck
// W9FLA): Classic's left or right meter of the slice row, its face as View
// sets it (analog, a bar, two bars, two to four faces side by side or three
// or four bars in columns of two, roadmap 424), sized from the block: a
// larger block, a larger face. A tap chooses what it shows, as on Classic.
Item {
    id: mb
    // "left" (Meter 1) or "right" (Meter 2).
    required property string side
    readonly property string style: side === "left" ? Engine.meterStyleLeft : Engine.meterStyleRight
    readonly property real dialHeight: Math.max(30, height - 8)
    function styleCount(st) {
        return st === "analog4" || st === "bars4" ? 4 : st === "analog3" || st === "bars3" ? 3
             : st === "two" || st === "analog2" ? 2 : 1
    }
    readonly property bool facesStyle: style === "analog2" || style === "analog3" || style === "analog4"
    readonly property bool barsStyle: style === "two" || style === "bars3" || style === "bars4"
    // Faces side by side where each still gets a face of 60 px (as many of
    // the chosen as fit the block's width); else two of the readings as two
    // bars, one over the other.
    function faceWidth(n) { return (width - (n - 1) * 4) / n }
    function faceFits(n) { return Math.min(dialHeight, (faceWidth(n) - 8) / 1.6) >= 60 }
    readonly property int faces: {
        if (!facesStyle || !faceFits(2)) return 0
        let n = styleCount(style)
        while (n > 2 && !faceFits(n)) n--
        return n
    }
    readonly property bool pair: faces >= 2
    // Bars in columns of two, each column at least a bar face's least width.
    readonly property int bars: {
        if (facesStyle) return pair ? 0 : 2
        if (!barsStyle) return 1
        const n = styleCount(style)
        let c = Math.ceil(n / 2)
        while (c > 1 && (width - (c - 1) * 4) / c < 120) c--
        return Math.min(n, 2 * c)
    }
    readonly property int barColumns: Math.ceil(bars / 2)
    readonly property bool stack: !pair && bars >= 2
    readonly property int count: pair ? faces : bars
    readonly property real pairWidth: pair ? faceWidth(faces) : (width - 4) / 2
    readonly property real stackBarHeight: Math.max(22, (dialHeight - 4) / 2 - 8)
    readonly property real singleBarHeight: Math.max(22, Math.min(dialHeight - 8, 52))
    // The editor's limit: a bar face's least size.
    function fits(w, h) { return w >= 80 && h >= 40 }

    GridLayout {
        id: grid
        // At the top, as on Classic's slice row; centred across.
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        transformOrigin: Item.Top
        // An analog face takes the block's height and is as wide as that
        // face needs (as on Classic, where the width follows the face); where
        // the block is narrower, the whole meter is scaled down to it, so it
        // never draws outside the block.
        scale: Math.min(1, mb.width / Math.max(1, implicitWidth), mb.height / Math.max(1, implicitHeight))
        flow: mb.pair ? GridLayout.LeftToRight : GridLayout.TopToBottom
        columns: mb.pair ? mb.faces : Math.max(1, mb.barColumns)
        rows: mb.pair ? 1 : (mb.stack ? 2 : 1)
        columnSpacing: 4
        rowSpacing: 4
        // Mirrored at the right: a pair's main face (the first bar column) at the outer edge.
        layoutDirection: mb.side === "right" && (mb.pair || mb.barColumns > 1) ? Qt.RightToLeft : Qt.LeftToRight
        Repeater {
            model: 4
            delegate: MeterBadge {
                required property int index
                readonly property string base: mb.side === "left" ? "blockMeterLeft" : "blockMeterRight"
                objectName: index === 0 ? base : base + (index + 1)
                side: index === 0 ? mb.side : mb.side + (index + 1)
                visible: index < Math.max(1, mb.count)
                shownCount: mb.count
                dialHeight: mb.dialHeight
                maxWidth: mb.pair ? mb.pairWidth : 4 * mb.width
                barMaxWidth: mb.pair ? mb.pairWidth
                             : mb.barColumns > 1 ? (mb.width - (mb.barColumns - 1) * 4) / mb.barColumns : mb.width
                analogRoom: index === 0 ? !mb.facesStyle || mb.pair : mb.pair
                barHeight: index === 0 && !mb.stack ? mb.singleBarHeight : mb.stackBarHeight
            }
        }
    }
}
