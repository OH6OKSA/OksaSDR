import QtQuick
import AetherMobile

// A VFO knob on the screen (roadmap 289, Peter W2JV: tuning in the car on an
// iPhone, one finger). A finger turns it around its centre: every 18° (20
// detents a turn) is one tuning step, clockwise up, with the step's haptic
// tick, as a radio's knob. The dimple turns with the finger.
Item {
    id: knob
    objectName: "vfoKnob"
    readonly property real size: Math.min(width, height)
    readonly property real detentDeg: 18
    // The centre's text (Big buttons: the tuning step).
    property string label: "VFO"
    // Roadmap 455: a knob for one slice by its letter (the Maestro's VFO B),
    // whichever slice is active; its centre tapped is Menu / Clr. Empty:
    // the active slice, as before.
    property string sliceLetter: ""
    property bool turned: false
    // The KX3's OFS / B (566 b): the caller does the turning, a tap and a hold.
    property bool own: false
    property bool didHold: false
    signal stepped(int steps)
    signal tapped()
    signal heldDown()
    Timer { id: ownHold; interval: 600; onTriggered: if (!knob.turned) { knob.didHold = true; knob.heldDown(); Engine.haptic("step") } }
    function tune(steps) {
        ownHold.stop()
        if (own) { stepped(steps); return }
        if (sliceLetter.length > 0) Engine.tuneSliceSteps(sliceLetter, steps)
        else Engine.tuneBySteps(steps)
    }
    property real angle: 0          // the dimple, degrees, 0 at the top
    property real pending: 0        // degrees turned not yet a step
    property real lastDeg: 0
    Accessible.role: Accessible.Dial
    Accessible.name: qsTr("VFO knob")
    Accessible.description: qsTr("Turn to tune one step a click")
    Accessible.onIncreaseAction: knob.tune(1)
    Accessible.onDecreaseAction: knob.tune(-1)

    function degAt(x, y) {
        return Math.atan2(x - width / 2, -(y - height / 2)) * 180 / Math.PI
    }

    // The real look's knob (roadmap 566), in place of the simple one.
    Loader {
        anchors.fill: parent
        active: Theme.real
        source: "RealVfoFace.qml"
        readonly property Item of: knob
    }
    Rectangle {
        id: face
        visible: !Theme.real
        anchors.centerIn: parent
        width: knob.size
        height: knob.size
        radius: width / 2
        color: Theme.surfaceRaised
        border.color: Theme.light ? "#9aa6b2" : "#3a4550"
        border.width: 2
        // The detents' marks around the rim.
        Repeater {
            model: 20
            Rectangle {
                required property int index
                width: 2
                height: knob.size * 0.06
                color: Theme.textDim
                x: face.width / 2 - 1
                y: knob.size * 0.03
                transform: Rotation { origin.x: 1; origin.y: face.height / 2 - knob.size * 0.03; angle: index * 18 }
            }
        }
        // The finger's dimple, turning with the knob.
        Item {
            anchors.fill: parent
            rotation: knob.angle
            Rectangle {
                width: knob.size * 0.2
                height: width
                radius: width / 2
                x: (face.width - width) / 2
                y: knob.size * 0.12
                color: Theme.background
                border.color: Theme.accent
                border.width: 2
            }
        }
        Text {
            anchors.centerIn: parent
            text: knob.label
            color: Theme.textDim
            font.pixelSize: knob.size * 0.11
            font.bold: true
        }
    }
    KnobWheel {
        middleX: knob.width / 2
        middleY: knob.height / 2
        radius: knob.size / 2
        onTurned: (steps) => {
            knob.angle += steps * knob.detentDeg
            knob.tune(steps)
        }
    }
    MouseArea {
        anchors.fill: parent
        preventStealing: true
        onPressed: (m) => {
            knob.lastDeg = knob.degAt(m.x, m.y); knob.pending = 0; knob.turned = false; knob.didHold = false
            if (knob.own) ownHold.start()
        }
        onCanceled: ownHold.stop()
        onReleased: {
            ownHold.stop()
            if (knob.own) { if (!knob.turned && !knob.didHold) knob.tapped() }
            else if (!knob.turned && knob.sliceLetter.length > 0) Engine.maestroPress(knob.sliceLetter, "vfo", false)
        }
        onPositionChanged: (m) => {
            const d = knob.degAt(m.x, m.y)
            let delta = d - knob.lastDeg
            if (delta > 180) delta -= 360
            if (delta < -180) delta += 360
            knob.lastDeg = d
            knob.angle += delta
            knob.pending += delta
            while (knob.pending >= knob.detentDeg) {
                knob.pending -= knob.detentDeg
                knob.turned = true
                knob.tune(1)
                Engine.haptic("step")
            }
            while (knob.pending <= -knob.detentDeg) {
                knob.pending += knob.detentDeg
                knob.turned = true
                knob.tune(-1)
                Engine.haptic("step")
            }
        }
    }
}
