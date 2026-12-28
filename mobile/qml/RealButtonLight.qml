import QtQuick
import AetherMobile

// AppButton's light in the real look (roadmap 566, 574): a raised key, one
// pressed down, or one lit; the Maestro's with its rim. Loaded into the
// button's face.
Item {
    id: light
    readonly property var control: parent && parent.parent ? parent.parent.parent : null
    readonly property bool lit: control ? control.checked : false
    readonly property bool down: control ? control.down : false
    readonly property string pic: (Theme.rim ? "rim" : "key") + (lit ? (down ? "-lit-down" : "-lit") : down ? "-down" : "-up")
    readonly property int pad: Theme.rim ? 8 : 6
    readonly property int edge: Theme.rim ? 44 : 40
    readonly property bool full: false
    RealLightPicture { anchors.fill: parent }
}
