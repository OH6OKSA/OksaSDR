import QtQuick
import QtQuick.Controls
import AetherMobile

// The app's text field: the platform style's own, and in the real look
// (roadmap 566, 574) a window sunk into the panel, laid between the style's
// field and the text.
TextField {
    id: field
    color: Theme.real ? Theme.text : palette.text
    Loader {
        z: -0.5
        anchors.fill: parent
        active: Theme.real
        source: "RealWell.qml"
        readonly property Item of: field
    }
}
