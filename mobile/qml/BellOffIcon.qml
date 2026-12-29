import QtQuick
import QtQuick.Shapes

// A bell with a line across it: no alerts for a while.
Item {
    id: icon
    property color colour: Theme.buttonText
    implicitWidth: 22
    implicitHeight: 22
    Shape {
        width: 22
        height: 22
        anchors.centerIn: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: icon.colour
            strokeWidth: 1.8
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            // The bell, its foot and the clapper under it.
            PathSvg { path: "M4 16 H18 C16.2 14.6 16 12.6 16 10 C16 6.6 13.8 4.4 11 4.4 C8.2 4.4 6 6.6 6 10 C6 12.6 5.8 14.6 4 16 Z M9.2 18.6 C9.8 19.6 12.2 19.6 12.8 18.6 M11 4.2 V2.8" }
        }
        ShapePath {
            strokeColor: icon.colour
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathSvg { path: "M3 3 L19 19.5" }
        }
    }
}
