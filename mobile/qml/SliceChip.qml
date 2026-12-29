import QtQuick
import QtQuick.Controls
import AetherMobile

// One slice's chip ("A 14.100 USB", the red TX tag with the set power on the
// transmit slice): a tap selects it, press and hold opens make-TX / close,
// the tag opens the power slider. Shared by Classic's slice row (SliceBar)
// and an own layout's Slices block (roadmap 116), so both stay the same.
AppButton {
    id: chip
    // The slice (Engine.slices' entry).
    required property var slice
    // Its radio's engine: this page's, or with two radios the other one's
    // (roadmap 413 a), whose page a tap brings into view.
    property var radio: Engine
    readonly property bool here: radio === Engine
    // The radio's name while there are two: in the line where it fits, else
    // under the frequency.
    readonly property string radioText: Engine.other ? chip.radio.radioLabel : ""
    // A phone's row: the mode is beside the frequency already.
    property bool compact: false

    objectName: "sliceChip" + chip.slice.letter
    // The slice is found by its id (338): for a moment after a slice goes
    // or comes (a band change), its entry is missing and the chip holds an
    // empty stand-in: every read below copes with that (beta 137's logs
    // showed "Unable to assign [undefined] to bool" and a TypeError here).
    checked: chip.here && !!chip.slice.active
    leftPadding: 4
    rightPadding: 4
    font.pixelSize: chip.compact ? Math.round(Theme.buttonFont * 0.9) : Theme.buttonFont
    focusPolicy: Qt.NoFocus
    function choose() {
        if (chip.here) Engine.chooseSlice(chip.slice.id)
        else chip.radio.showRadio(chip.slice.id)
    }
    onClicked: choose()
    // The label is drawn below (no text of its own): named here.
    Accessible.name: (chip.radioText ? chip.radioText + ": " : "")
                     + qsTr("Slice %1, %2 kHz, %3%4%5").arg(chip.slice.letter)
                     .arg(((chip.slice.frequency || 0) * 1000).toFixed(3)).arg(chip.slice.mode || "")
                     .arg(chip.slice.tx ? qsTr(", the transmit slice") : "")
                     .arg(chip.slice.offBand ? qsTr(", on another band than its panadapter: not received") : "")
                     + (chip.slice.follows ? qsTr(", follows slice %1").arg(chip.slice.follows) : "")
    // On another band than its panadapter (roadmap 92): an
    // outline in the warning colour, no room taken.
    Rectangle {
        objectName: "sliceOffBand" + chip.slice.letter
        anchors.fill: parent
        visible: !!chip.slice.offBand
        color: "transparent"
        border.color: Theme.warning
        border.width: 2
        radius: Theme.radius
        z: 3
    }
    // Make TX slice and Close slice are on the hold only, which TalkBack
    // and a keyboard cannot give: a screen reader's double tap on the
    // active chip (where a tap selects nothing new) opens them instead.
    Accessible.description: chip.checked ? qsTr("Opens Make TX slice and Close slice")
                                         : qsTr("Makes it the active slice")
    Accessible.onPressAction: chip.checked ? sliceMenu.popup(chip, 0, chip.height) : chip.choose()
    // Under the pressed chip, not at the last pointer position.
    onPressAndHold: sliceMenu.popup(chip, 0, chip.height)
    // The set power in the TX tag (Evgeny R0ACS, roadmap 36): watts on
    // a 100 W radio, a percentage on an Aurora (its 500 W PA), AMP
    // while an amplifier is in Operate (then it is the drive). Where
    // the chip is narrow (two slices on a phone) "100 W" alone, then
    // "TX" over the power in small type (two bars at both meters
    // leave a phone's chips about 90 px: the user's OnePlus), only
    // "TX" last. A tap on the tag opens the power slider.
    readonly property bool ampOperating: chip.radio.ampOperating
    // Roadmap 406 (Ian Gilchrist VK1HF, AU-510: "I actually like seeing the
    // wattage ... 93 percent of 500 watts"; the user chose B): on an Aurora
    // the watts in place of the percentage (both do not fit a chip), 5 W a
    // percent of its 500 W as the log counts them; the TX power popup shows
    // both.
    readonly property string powerText: (chip.radio.rfPowerIsPercent ? Math.round(chip.radio.rfPower * 5) : chip.radio.rfPower) + " W"
                                        + (ampOperating ? " AMP" : "")
    // Roadmap 281: Keep TX on the TX slice draws a lock in the tag; roadmap
    // 282: the slice this one follows, "←B". With either the chip takes two
    // lines, on every device alike (Classic is the same everywhere, only
    // scaled; the user, 2026-12-03): the letter and frequency on top, the
    // follow mark and the tag (lock, TX, the power where it fits) under them
    // in small type ("Jos ei mahdu laatikon sisään ... laittaa
    // päällekkäin"). A chip with neither stays as it was.
    readonly property bool kept: !!chip.slice.txKept
    readonly property string followText: chip.slice.follows ? "←" + chip.slice.follows : ""
    readonly property int smallPx: Math.max(9, Math.round(chip.font.pixelSize * 0.68))
    TextMetrics { id: followBig; font.pixelSize: chip.smallPx; font.bold: true; text: chip.followText }
    TextMetrics { id: radioBig; font: chip.font; text: chip.radioText + " " }
    TextMetrics { id: radioSmall; font.pixelSize: chip.smallPx; font.bold: true; text: chip.radioText }
    TextMetrics {
        id: plainLabel
        font: chip.font
        text: (chip.slice.letter || "") + " " + Theme.shortMhz(chip.slice.frequency) + (chip.compact ? "" : " " + (chip.slice.mode || ""))
    }
    TextMetrics { id: plainPower; font.pixelSize: chip.font.pixelSize; font.bold: true; text: chip.powerText }
    readonly property bool radioUnder: chip.radioText.length > 0
        && (chip.kept || chip.followText.length > 0
            || radioBig.advanceWidth + plainLabel.advanceWidth + (chip.slice.tx ? chip.gap + 8 + plainPower.advanceWidth : 0) > chip.availableWidth)
    readonly property bool twoLines: chip.kept || chip.followText.length > 0 || chip.radioUnder
    // Under the frequency it leaves the tag at least "TX".
    readonly property real radioUnderWidth: !chip.radioUnder ? 0
        : Math.min(radioSmall.advanceWidth + 1, chip.availableWidth - (chip.followText ? followBig.advanceWidth + chip.gap : 0)
                                                - (chip.slice.tx ? chip.smallPx * 1.8 + 8 + chip.lockW + chip.gap : 0))
    readonly property int tagPx: chip.twoLines ? chip.smallPx + 1 : chip.font.pixelSize
    // A low button with the radio's name on a second line: the frequency's
    // letters go as small as both lines need, so they never lie over each
    // other.
    readonly property int linePx: !chip.radioUnder ? chip.font.pixelSize
        : Math.max(chip.smallPx, Math.min(chip.font.pixelSize, Math.floor((chip.height - tagFull.height - 2) / 1.18)))
    readonly property int lockW: chip.kept ? Math.round(chip.tagPx * 0.6) + 3 : 0
    readonly property int gap: 5
    // The tag's room: beside the frequency, or the whole second line.
    readonly property real tagRoom: chip.twoLines
        ? chip.availableWidth - (chip.followText ? followBig.advanceWidth + chip.gap : 0) - 8 - chip.lockW
          - (chip.radioUnder ? chip.radioUnderWidth + chip.gap : 0)
        : chip.availableWidth - chipLabel.implicitWidth - chip.gap - 8 - chip.lockW
          - (chip.followText ? followBig.advanceWidth + chip.gap : 0)
    TextMetrics { id: tagFull; font.pixelSize: chip.tagPx; font.bold: true; text: "TX " + chip.powerText }
    TextMetrics { id: tagPower; font.pixelSize: chip.tagPx; font.bold: true; text: chip.powerText }
    readonly property string shortPower: (chip.radio.rfPowerIsPercent ? Math.round(chip.radio.rfPower * 5) : chip.radio.rfPower) + " W"
    TextMetrics { id: tagSmall; font.pixelSize: chip.smallPx; font.bold: true; text: chip.shortPower }
    readonly property string tagStyle: !chip.slice.tx ? ""
        : tagFull.advanceWidth <= chip.tagRoom ? "full"
        : chip.twoLines ? "tx"
        : tagPower.advanceWidth <= chip.tagRoom ? "power"
        : tagSmall.advanceWidth <= chip.tagRoom ? "stacked" : "tx"
    // The red tag: the lock, TX and the set power; its own tap opens the
    // power slider. Beside the frequency or on the second line.
    Component {
        id: txTagComp
        Rectangle {
            objectName: "sliceTxPower" + chip.slice.letter
            width: (chip.tagStyle === "stacked" ? stackedTag.implicitWidth : txText.implicitWidth) + 8 + chip.lockW
            height: (chip.tagStyle === "stacked" ? stackedTag.implicitHeight : txText.implicitHeight) + (chip.twoLines ? 2 : 4)
            radius: 4
            color: Theme.transmitTag
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Transmit power %1").arg(chip.powerText)
                             + (chip.kept ? qsTr(", TX kept on this slice") : "")
            Accessible.description: qsTr("Opens the power slider")
            Accessible.onPressAction: chip.here ? powerPopup.open() : chip.choose()
            // The lock (roadmap 281): a shackle over a body, drawn.
            Item {
                visible: chip.kept
                width: chip.lockW - 3
                height: Math.round(width * 1.3)
                anchors.left: parent.left
                anchors.leftMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                Rectangle {
                    width: Math.round(parent.width * 0.72)
                    height: Math.round(parent.height * 0.6)
                    anchors.horizontalCenter: parent.horizontalCenter
                    radius: width / 2
                    color: "transparent"
                    border.color: "#ffffff"
                    border.width: Math.max(1, Math.round(parent.width * 0.18))
                }
                Rectangle {
                    width: parent.width
                    height: Math.round(parent.height * 0.55)
                    y: parent.height - height
                    radius: 1
                    color: "#ffffff"
                }
            }
            Text {
                id: txText
                Accessible.ignored: true
                visible: chip.tagStyle !== "stacked"
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: chip.lockW / 2
                text: chip.tagStyle === "full" ? "TX " + chip.powerText
                    : chip.tagStyle === "power" ? chip.powerText : "TX"
                font.pixelSize: chip.tagPx
                font.bold: true
                color: "#ffffff"
            }
            Column {
                id: stackedTag
                visible: chip.tagStyle === "stacked"
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: chip.lockW / 2
                spacing: -1
                Text {
                    Accessible.ignored: true
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "TX"
                    font.pixelSize: chip.smallPx
                    font.bold: true
                    color: "#ffffff"
                }
                Text {
                    Accessible.ignored: true
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: chip.shortPower
                    font.pixelSize: chip.smallPx
                    font.bold: true
                    color: "#ffffff"
                }
            }
            // Its own tap, a little larger than the tag; the rest of the
            // chip still selects the slice. On the second line the tag
            // reaches the chip's middle, where a finger lands to select:
            // there a tap on another slice's chip selects it, and on the
            // active one opens the power; a hold opens the slice's menu
            // as anywhere on the chip.
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                anchors.topMargin: chip.twoLines ? 0 : -6
                onClicked: !chip.here || (chip.twoLines && !chip.slice.active) ? chip.choose() : powerPopup.open()
                onPressAndHold: sliceMenu.popup(chip, 0, chip.height)
            }
        }
    }
    contentItem: Item {
        Column {
            anchors.centerIn: parent
            // Two chips over each other on a phone are too low for two whole
            // lines with a radio's name: the lines move closer (their boxes
            // hold empty room), so neither touches the edge.
            spacing: chip.radioUnder ? Math.max(-3, Math.min(2, chip.height - 8 - chip.linePx * 1.18 - tagFull.height - 2)) : 2
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: chip.gap
                Text {
                    id: chipLabel
                    Accessible.ignored: true
                    anchors.verticalCenter: parent.verticalCenter
                    // Compact (phone): the mode is beside the frequency already.
                    text: (chip.slice.letter || "") + (chip.radioText && !chip.radioUnder ? " " + chip.radioText : "")
                          + " " + Theme.shortMhz(chip.slice.frequency)
                          + (chip.compact ? "" : " " + (chip.slice.mode || ""))
                    font.family: chip.font.family
                    font.bold: chip.font.bold
                    font.pixelSize: chip.linePx
                    color: chip.checked ? Theme.buttonTextOn : Theme.buttonText
                }
                Text {
                    Accessible.ignored: true
                    visible: chip.followText.length > 0 && !chip.twoLines
                    anchors.verticalCenter: parent.verticalCenter
                    text: chip.followText
                    font.pixelSize: chip.smallPx
                    font.bold: true
                    color: chip.checked ? Theme.buttonTextOn : Theme.buttonText
                }
                // The transmit slice: a red tag, not just two letters.
                Loader {
                    active: !!chip.slice.tx && !chip.twoLines
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: txTagComp
                }
            }
            Row {
                visible: chip.twoLines
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: chip.gap
                Text {
                    objectName: "sliceRadio" + chip.slice.letter
                    Accessible.ignored: true
                    visible: chip.radioUnder
                    anchors.verticalCenter: parent.verticalCenter
                    width: chip.radioUnderWidth
                    elide: Text.ElideRight
                    text: chip.radioText
                    font.pixelSize: chip.smallPx
                    font.bold: true
                    color: chip.checked ? Theme.buttonTextOn : Theme.buttonText
                }
                Text {
                    Accessible.ignored: true
                    visible: chip.followText.length > 0
                    anchors.verticalCenter: parent.verticalCenter
                    text: chip.followText
                    font.pixelSize: chip.smallPx
                    font.bold: true
                    color: chip.checked ? Theme.buttonTextOn : Theme.buttonText
                }
                Loader {
                    active: !!chip.slice.tx && chip.twoLines
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: txTagComp
                }
            }
        }
    }
    // The power slider under the chip, as on the TX tab.
    SlicePowerPopup {
        id: powerPopup
        objectName: "slicePowerPopup" + chip.slice.letter
        ampOperating: chip.ampOperating
    }
    SliceMenu {
        id: sliceMenu
        slice: chip.slice
        radio: chip.radio
    }
}
