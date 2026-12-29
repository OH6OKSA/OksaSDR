import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The antenna rotator (roadmap 184; Sergio Landoni LU7YS's wishes): where the
// antenna points, where to turn it, and STOP always in sight. A tap on the
// compass or a typed heading only chooses; the wide button says where it
// would turn, and turns.
Popup {
    id: panel
    objectName: "rotatorPanel"
    property bool screenReaderFollows: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    dim: false
    margins: Theme.spacing
    padding: Theme.spacing
    readonly property bool side: parent && parent.height < 520 && parent.width > 560
    width: Math.min(side ? 620 : 380, (parent ? parent.width : 400) - 2 * Theme.spacing)
    background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
    onAboutToShow: { body.picked = -1; body.naming = null }
    contentItem: PanelContent {
        title: Engine.rotator.name || qsTr("Rotator")
        panel: panel
        RotatorBody {
            id: body
            Layout.fillWidth: true
            side: panel.side
        }
    }
}
