import QtQuick
import AetherMobile

// AppTextField's window in the real look, over the style's square field: its
// corners take the panel's colour.
Rectangle {
    readonly property bool inUse: parent && parent.of ? parent.of.activeFocus : false
    color: Theme.surface
    Rectangle {
        anchors.fill: parent
        radius: 8
        color: Theme.light ? "#ffffff" : "#0d1217"
        border.width: parent.inUse ? 2 : 0
        border.color: Theme.accent
        RealLight { pic: "well"; pad: 3; edge: 36 }
    }
}
