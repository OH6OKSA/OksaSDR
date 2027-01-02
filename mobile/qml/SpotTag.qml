import QtQuick
import AetherMobile

// A spot's tag as the display draws it (PanadapterView) and as Setup › Spots
// shows it beside its words (issue 39): one drawing, so that the samples
// cannot come to look another way than the spots. No tap of its own.
Item {
    id: tag
    // As Engine.spots gives one; what is missing is none.
    required property var spot
    // On a page: over a dark ground of its own. The fill lets some of what is
    // behind through, and on a light page the text was hard to read.
    property bool solid: false
    // The line down to the spot's frequency.
    property bool pointer: true
    implicitWidth: widthOf(spot.call)
    implicitHeight: 20

    readonly property color ground: "#0f1419"

    function widthOf(call) { return call.length * 7.5 + 12 }
    // WCAG's relative luminance, and the contrast of two colours.
    function luminance(c) {
        const lin = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b)
    }
    function contrast(a, b) {
        const la = luminance(a), lb = luminance(b)
        return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
    }
    // Dark or light text, whichever reads better on a fill of any colour
    // (WCAG's contrast; the two meet at a luminance of about 0.19).
    function textOn(fill) { return luminance(fill) > 0.19 ? "#10161c" : "#ffffff" }
    // A spot's own colour, or the cluster tan when it has none (a spot from
    // another program can come with a transparent one).
    function spotColor(c) {
        return !c || c.length < 7 || c.toUpperCase().startsWith("#00") ? "#D2B48C" : c
    }
    // A station worked before steps back, but its call stays readable: 4.5 to
    // 1 on the dark tag, whatever colour the user chose (issue 39).
    function fainter(c) {
        for (let a = 0.65; a < 1; a += 0.05) {
            const f = Qt.rgba(ground.r + (c.r - ground.r) * a, ground.g + (c.g - ground.g) * a, ground.b + (c.b - ground.b) * a, 1)
            if (contrast(f, ground) >= 4.5) return f
        }
        return c
    }

    // Roadmap 274 (the user chose the filled tag): an activator in a
    // park not hunted yet, the tag filled in the spot's colour.
    readonly property bool newPark: !!spot.newPark
    // By my log, one not needed has a neutral colour, not its source's, and a
    // park's the one the user chose for its program.
    readonly property bool plain: !!spot.plainColor
    readonly property color fullColor: plain ? spot.plainColor : spotColor(spot.color)
    // Roadmap 555 (issue 33): a DXCC needed, 2 a new one, 1 new on the
    // band, 3 new there in the spot's mode (issue 43); 0 not needed, not
    // known, or coloured by source (Setup › Spots).
    readonly property int need: spot.need || 0
    readonly property color tagColor: spot.faint ? fainter(fullColor) : fullColor
    // A spot's own background (a logging program's status colour) over
    // the dark tag, by its own opacity; a new park's fill goes first,
    // and a needed DXCC's before both.
    readonly property color tagFill: need > 0 ? spot.needColor
                                     : newPark ? tagColor
                                     : spot.background ? Qt.tint("#d90f1419", spot.background)
                                     : "#d90f1419"
    // A dark blue is hardly seen on the dark display without a light
    // border; a park program's spot keeps its own colour there.
    readonly property color outline: need > 0 && !spot.parkOutline ? "#ffffff" : tagColor
    // Issue 39: a needed DXCC in a park not hunted yet.
    readonly property bool strip: need > 0 && newPark && !!spot.parkColor

    Rectangle {
        visible: tag.solid
        anchors.fill: parent
        radius: 4
        color: tag.ground
    }
    Rectangle {
        anchors.fill: parent
        radius: 4
        color: tag.tagFill
        border.color: tag.outline
        border.width: 1
    }
    Rectangle {
        visible: tag.strip
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 4
        bottomLeftRadius: 4
        bottomRightRadius: 4
        color: tag.strip ? tag.spot.parkColor : "transparent"
    }
    Text {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: tag.strip ? -1 : 0
        text: tag.spot.call
        textFormat: Text.PlainText
        color: tag.need > 0 ? tag.textOn(tag.tagFill)
             : tag.newPark ? (tag.plain ? tag.textOn(tag.tagFill) : "#10161c") : tag.tagColor
        font.pixelSize: 11
        font.bold: true
    }
    // Points at the spot's frequency.
    Rectangle {
        visible: tag.pointer
        x: parent.width / 2 - 0.5
        y: parent.height
        width: 1
        height: 5
        color: tag.outline
    }
    // Issue 39: on the top left corner, so the tag does not get wider: a ring,
    // worked on this band; a dot, confirmed on it. A dark edge keeps them
    // clear of a fill of any colour.
    Rectangle {
        visible: tag.spot.mark > 0
        x: 3 - width / 2
        y: 2.5 - height / 2
        width: 9
        height: 9
        radius: 4.5
        color: tag.ground
        Rectangle {
            anchors.centerIn: parent
            width: 7
            height: 7
            radius: 3.5
            readonly property color shown: tag.spot.markColor || "transparent"
            color: tag.spot.mark === 2 ? shown : "transparent"
            border.color: shown
            border.width: 1.5
        }
    }
    // Issue 50: on the other corner, a station that has not uploaded to LoTW
    // lately, on a needed DXCC. The same dark edge. Turned rectangles, cut to
    // the corner: a Shape left copies of itself outside a scrolled page where
    // Qt draws without the graphics card.
    component Corner: Item {
        id: corner
        property color fill
        height: width
        clip: true
        Rectangle {
            // Its lower edge on the diagonal, the rest of it over that.
            width: corner.width * 1.5
            height: corner.width
            y: -height
            transformOrigin: Item.BottomLeft
            rotation: 45
            antialiasing: true
            color: corner.fill
        }
    }
    Loader {
        active: !!tag.spot.lotwMark
        x: parent.width - 10
        y: -1
        sourceComponent: Corner {
            width: 11
            fill: tag.ground
            Corner { x: 3; y: 1; width: 7; fill: tag.spot.lotwColor || "transparent" }
        }
    }
}
