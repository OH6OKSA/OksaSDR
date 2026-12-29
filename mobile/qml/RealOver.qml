import QtQuick
import AetherMobile

// The real look's plate over a menu's or a plain dialog's own background
// (roadmap 566, 574): the style's flat square and its frame give way under
// it. In the simple look it does nothing.
Rectangle {
    id: over
    // The popup's background, as the style made it.
    property Item of: null
    readonly property bool on: Theme.real && !!of
    parent: of
    anchors.fill: parent
    visible: on
    color: Theme.surface
    radius: Theme.radius
    RealPaint {}
    Binding { target: over.of; property: "color"; value: "transparent"; when: over.on }
    Binding { target: over.of; property: "border.width"; value: 0; when: over.on }
}
