import QtQuick
import AetherMobile

// The live translation on the page (roadmap 585): what a station says in
// another language, as English text. Over the waterfall's foot
// (PanadapterView.qml), or a block of an own layout, which it fills. The
// display's own colours, dark in the light theme too. × turns it off; a press
// and hold opens its settings. A tap on it goes no further, one beside it is
// the display's as ever.
Rectangle {
    id: box
    objectName: "captionBox"
    readonly property var t: Engine.translation
    property bool block: false
    // The height there is for it, over the waterfall.
    property real room: 200
    readonly property real pad: room < 60 ? 4 : 8
    // In a block with no translation on: what it is, and the way to it.
    readonly property bool idle: !t.shown
    implicitHeight: Math.min(room, Math.max(36, words.wanted + 2 * pad))
    radius: Theme.radius
    color: block ? Theme.dark.background : "#cc0f1419"
    border.color: Theme.dark.surfaceRaised
    border.width: 1

    // The recogniser runs only while a view of its text is in sight.
    property bool seen: false
    function tell(inSight) {
        if (inSight === seen || !t) return
        seen = inSight
        t.view(inSight)
    }
    onVisibleChanged: tell(visible)
    Component.onCompleted: tell(visible)
    Component.onDestruction: tell(false)

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        // Else a drag begun here would tune.
        preventStealing: true
        onClicked: if (box.idle) Engine.openSetup(3)
        onPressAndHold: Engine.openSetup(3)
    }
    CaptionText {
        id: words
        objectName: "captionText"
        visible: !box.idle
        // Two rows before large letters, where the waterfall is low.
        px: {
            const wanted = Theme.px(box.width < 340 ? 14 : 16)
            const two = Math.floor(((box.block ? box.height : box.room) - 2 * box.pad) / 2 / 1.25)
            return Math.max(Math.min(13, wanted), Math.min(wanted, two))
        }
        rows: box.block ? Math.max(1, Math.floor((box.height - 2 * box.pad) / rowHeight))
                        : Math.max(1, Math.min(box.t.rows, Math.floor((box.room - 2 * box.pad) / rowHeight)))
        x: 10
        width: Math.max(40, tag.x - 8 - x)
        height: Math.min(wanted, box.height - 2 * box.pad)
        y: box.block ? box.height - box.pad - height : Math.round((box.height - height) / 2)
    }
    Text {
        anchors.fill: parent
        anchors.margins: 8
        visible: box.idle
        text: box.t.language.length === 0 ? qsTr("Live translation is off. Tap for its settings.")
                                          : qsTr("Live translation: in the voice modes (USB, LSB, AM, FM).")
        color: Theme.dark.textDim
        font.pixelSize: Theme.px(14)
        wrapMode: Text.Wrap
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    Text {
        id: tag
        visible: !box.idle
        anchors.right: closer.left
        y: box.pad
        height: words.rowHeight
        text: box.t.languageName
        color: Theme.dark.accent
        font.pixelSize: Theme.px(12)
        verticalAlignment: Text.AlignVCenter
    }
    MouseArea {
        id: closer
        objectName: "captionOff"
        visible: box.t.language.length > 0
        anchors.right: parent.right
        width: 40
        height: Math.min(44, box.height)
        preventStealing: true
        onClicked: box.t.language = ""
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Turn the live translation off")
        Accessible.onPressAction: box.t.language = ""
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: box.pad
            height: words.rowHeight
            text: "×"
            color: closer.pressed ? Theme.dark.accent : Theme.dark.text
            font.pixelSize: Theme.px(22)
            verticalAlignment: Text.AlignVCenter
        }
    }
    Accessible.role: Accessible.StaticText
    Accessible.name: box.idle ? qsTr("Live translation, off") : qsTr("Live translation, %1: %2").arg(t.languageName).arg(words.latest)
}
