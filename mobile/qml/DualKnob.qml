import QtQuick
import AetherMobile

// Roadmap 455: a concentric knob as the Maestro's (its user guide, 33.3-33.5):
// a finger on the outer ring turns the outer control, inside it the inner
// one, a detent every 15°, clockwise up; the centre pressed without turning
// is a press (held half a second, a hold). The labels as on the Maestro's
// panel: inner - outer above, the press under.
Item {
    id: dk
    property string innerLabel: ""
    property string outerLabel: ""
    property string pressLabel: ""
    // The slice's letter (or TX) in the inner knob's centre, so the labels
    // above stay as short as the Maestro's.
    property string centreText: ""
    // What turning shows for a moment (the Maestro's pop-up).
    property string valueText: ""
    // No slice to turn (real look, which dims itself: seen through, its ring
    // would show in the knob on it).
    property bool dimmed: false
    signal innerTurned(int steps)
    signal outerTurned(int steps)
    signal pressed()
    signal held()

    // The panel prints them (the KX3's, Kx3Plate).
    property bool printed: false
    readonly property real labelH: printed ? -2 : 13
    // The names as printed on the panel (real look).
    readonly property color realText: Theme.lcd ? "#ffffff" : Theme.light ? "#26303a" : "#b9c4ce"
    readonly property real size: Math.max(20, Math.min(width, height - 2 * labelH - 4))
    readonly property real detentDeg: 15
    property real innerAngle: 0
    property real outerAngle: 0
    property real pending: 0
    property real lastDeg: 0
    property bool onOuter: false
    property bool turned: false
    property bool didHold: false

    Accessible.role: Accessible.Dial
    Accessible.name: innerLabel + " / " + outerLabel
    Accessible.description: qsTr("Turn the outer ring for %1, inside it for %2; press for %3").arg(outerLabel).arg(innerLabel).arg(pressLabel)
    Accessible.onIncreaseAction: dk.innerTurned(1)
    Accessible.onDecreaseAction: dk.innerTurned(-1)
    Accessible.onPressAction: dk.pressed()

    function degAt(x, y) {
        return Math.atan2(x - face.x - face.width / 2, -(y - face.y - face.height / 2)) * 180 / Math.PI
    }

    Text {
        id: topLine
        visible: !dk.printed
        anchors.horizontalCenter: parent.horizontalCenter
        y: 0
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: dk.innerLabel + " ◉ " + dk.outerLabel
        color: Theme.real ? dk.realText : Theme.textDim
        opacity: dk.dimmed ? 0.45 : 1
        font.pixelSize: Theme.px(11)
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 8
    }
    Rectangle {
        id: face
        anchors.horizontalCenter: parent.horizontalCenter
        y: dk.labelH + 2
        width: dk.size
        height: dk.size
        radius: width / 2
        color: Theme.real ? "transparent" : Theme.surfaceRaised
        border.color: Theme.light ? "#9aa6b2" : "#3a4550"
        border.width: Theme.real ? 0 : 2
        // The real look's ring and knob (roadmap 566), in place of these.
        Loader {
            anchors.fill: parent
            active: Theme.real
            source: "RealDualFace.qml"
            readonly property Item of: dk
        }
        // The outer ring's mark.
        Item {
            visible: !Theme.real
            anchors.fill: parent
            rotation: dk.outerAngle
            Rectangle { width: 3; height: dk.size * 0.14; radius: 1; color: Theme.textDim; x: parent.width / 2 - 1.5; y: 3 }
        }
        // The inner knob and its mark.
        Rectangle {
            id: inner
            visible: !Theme.real
            anchors.centerIn: parent
            // In the real look the ring is wider than on the radio, for a
            // finger (the user, 2026-12-27).
            width: dk.size * (Theme.real ? 0.5 : 0.58)
            height: width
            radius: width / 2
            color: Theme.background
            border.color: Theme.light ? "#9aa6b2" : "#4a5662"
            border.width: 2
            Item {
                anchors.fill: parent
                rotation: dk.innerAngle
                Rectangle { width: 3; height: inner.height * 0.3; radius: 1; color: Theme.accent; x: parent.width / 2 - 1.5; y: 3 }
            }
            Text {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: inner.height * 0.08
                text: dk.centreText
                color: Theme.textDim
                font.pixelSize: Math.max(9, inner.height * 0.3)
                font.bold: true
            }
        }
        // The value while turning.
        Rectangle {
            visible: valueTimer.running && dk.valueText.length > 0
            anchors.centerIn: parent
            width: valueLabel.implicitWidth + 10
            height: valueLabel.implicitHeight + 4
            radius: 4
            color: Theme.surface
            border.color: Theme.accent
            Text { id: valueLabel; anchors.centerIn: parent; text: dk.valueText; color: Theme.text; font.pixelSize: 12; font.bold: true }
        }
    }
    Text {
        visible: !dk.printed
        anchors.horizontalCenter: parent.horizontalCenter
        y: face.y + face.height + 2
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: dk.pressLabel
        color: Theme.real ? dk.realText : Theme.textDim
        opacity: dk.dimmed ? 0.45 : 1
        font.pixelSize: Theme.px(11)
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 8
    }
    Timer { id: valueTimer; interval: 1500 }
    Timer {
        id: holdTimer
        interval: 500
        onTriggered: if (!dk.turned) { dk.didHold = true; dk.held(); Engine.haptic("step") }
    }
    KnobWheel {
        middleX: face.x + face.width / 2
        middleY: face.y + face.height / 2
        radius: face.width / 2
        innerRadius: inner.width / 2
        onTurned: (steps, ring) => {
            if (ring) {
                dk.outerAngle += steps * dk.detentDeg
                dk.outerTurned(steps)
            } else {
                dk.innerAngle += steps * dk.detentDeg
                dk.innerTurned(steps)
            }
            valueTimer.restart()
        }
    }
    MouseArea {
        anchors.fill: face
        preventStealing: true
        onPressed: (m) => {
            const dx = m.x - face.width / 2, dy = m.y - face.height / 2
            dk.onOuter = Math.sqrt(dx * dx + dy * dy) > inner.width / 2
            dk.lastDeg = dk.degAt(m.x + face.x, m.y + face.y)
            dk.pending = 0
            dk.turned = false
            dk.didHold = false
            if (!dk.onOuter) holdTimer.start()
        }
        onPositionChanged: (m) => {
            const d = dk.degAt(m.x + face.x, m.y + face.y)
            let delta = d - dk.lastDeg
            if (delta > 180) delta -= 360
            if (delta < -180) delta += 360
            dk.lastDeg = d
            dk.pending += delta
            if (dk.onOuter) dk.outerAngle += delta; else dk.innerAngle += delta
            while (Math.abs(dk.pending) >= dk.detentDeg) {
                const step = dk.pending > 0 ? 1 : -1
                dk.pending -= step * dk.detentDeg
                dk.turned = true
                holdTimer.stop()
                if (dk.onOuter) dk.outerTurned(step); else dk.innerTurned(step)
                valueTimer.restart()
                Engine.haptic("step")
            }
        }
        onReleased: {
            holdTimer.stop()
            if (!dk.turned && !dk.didHold && !dk.onOuter) dk.pressed()
        }
    }
}
