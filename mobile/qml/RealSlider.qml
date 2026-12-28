import QtQuick
import AetherMobile

// AppSlider's groove and thumb in the real look, over the style's own.
Item {
    id: rs
    readonly property var of: parent ? parent.of : null
    readonly property bool across: of ? of.horizontal : true
    readonly property real thumb: 28
    Item {
        x: rs.of ? rs.of.leftPadding + (rs.across ? 0 : (rs.of.availableWidth - width) / 2) : 0
        y: rs.of ? rs.of.topPadding + (rs.across ? (rs.of.availableHeight - height) / 2 : 0) : 0
        width: rs.of && rs.across ? rs.of.availableWidth : 6
        height: rs.of && !rs.across ? rs.of.availableHeight : 6
        opacity: rs.of && rs.of.enabled ? 1 : 0.5
        Rectangle { anchors.fill: parent; radius: 3; color: Theme.light ? "#aab4be" : "#11161b" }
        Rectangle {
            radius: 3
            color: Theme.accent
            y: rs.across || !rs.of ? 0 : rs.of.visualPosition * parent.height
            width: rs.across && rs.of ? rs.of.position * parent.width : 6
            height: rs.across || !rs.of ? 6 : rs.of.position * parent.height
        }
        RealLight { pic: "groove"; pad: 4; edge: 13 }
    }
    Image {
        width: 36
        height: 36
        x: rs.of ? rs.of.leftPadding - 4 + (rs.across ? rs.of.visualPosition * (rs.of.availableWidth - rs.thumb) : (rs.of.availableWidth - rs.thumb) / 2) : 0
        y: rs.of ? rs.of.topPadding - 4 + (rs.across ? (rs.of.availableHeight - rs.thumb) / 2 : rs.of.visualPosition * (rs.of.availableHeight - rs.thumb)) : 0
        opacity: rs.of && rs.of.enabled ? 1 : 0.5
        source: Theme.realDir + "thumb.png"
        mipmap: true
    }
}
