import QtQuick
import AetherMobile

// This radio's display on the other radio's page (roadmap 413 a), where a
// large screen shows both at once: the view a panadapter not in focus has. A
// tap brings this radio's page into view; it tunes nothing.
PanMiniView {
    objectName: "otherRadioDisplay"
    otherRadio: true
    panId: Engine.shownPanId
}
