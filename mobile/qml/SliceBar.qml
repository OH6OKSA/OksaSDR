import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The slice row: the two selectable meters at its ends and the slice chips
// between them, two side by side (four slices make 2 x 2, also on an
// iPhone). A chip ("A 14.100 USB" with a red TX tag on the transmit slice)
// selects on tap; press and hold opens make-TX / close. "+ Slice" and
// "+ Pan" are at the bottom right of the waterfall.
RowLayout {
    id: bar
    spacing: Theme.spacing / 2
    property bool compact: false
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
    readonly property real chipMaxWidth: Theme.phoneLayout ? 140 : 210
    // Room for each meter, analog or bars: what the chip columns in use
    // leave. From the column the row sits in: the row's own width is the
    // layout's output.
    // The first two slices one over the other, the third and fourth beside
    // them (the user, 2026-12-04): one chip column for one or two slices,
    // so the meters keep their width when a second slice opens; upright and
    // on its side alike.
    readonly property int chipColumns: Engine.slices.length > 2 ? 2 : 1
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
        if (style === "analog") return face >= 44 ? face + 8 : bar1
        if (style === "two") return two
        if (style === "analog2") {
            const pairFace = Math.min(dialHeight, ((meterRoom(1, 2 * 240 + 4) - 4) / 2 - 8) / 1.6)
            return pairFace >= 60 ? pairFace + 8 : two
        }
        return bar1
    }
    readonly property real meterRowHeight: Math.max(naturalHeight(Engine.meterStyleLeft),
                                                    naturalHeight(Engine.meterStyleRight))
    readonly property int chipRows: Math.max(1, Math.min(2, Engine.slices.length))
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
    readonly property bool leftPair: Engine.meterStyleLeft === "analog2" && pairFits
    readonly property bool rightPair: Engine.meterStyleRight === "analog2" && pairFits
    readonly property bool leftStack: Engine.meterStyleLeft === "two" || Engine.meterStyleLeft === "analog2" && !pairFits
    readonly property bool rightStack: Engine.meterStyleRight === "two" || Engine.meterStyleRight === "analog2" && !pairFits

    // A meter in the two-bar style is two bars, one over the other, within
    // the dial's height (three or four readings at once: e.g. SWR and Mic
    // at the left, Power at the right, in transmit). One bar uses the
    // dial's height up to what its scale needs.
    readonly property real stackBarHeight: Math.max(22, (bar.rowDial - 4) / 2 - 8)
    readonly property real singleBarHeight: Math.max(22, Math.min(bar.rowDial - 8, 52))
    GridLayout {
        id: leftMeters
        Layout.alignment: Qt.AlignTop
        columns: bar.leftPair ? 2 : 1
        columnSpacing: 4
        rowSpacing: 4
        MeterBadge {
            objectName: "meterLeft"
            side: "left"
            dialHeight: bar.rowHeight - 8
            fillHeight: bar.rowHeight - 8
            maxWidth: bar.leftPair ? bar.pairMaxWidth : bar.meterMaxWidth
            barMaxWidth: bar.leftPair ? bar.pairMaxWidth : bar.barMaxWidth
            analogRoom: Engine.meterStyleLeft !== "analog2" || bar.leftPair
            barHeight: bar.leftStack ? bar.stackBarHeight : bar.singleBarHeight
        }
        MeterBadge {
            objectName: "meterLeft2"
            side: "left2"
            visible: bar.leftStack || bar.leftPair
            dialHeight: bar.rowHeight - 8
            fillHeight: bar.rowHeight - 8
            maxWidth: bar.leftPair ? bar.pairMaxWidth : bar.meterMaxWidth
            barMaxWidth: bar.leftPair ? bar.pairMaxWidth : bar.barMaxWidth
            analogRoom: bar.leftPair
            barHeight: bar.stackBarHeight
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
                model: Engine.sliceIds
                delegate: SliceChip {
                    required property var modelData
                    slice: Engine.slices.find(s => s.id === modelData) || ({})
                    compact: bar.compact
                    Layout.preferredWidth: chips.cell
                    Layout.preferredHeight: bar.chipCellHeight
                }
            }
        }
    }

    // Mirrored: a pair's main face at the outer edge, as on the left.
    GridLayout {
        id: rightMeters
        Layout.alignment: Qt.AlignTop
        columns: bar.rightPair ? 2 : 1
        columnSpacing: 4
        rowSpacing: 4
        layoutDirection: bar.rightPair ? Qt.RightToLeft : Qt.LeftToRight
        MeterBadge {
            objectName: "meterRight"
            side: "right"
            dialHeight: bar.rowHeight - 8
            fillHeight: bar.rowHeight - 8
            maxWidth: bar.rightPair ? bar.pairMaxWidth : bar.meterMaxWidth
            barMaxWidth: bar.rightPair ? bar.pairMaxWidth : bar.barMaxWidth
            analogRoom: Engine.meterStyleRight !== "analog2" || bar.rightPair
            barHeight: bar.rightStack ? bar.stackBarHeight : bar.singleBarHeight
        }
        MeterBadge {
            objectName: "meterRight2"
            side: "right2"
            visible: bar.rightStack || bar.rightPair
            dialHeight: bar.rowHeight - 8
            fillHeight: bar.rowHeight - 8
            maxWidth: bar.rightPair ? bar.pairMaxWidth : bar.meterMaxWidth
            barMaxWidth: bar.rightPair ? bar.pairMaxWidth : bar.barMaxWidth
            analogRoom: bar.rightPair
            barHeight: bar.stackBarHeight
        }
    }
}
