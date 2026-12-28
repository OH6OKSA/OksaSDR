import QtQuick
import AetherMobile

// A knob's grip at an angle: eight pictures of one tooth's turn, so the
// light stays where the lamp is while the teeth go round. `unit` is the
// picture's width against the knob's.
Item {
    id: rk
    property string pic: "knob"
    property int teeth: 44
    property real unit: 1.18
    property real angle: 0
    readonly property int frame: { const t = angle * teeth / 360; return Math.floor((t - Math.floor(t)) * 8) % 8 }
    anchors.centerIn: parent
    width: parent.width * unit
    height: width
    clip: true
    Image {
        width: rk.width * 4
        height: rk.height * 2
        x: -(rk.frame % 4) * rk.width
        y: -Math.floor(rk.frame / 4) * rk.height
        source: Theme.realDir + rk.pic + ".png"
        smooth: true
        mipmap: true
    }
}
