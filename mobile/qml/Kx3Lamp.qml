import QtQuick
import AetherMobile

// A small lamp of the KX3's panel: lit or dark.
Rectangle {
    property color lamp: "#ffe500"
    property bool lit: false
    width: 13
    height: 13
    radius: 6.5
    color: lit ? lamp : "#2f2c1c"
    border.color: "#000000"
    border.width: 1
    Rectangle { visible: parent.lit; x: 3; y: 2.5; width: 4; height: 4; radius: 2; color: "#c0ffffff" }
}
