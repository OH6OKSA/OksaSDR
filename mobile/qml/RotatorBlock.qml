import QtQuick
import QtQuick.Layouts
import AetherMobile

// The rotator as a block of an own layout (roadmap 184). Large, it has all
// that the panel has. Small, the compass and the heading, and a tap opens the
// panel; while the antenna turns, STOP takes the heading's place where both do
// not fit (the needle still shows it).
Item {
    id: rb
    signal opened()
    readonly property var r: Engine.rotator
    readonly property bool turning: !!r.moving || (r.target !== undefined && r.target >= 0)
    readonly property bool beside: width >= 430 && height >= 210
    readonly property bool full: !!r.set && (beside || (width >= 230 && height >= 400))
    function deg(v) { return (Math.round(v) % 360) + "°" }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.surfaceRaised
        RealPaint {}
    }
    Loader {
        active: rb.full
        anchors.fill: parent
        anchors.margins: 8
        sourceComponent: PopupScroll {
            RotatorBody {
                Layout.fillWidth: true
                side: rb.beside
                // What the other rows leave: about 200 under the compass, and the
                // favourites' row.
                dialSize: rb.beside ? Math.min(rb.height - 24 - (Engine.rotators.length > 1 ? Theme.touchTarget : 0), Math.max(rb.width * 0.42, rb.width - 260))
                                    : Math.max(140, Math.min(rb.width - 24, rb.height - 250 - (Engine.rotators.length > 1 ? Theme.touchTarget : 0)
                                                                  - (favourites.length > 0 ? 46 : 0)))
            }
        }
    }

    Item {
        id: small
        objectName: "rotatorBlock"
        visible: !rb.full
        anchors.fill: parent
        anchors.margins: 4
        // One over the other in a tall block.
        readonly property bool upright: height > width * 0.9 && height >= 70
        readonly property bool stopNow: rb.turning && rb.r.canStop !== false
        // Room for the heading and STOP both.
        readonly property bool both: upright ? height - dial.height >= 64 : width - dial.width - 10 >= 118
        readonly property real restX: upright ? 0 : dial.width + 6
        readonly property real restY: upright ? dial.height + 4 : 0
        readonly property real restW: width - restX
        readonly property real restH: height - restY
        MouseArea {
            id: area
            anchors.fill: parent
            onClicked: rb.opened()
        }
        RotatorCompass {
            id: dial
            width: small.upright ? Math.min(small.width, small.height * 0.62) : Math.min(small.height, small.width * 0.5)
            height: width
            x: small.upright ? (small.width - width) / 2 : 0
            y: small.upright ? 0 : (small.height - height) / 2
            known: !!rb.r.known
            heading: rb.r.heading || 0
            target: rb.r.target === undefined ? -1 : rb.r.target
            moving: !!rb.r.moving
            from: rb.r.from || 0
            to: rb.r.to || 0
        }
        Text {
            objectName: "rotatorBlockHeading"
            visible: !small.stopNow || small.both
            x: small.restX
            y: small.restY
            width: small.stopNow && !small.upright ? small.restW - 62 : small.restW
            height: small.stopNow && small.upright ? small.restH - 34 : small.restH
            text: !rb.r.set ? qsTr("No rotator") : !rb.r.known ? "–°"
                  : rb.deg(rb.r.heading) + (rb.r.target >= 0 && small.both ? " → " + rb.deg(rb.r.target) : "")
            color: rb.r.fault || rb.r.link === "lost" ? Theme.transmitTag : rb.turning ? Theme.warning : Theme.text
            font.bold: true
            font.pixelSize: Math.max(12, Math.min(30, small.upright ? small.restH * 0.7 : small.restH * 0.5))
            fontSizeMode: Text.Fit
            minimumPixelSize: 9
            horizontalAlignment: small.upright ? Text.AlignHCenter : Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
        AppButton {
            id: stopKey
            objectName: "rotatorBlockStop"
            visible: small.stopNow
            x: !small.upright && small.both ? small.width - 58 : small.restX
            y: small.upright && small.both ? small.height - 32 : small.restY
            width: small.width - x
            height: small.height - y
            text: qsTr("STOP")
            fitText: true
            font.bold: true
            focusPolicy: Qt.NoFocus
            contentItem: Text {
                text: stopKey.text; font: stopKey.font; color: "white"
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                fontSizeMode: Text.Fit; minimumPixelSize: 8
            }
            background: Rectangle {
                radius: Theme.radius
                color: stopKey.down ? "#7a1018" : "#c62828"
                // Raised as the other keys in the Real 3D skin.
                Loader { anchors.fill: parent; active: Theme.real; source: "RealButtonLight.qml" }
            }
            Accessible.name: qsTr("Stop the rotator")
            onPressed: Engine.stopRotator()
        }
        Accessible.role: Accessible.Button
        Accessible.name: !rb.r.set ? qsTr("Rotator, none set up")
                         : !rb.r.known ? qsTr("Rotator, heading not known")
                         : rb.r.target >= 0 ? qsTr("Rotator %1 degrees, turning to %2").arg(Math.round(rb.r.heading)).arg(Math.round(rb.r.target))
                         : qsTr("Rotator %1 degrees").arg(Math.round(rb.r.heading))
        Accessible.onPressAction: rb.opened()
    }
}
