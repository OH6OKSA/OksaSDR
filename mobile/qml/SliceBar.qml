import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "RadioSlices.js" as RadioSlices

// The slice row: the two selectable meters at its ends and the slice chips
// between them, two side by side (four slices make 2 x 2, also on an
// iPhone). A chip ("A 14.100 USB" with a red TX tag on the transmit slice)
// selects on tap; press and hold opens make-TX / close. "+ Slice" and
// "+ Pan" are at the bottom right of the waterfall.
RowLayout {
    id: bar
    spacing: Theme.spacing / 2
    property bool compact: false
    // This radio's slices, and the other's with two radios (413 a).
    readonly property var entries: RadioSlices.list(Engine)
    // The right meter's width: the RF GAIN label under it matches it.
    readonly property real rightMeterWidth: rightMeters.width
    // Its three parts, for an own layout's Meter 1, Slices and Meter 2
    // blocks (roadmap 117): where Classic shows them.
    readonly property Item leftMeterItem: leftMeters
    readonly property Item chipAreaItem: chipArea
    readonly property Item rightMeterItem: rightMeters
    // The page gives the row its width (fillWidth); its contents must not
    // ask for more, as the meters size themselves from that width.
    Layout.preferredWidth: 0
    Layout.minimumWidth: 0

    // Chip height: two rows fit beside a meter where there is height.
    readonly property real chipHeight: Theme.touchTarget
    // Meter dial height: two chip rows on a phone, more on a tablet; low
    // (iPhone landscape) keeps it small.
    readonly property real dialHeight: Theme.tightHeight ? 40
                                     : Theme.compactHeight ? Theme.touchTarget * 1.3
                                     : Theme.phoneLayout ? 2 * chipHeight + 4 - 8
                                     : Theme.touchTarget * 2.3
    // The chips' column keeps room for two chips side by side.
    readonly property real chipMinWidth: Theme.phoneLayout ? 96 : 150
    // With two radios (413 a) a button holds its radio's name too: wider,
    // where the room between the meters stands empty.
    readonly property real chipMaxWidth: Theme.phoneLayout ? 140 : Engine.other ? 300 : 210
    // Room for each meter, analog or bars: what the chip columns in use
    // leave. From the column the row sits in: the row's own width is the
    // layout's output.
    // The first two slices one over the other, the third and fourth beside
    // them (the user, 2026-12-04): one chip column for one or two slices,
    // so the meters keep their width when a second slice opens; upright and
    // on its side alike.
    readonly property int chipColumns: entries.length > 2 ? 2 : 1
    // The row's height is the meters' with one slice (the user, 2026-12-04:
    // "mittareiden suhde ja koko on oikea"): from the second slice on the
    // chips are lower, two in that height ("slice-painikkeen korkeutta
    // madalletaan sen verran, että ne mahtuvat tuolle mittarilayoutille"),
    // not under 32 px; with a third slice the meters get narrower but keep
    // the row's height, so the row never changes with the slices (32 px
    // upright at least; on its side 20).
    readonly property real oneColumnRoom: meterRoom(1, 240)
    function naturalHeight(style) {
        const face = Math.min(dialHeight, (oneColumnRoom - 8) / 1.6)
        const bar1 = Math.max(22, Math.min(dialHeight - 8, 52)) + 8
        const two = 2 * (Math.max(22, (dialHeight - 4) / 2 - 8) + 8) + 4
        if (style === "analog" || style === "all") return face >= 44 ? face + 8 : bar1
        if (style === "two") return two
        if (style === "analog2" || style === "analog3" || style === "analog4") {
            const pairFace = Math.min(dialHeight, ((meterRoom(1, 2 * 240 + 4) - 4) / 2 - 8) / 1.6)
            return pairFace >= 60 ? pairFace + 8 : two
        }
        if (style === "bars3" || style === "bars4") return two
        return bar1
    }
    readonly property real meterRowHeight: Math.max(naturalHeight(Engine.meterStyleLeft),
                                                    naturalHeight(Engine.meterStyleRight))
    readonly property int chipRows: Math.max(1, Math.min(2, entries.length))
    // On a phone on its side the row is one chip high: two fit in it at
    // 20 px, so the waterfall and PTT keep their room.
    readonly property real chipMinHeight: Theme.compactHeight ? 20 : 32
    readonly property real stackedChipHeight: Math.max(chipMinHeight, Math.min(chipHeight, (meterRowHeight - 4) / 2))
    readonly property real chipCellHeight: chipRows > 1 ? stackedChipHeight : chipHeight
    readonly property real rowHeight: Math.max(meterRowHeight, chipRows * chipCellHeight + (chipRows - 1) * 4)
    // The meters fill the row: a face up to its height, bars from it.
    readonly property real rowDial: rowHeight
    function meterRoom(columns, cap) {
        return Math.max(80, Math.min(cap,
            ((bar.parent ? bar.parent.width : 0) - columns * chipMinWidth - (columns - 1) * 4 - 4 * bar.spacing) / 2))
    }
    // Roadmap 291 (the user, 2026-12-04): an analog face takes the room the
    // slices in use leave, as the bars do (with one slice 115 px on a 360 dp
    // phone, not 80); a second slice makes it smaller again, still a face.
    readonly property real meterMaxWidth: meterRoom(chipColumns, 240)
    readonly property real barMaxWidth: meterRoom(chipColumns, 320)
    // Two analog faces side by side (the "analog2" style, on an iPad or a
    // Mac): each gets half the room the chip columns leave. Where that would
    // make the faces low, the same two readings are two bars, one over the
    // other.
    readonly property real pairMaxWidth: (meterRoom(chipColumns, 2 * 240 + 4) - 4) / 2
    readonly property bool pairFits: Math.min(rowHeight - 8, (pairMaxWidth - 8) / 1.6) >= 60
    // Roadmap 424: three or four at an end (3 / 4 analog side by side, 3 / 4
    // bars in columns of two), as many as the end has room for at the size
    // two of them have: the meters never get smaller for the others, and
    // fewer show in a narrower window (two as before).
    function styleCount(st) {
        return st === "analog4" || st === "bars4" ? 4 : st === "analog3" || st === "bars3" ? 3
             : st === "two" || st === "analog2" ? 2 : 1
    }
    function isFaces(st) { return st === "analog2" || st === "analog3" || st === "analog4" }
    function isBars(st) { return st === "two" || st === "bars3" || st === "bars4" }
    // Each of N faces side by side, each of C bar columns.
    function faceRoom(n) { return (meterRoom(chipColumns, n * 240 + (n - 1) * 4) - (n - 1) * 4) / n }
    function barRoom(c) { return (meterRoom(chipColumns, c * 320 + (c - 1) * 4) - (c - 1) * 4) / c }
    // A face is as wide as its height needs (about 1.6 : 1, up to 240 px), not
    // as wide as it may be: N faces show where each still gets the width a
    // pair's face actually uses at this row's height (the user, 2026-12-18,
    // on a 1920 px Windows window: "isolla näytöllä kyllä pitäisi helposti
    // saada neljä analogista"; the old test asked for the width cap, 240 px
    // each, and showed 3 of 4 with half the row empty).
    readonly property real faceNeed: Math.min(faceRoom(2), (rowHeight - 8) * 1.6 + 8)
    function facesShown(st) {
        if (!isFaces(st) || !pairFits) return 0
        let n = styleCount(st)
        while (n > 2 && faceRoom(n) < faceNeed - 0.5) n--
        return n
    }
    // Bars at an end: two for faces with no room (as before), else the
    // style's, in as many columns of two as keep the bars' width.
    function barsShown(st) {
        if (isFaces(st)) return facesShown(st) > 0 ? 0 : 2
        if (!isBars(st)) return 1
        const n = styleCount(st)
        let c = Math.ceil(n / 2)
        while (c > 1 && barRoom(c) < barRoom(1) - 0.5) c--
        return Math.min(n, 2 * c)
    }
    readonly property int leftFaces: facesShown(Engine.meterStyleLeft)
    readonly property int rightFaces: facesShown(Engine.meterStyleRight)
    readonly property int leftBars: barsShown(Engine.meterStyleLeft)
    readonly property int rightBars: barsShown(Engine.meterStyleRight)
    readonly property int leftCount: leftFaces > 0 ? leftFaces : leftBars
    readonly property int rightCount: rightFaces > 0 ? rightFaces : rightBars
    readonly property int leftBarColumns: Math.ceil(leftBars / 2)
    readonly property int rightBarColumns: Math.ceil(rightBars / 2)
    readonly property bool leftPair: leftFaces >= 2
    readonly property bool rightPair: rightFaces >= 2
    readonly property bool leftStack: leftFaces === 0 && leftBars >= 2
    readonly property bool rightStack: rightFaces === 0 && rightBars >= 2
    readonly property real leftFaceWidth: leftPair ? faceRoom(leftFaces) : meterMaxWidth
    readonly property real rightFaceWidth: rightPair ? faceRoom(rightFaces) : meterMaxWidth
    readonly property real leftBarWidth: leftPair ? faceRoom(leftFaces) : leftBarColumns > 1 ? barRoom(leftBarColumns) : barMaxWidth
    readonly property real rightBarWidth: rightPair ? faceRoom(rightFaces) : rightBarColumns > 1 ? barRoom(rightBarColumns) : barMaxWidth

    // A meter in the two-bar style is two bars, one over the other, within
    // the dial's height (three or four readings at once: e.g. SWR and Mic
    // at the left, Power at the right, in transmit). One bar uses the
    // dial's height up to what its scale needs.
    readonly property real stackBarHeight: Math.max(22, (bar.rowDial - 4) / 2 - 8)
    readonly property real singleBarHeight: Math.max(22, Math.min(bar.rowDial - 8, 52))
    GridLayout {
        id: leftMeters
        Layout.alignment: Qt.AlignTop
        // Faces in a row; bars one over the other, in columns of two.
        flow: bar.leftPair ? GridLayout.LeftToRight : GridLayout.TopToBottom
        columns: bar.leftPair ? bar.leftFaces : Math.max(1, bar.leftBarColumns)
        rows: bar.leftPair ? 1 : (bar.leftStack ? 2 : 1)
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: 4
            delegate: MeterBadge {
                required property int index
                objectName: index === 0 ? "meterLeft" : "meterLeft" + (index + 1)
                side: index === 0 ? "left" : "left" + (index + 1)
                visible: index < Math.max(1, bar.leftCount)
                shownCount: bar.leftCount
                dialHeight: bar.rowHeight - 8
                fillHeight: bar.rowHeight - 8
                maxWidth: bar.leftFaceWidth
                barMaxWidth: bar.leftBarWidth
                analogRoom: index === 0 ? !bar.isFaces(Engine.meterStyleLeft) || bar.leftPair : bar.leftPair
                barHeight: index === 0 && !bar.leftStack ? bar.singleBarHeight : bar.stackBarHeight
            }
        }
    }

    Item {
        id: chipArea
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        implicitHeight: chips.implicitHeight
        GridLayout {
            id: chips
            anchors.horizontalCenter: parent.horizontalCenter
            // Columns of equal chips, centred between the meters: A over B,
            // C and D beside them (column by column).
            readonly property real cell: Math.max(0, Math.min(bar.chipMaxWidth,
                (chipArea.width - (bar.chipColumns - 1) * columnSpacing) / bar.chipColumns))
            width: bar.chipColumns * cell + (bar.chipColumns - 1) * columnSpacing
            flow: GridLayout.TopToBottom
            rows: 2
            columnSpacing: 4
            rowSpacing: 4
            // By the slice's id: a tuning step (each sends slicesChanged)
            // updates the chips in place instead of making them again (the
            // Ulanzi Dial on Linux stood still ~0.1 s a step, 2026-12-07).
            Repeater {
                model: bar.entries
                delegate: SliceChip {
                    required property var modelData
                    radio: modelData.radio
                    slice: RadioSlices.slice(modelData)
                    compact: bar.compact
                    Layout.preferredWidth: chips.cell
                    Layout.preferredHeight: bar.chipCellHeight
                }
            }
        }
    }

    // Mirrored: a pair's main face (and the first bar column) at the outer
    // edge, as on the left.
    GridLayout {
        id: rightMeters
        Layout.alignment: Qt.AlignTop
        flow: bar.rightPair ? GridLayout.LeftToRight : GridLayout.TopToBottom
        columns: bar.rightPair ? bar.rightFaces : Math.max(1, bar.rightBarColumns)
        rows: bar.rightPair ? 1 : (bar.rightStack ? 2 : 1)
        columnSpacing: 4
        rowSpacing: 4
        layoutDirection: bar.rightPair || bar.rightBarColumns > 1 ? Qt.RightToLeft : Qt.LeftToRight
        Repeater {
            model: 4
            delegate: MeterBadge {
                required property int index
                objectName: index === 0 ? "meterRight" : "meterRight" + (index + 1)
                side: index === 0 ? "right" : "right" + (index + 1)
                visible: index < Math.max(1, bar.rightCount)
                shownCount: bar.rightCount
                dialHeight: bar.rowHeight - 8
                fillHeight: bar.rowHeight - 8
                maxWidth: bar.rightFaceWidth
                barMaxWidth: bar.rightBarWidth
                analogRoom: index === 0 ? !bar.isFaces(Engine.meterStyleRight) || bar.rightPair : bar.rightPair
                barHeight: index === 0 && !bar.rightStack ? bar.singleBarHeight : bar.stackBarHeight
            }
        }
    }
}
