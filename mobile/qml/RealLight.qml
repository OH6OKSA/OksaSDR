import QtQuick
import AetherMobile

// The real look's light and shade over a flat face (a key, a sunken window):
// roadmap 566 and 574. An empty Loader in the simple look, where nothing of
// the real one is loaded; laid inside the face it lights.
Loader {
    // The picture, the shadow round the face in it and its unstretched edge
    // (pixels of the picture, which is drawn at half size), and whether the
    // whole height is one picture (a round key).
    property string pic: "key-up"
    property int pad: 6
    property int edge: 40
    property bool full: false
    anchors.fill: parent
    active: Theme.real
    source: "RealLightPicture.qml"
}
