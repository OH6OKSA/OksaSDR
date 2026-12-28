import QtQuick
import AetherMobile

// The real look's fine paint over a panel's colour, and on a plate (the
// Controls, Setup, a dialog) an edge that catches the light. An empty Loader
// in the simple look; laid inside the rectangle it paints.
Loader {
    property bool plate: true
    anchors.fill: parent
    active: Theme.real
    source: "RealPaintPicture.qml"
}
