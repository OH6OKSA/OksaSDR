import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 455: a Maestro key: its name, and under it in small type what a
// hold does or what it holds (F4, Bypass, a step, a function's name).
AppButton {
    id: key
    property string sub: ""
    // Roadmap 558 (KX3): the hold's own colour, and lit while it is on.
    property color subColor: Theme.textDim
    property bool subLit: false
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    leftPadding: 2
    rightPadding: 2
    focusPolicy: Qt.NoFocus
    // The Maestro's key in the real look (roadmap 566): round where its panel
    // has it round, and room for a tag under it where its neighbours have one.
    property bool round: false
    property bool tagged: false
    // The KX3's (566 b): the hold's name on the panel under the cap.
    property bool legend: false
    readonly property bool drawn: Theme.rim || (legend && Theme.lcd)
    bare: drawn
    Loader {
        z: -0.5
        anchors.fill: parent
        active: key.drawn
        source: Theme.rim ? "RealMaestroKey.qml" : "RealKx3Key.qml"
        readonly property Item of: key
    }
    contentItem: Item {
      Column {
        visible: !key.drawn
        anchors.centerIn: parent
        spacing: 0
        Text {
            width: key.width - 4
            horizontalAlignment: Text.AlignHCenter
            text: key.text
            font: key.font
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: Math.max(9, Math.round(key.font.pixelSize * 0.6))
            color: key.checked ? key.textOn : Theme.buttonText
        }
        Text {
            visible: key.sub.length > 0
            width: key.width - 4
            horizontalAlignment: Text.AlignHCenter
            text: key.sub
            font.pixelSize: Math.round(key.font.pixelSize * 0.7)
            elide: Text.ElideRight
            color: key.checked ? key.textOn : key.subColor
            Rectangle {
                visible: key.subLit
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.bottom
                width: Math.min(parent.width, parent.contentWidth + 6)
                height: 2
                radius: 1
                color: parent.color
            }
        }
      }
    }
}
