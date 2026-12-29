import QtQuick
import AetherMobile

// RealPaint's picture: one small tile, and a plate's sheen and edge.
Item {
    id: paint
    readonly property bool plate: parent ? parent.plate : false
    Item {
        anchors.fill: parent
        anchors.margins: paint.plate ? 2 : 0
        clip: true
        Image {
            width: paint.width * 2
            height: paint.height * 2
            scale: 0.5
            transformOrigin: Item.TopLeft
            source: Theme.realDir + "panel.png"
            fillMode: Image.Tile
            horizontalAlignment: Image.AlignLeft
            verticalAlignment: Image.AlignTop
        }
        Rectangle {
            anchors.fill: parent
            visible: paint.plate
            gradient: Gradient {
                GradientStop { position: 0; color: Theme.light ? "#30ffffff" : "#12ffffff" }
                GradientStop { position: 0.25; color: "#00000000" }
                GradientStop { position: 1; color: Theme.light ? "#10000000" : "#30000000" }
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: paint.plate && paint.parent.rim
        color: "transparent"
        radius: paint.parent ? paint.parent.radius : 0
        border.width: 1
        border.color: Theme.light ? "#ffffff" : "#46525f"
    }
}
