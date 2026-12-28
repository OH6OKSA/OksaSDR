import QtQuick
import QtQml
import AetherMobile

// A drop-down list's face in the real look, over the style's square one: its
// corners take the panel's colour.
Rectangle {
    id: face
    readonly property var of: parent ? parent.of : null
    readonly property bool down: of ? of.down : false
    color: Theme.surface
    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: face.down ? Theme.buttonFaceDown : Theme.buttonFace
        RealLight { pic: face.down ? "key-down" : "key-up" }
    }
    // Its name and arrow in the key's own colour (the style's follow the
    // system's palette, dark on the Maestro's black in the light theme).
    Binding { target: face.of ? face.of.contentItem : null; property: "color"; value: Theme.buttonText }
    Binding { target: face.of ? face.of.indicator : null; property: "color"; value: Theme.buttonText }
}
