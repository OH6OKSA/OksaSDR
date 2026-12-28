import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 557 (Larry Averbeck W9FLA, mail 2026-12-27: "Would it be possible
// to have it detach and resize?"): the Controls panel over the display, moved
// by its header and sized from its corner, while everything around it keeps
// working (the drawer is modal: a tap beside it only closes it). The frame
// only: the page puts its one ControlsPanel, the drawer's, into `slot` while
// this shows, so a tab keeps its place and nothing is built twice.
// An item of the page and not a Popup: the keyboard (Space PTT, the arrows,
// the F-keys) stays the page's, as with the pinned panel.
Item {
    id: fc
    objectName: "floatingControls"

    // "land" / "port": a place and a size for each.
    property string orientation: "land"
    // Where its room ends below, in the parent's coordinates: never over the
    // PTT row (Classic).
    property real bottomLimit: parent ? parent.height : 0
    readonly property alias slot: slotItem
    signal dockRequested()
    signal closeRequested()
    signal windowRequested()

    // Place as the share of the room left over (0 at the left or the top, 1
    // at the right or the bottom), so a panel at an edge stays there when the
    // window or the device turns; the size in points.
    property real fx: 1
    property real fy: 0.5
    property real wantedWidth: 440
    property real wantedHeight: 400
    readonly property real edge: 4
    readonly property real minWidth: 340
    readonly property real minHeight: 240
    readonly property real roomWidth: Math.max(0, (parent ? parent.width : 0) - 2 * edge)
    readonly property real roomHeight: Math.max(0, bottomLimit - 2 * edge)

    function load() {
        const g = Engine.controlsFloatRect(orientation)
        fx = g.fx
        fy = g.fy
        wantedWidth = g.w
        wantedHeight = g.h
    }
    function save() { Engine.setControlsFloatRect(orientation, fx, fy, wantedWidth, wantedHeight) }
    onOrientationChanged: load()
    Component.onCompleted: load()

    width: Math.round(Math.min(Math.max(wantedWidth, minWidth), roomWidth))
    height: Math.round(Math.min(Math.max(wantedHeight, minHeight), roomHeight))
    x: edge + Math.round(fx * (roomWidth - width))
    y: edge + Math.round(fy * (roomHeight - height))

    function clampTo(value, low, high) { return Math.max(low, Math.min(high, value)) }
    // To a place, from the left top corner; no room to move: as it was.
    function moveTo(left, top) {
        const freeX = roomWidth - width
        const freeY = roomHeight - height
        if (freeX > 0) fx = clampTo((left - edge) / freeX, 0, 1)
        if (freeY > 0) fy = clampTo((top - edge) / freeY, 0, 1)
    }
    // From the corner: the left top corner stays where it is.
    function resizeTo(newWidth, newHeight) {
        const left = x
        const top = y
        wantedWidth = clampTo(newWidth, minWidth, Math.max(minWidth, roomWidth + edge - left))
        wantedHeight = clampTo(newHeight, minHeight, Math.max(minHeight, roomHeight + edge - top))
        moveTo(left, top)
    }

    // Nothing under it takes a press, a wheel or a hover.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: (wheel) => { wheel.accepted = true }
    }
    // Opaque: the display under it is not blended through at every frame.
    Rectangle {
        anchors.fill: parent
        color: Theme.surface
        radius: Theme.radius
        RealPaint {}
        border.color: grip.pressed || corner.pressed ? Theme.accent : Theme.light ? "#9fb0c0" : "#4a5b6e"
        border.width: grip.pressed || corner.pressed ? 2 : 1
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        anchors.bottomMargin: 6
        spacing: 6
        Item {
            Layout.fillWidth: true
            implicitHeight: 40
            // The header moves the panel.
            MouseArea {
                id: grip
                objectName: "floatGrip"
                anchors.fill: parent
                anchors.margins: -8
                anchors.bottomMargin: 0
                preventStealing: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property point start
                property point from
                onPressed: (mouse) => {
                    start = mapToItem(fc.parent, mouse.x, mouse.y)
                    from = Qt.point(fc.x, fc.y)
                }
                onPositionChanged: (mouse) => {
                    if (!pressed) return
                    const at = mapToItem(fc.parent, mouse.x, mouse.y)
                    fc.moveTo(from.x + at.x - start.x, from.y + at.y - start.y)
                }
                onReleased: fc.save()
                onCanceled: fc.save()
            }
            RowLayout {
                anchors.fill: parent
                spacing: 6
                Grid {
                    columns: 2
                    spacing: 4
                    Layout.leftMargin: 6
                    Layout.rightMargin: 4
                    Repeater {
                        model: 6
                        Rectangle { width: 4; height: 4; radius: 2; color: Theme.textDim }
                    }
                }
                Text {
                    text: qsTr("Controls")
                    color: Theme.text
                    font.bold: true
                    font.pixelSize: Theme.labelFont
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                AppButton {
                    objectName: "windowControls"
                    visible: Engine.controlsWindowOffered
                    text: qsTr("Window")
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Controls in a window of their own")
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: Math.max(70, implicitWidth)
                    onClicked: fc.windowRequested()
                }
                AppButton {
                    objectName: "dockControls"
                    text: qsTr("Dock")
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Dock controls")
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: Math.max(70, implicitWidth)
                    onClicked: fc.dockRequested()
                }
                AppButton {
                    objectName: "closeFloat"
                    text: "×"
                    font.pixelSize: Theme.buttonFont * 1.3
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Close controls")
                    Layout.preferredHeight: 40
                    Layout.preferredWidth: Theme.touchTarget
                    onClicked: fc.closeRequested()
                }
            }
        }
        Item {
            id: slotItem
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
    // The corner sizes it: a finger's room, drawn small.
    MouseArea {
        id: corner
        objectName: "floatCorner"
        width: 36
        height: 36
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        preventStealing: true
        cursorShape: Qt.SizeFDiagCursor
        property point start
        property size from
        onPressed: (mouse) => {
            start = mapToItem(fc.parent, mouse.x, mouse.y)
            from = Qt.size(fc.width, fc.height)
        }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            const at = mapToItem(fc.parent, mouse.x, mouse.y)
            fc.resizeTo(from.width + at.x - start.x, from.height + at.y - start.y)
        }
        onReleased: fc.save()
        onCanceled: fc.save()
        Repeater {
            model: [16, 9]
            Rectangle {
                required property var modelData
                width: modelData
                height: 2
                radius: 1
                color: Theme.textDim
                rotation: -45
                x: corner.width - 5 - modelData * 0.5 - width / 2
                y: corner.height - 5 - modelData * 0.5 - height / 2
            }
        }
    }
}
