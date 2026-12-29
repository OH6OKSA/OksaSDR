import QtQuick
import AetherMobile

// The antenna's heading on the display, beside RF GAIN and of its size
// (roadmap 184); only with a rotator set up. A tap opens the rotator. While
// it turns, STOP is beside it: one press, without opening anything.
Row {
    id: tag
    readonly property var r: Engine.rotator
    readonly property bool turning: !!r.moving || (r.target !== undefined && r.target >= 0)
    property real itemHeight: 32
    property real cover: 0.9   // 1 where it lies over other text
    signal opened()
    function deg(v) { return (Math.round(v) % 360) + "°" }
    property bool elsewhere: false
    visible: !!r.set && !elsewhere
    layoutDirection: Qt.RightToLeft
    spacing: 4
    Rectangle {
        objectName: "rotatorLabel"
        width: words.implicitWidth + dial.width + 16
        height: tag.itemHeight
        radius: 4
        color: area.pressed ? Theme.dark.surfaceRaised : Theme.dark.surface
        opacity: tag.cover
        RotatorCompass {
            id: dial
            x: 5
            anchors.verticalCenter: parent.verticalCenter
            width: parent.height - 8; height: width
            known: !!tag.r.known
            heading: tag.r.heading || 0
            target: tag.r.target === undefined ? -1 : tag.r.target
            moving: !!tag.r.moving
            from: tag.r.from || 0
            to: tag.r.to || 0
        }
        Text {
            id: words
            anchors.left: dial.right
            anchors.leftMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            text: !tag.r.known ? "–°" : tag.deg(tag.r.heading) + (tag.r.target >= 0 ? " → " + tag.deg(tag.r.target) : "")
            color: tag.r.fault || tag.r.link === "lost" ? Theme.dark.transmitTag : tag.turning ? Theme.dark.warning : Theme.dark.text
            font.pixelSize: Theme.buttonFont
            font.bold: true
        }
        MouseArea {
            id: area
            anchors.fill: parent
            anchors.margins: -6
            onClicked: tag.opened()
        }
        Accessible.role: Accessible.Button
        Accessible.name: !tag.r.known ? qsTr("Rotator, heading not known")
                         : tag.r.target >= 0 ? qsTr("Rotator %1 degrees, turning to %2").arg(Math.round(tag.r.heading)).arg(Math.round(tag.r.target))
                         : qsTr("Rotator %1 degrees").arg(Math.round(tag.r.heading))
        Accessible.onPressAction: tag.opened()
    }
    Rectangle {
        objectName: "rotatorStopQuick"
        visible: tag.turning && tag.r.canStop !== false
        width: stopWord.implicitWidth + 20
        height: tag.itemHeight
        radius: 4
        color: stopArea.pressed ? "#7a1018" : "#c62828"
        Text { id: stopWord; anchors.centerIn: parent; text: qsTr("STOP"); color: "white"; font.pixelSize: Theme.buttonFont; font.bold: true }
        MouseArea { id: stopArea; anchors.fill: parent; anchors.margins: -6; onPressed: Engine.stopRotator() }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Stop the rotator")
        Accessible.onPressAction: Engine.stopRotator()
    }
}
