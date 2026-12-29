import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Where FreeDV's active stations are from this frequency (roadmap 589, drawn
// by Larry W9FLA): left and right on this band, up and down on the bands
// above and below. The colour and the number say how many; a tap goes to the
// nearest one that way.
GridLayout {
    id: where
    property var activity: ({})
    readonly property color fewColour: Engine.uiColours.freedvFew || Theme.good
    readonly property color someColour: Engine.uiColours.freedvSome || "#f5c518"
    readonly property color manyColour: Engine.uiColours.freedvMany || Theme.transmit
    columns: 3
    rowSpacing: 4
    columnSpacing: 4

    component Way: AppButton {
        id: way
        required property string side
        required property string arrow
        required property string said
        readonly property var there: where.activity[side] || ({ count: 0 })
        readonly property color tone: there.count >= 10 ? where.manyColour : there.count >= 5 ? where.someColour : where.fewColour
        objectName: "freedvWay_" + side
        enabled: there.count > 0
        focusPolicy: Qt.NoFocus
        Accessible.name: qsTr("%1: %2 active").arg(said).arg(there.count)
        Accessible.description: there.count > 0 ? qsTr("Tunes to %1, %2 MHz").arg(there.call).arg(Theme.shortMhz(there.mhz)) : ""
        padding: 4
        implicitWidth: Math.max(Theme.px(64), implicitContentWidth + 12)
        implicitHeight: Math.max(Theme.px(34), implicitContentHeight + 8)
        contentItem: Item {
            implicitWidth: words.implicitWidth
            implicitHeight: words.implicitHeight
            Column {
                id: words
                anchors.centerIn: parent
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: way.arrow + " " + way.there.count
                    color: way.there.count > 0 ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.px(16)
                    font.bold: way.there.count > 0
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: way.said
                    color: way.there.count > 0 ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.px(11)
                }
            }
        }
        background: Rectangle {
            radius: Theme.radius
            color: way.there.count > 0 ? Qt.alpha(way.tone, way.down ? 0.5 : 0.3) : "transparent"
            border.color: way.there.count > 0 ? way.tone : Qt.alpha(Theme.textDim, 0.5)
            border.width: 1
        }
        onClicked: Engine.freedvTune(there.mhz, there.mode || "")
    }

    Way { side: "lower"; arrow: "◀"; said: qsTr("Lower"); Layout.rowSpan: 2; Layout.fillHeight: true }
    Way { side: "up"; arrow: "▲"; said: qsTr("Higher bands"); Layout.fillWidth: true }
    Way { side: "higher"; arrow: "▶"; said: qsTr("Higher"); Layout.rowSpan: 2; Layout.fillHeight: true }
    Way { side: "down"; arrow: "▼"; said: qsTr("Lower bands"); Layout.fillWidth: true }
}
