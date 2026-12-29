import QtQuick
import QtQuick.Layouts
import AetherMobile

// After a tap on a spot, with the antenna pointing elsewhere (roadmap 184,
// the user: "kun klikkaat spottia, niin se kysyy, että saako kääntää towerin
// siihen suuntaan"): a question that goes away by itself in half a minute.
// Nothing turns before a press here.
Rectangle {
    id: offer
    objectName: "rotatorOffer"
    readonly property var o: Engine.rotatorOffer
    readonly property bool wanted: !!o.call
    readonly property bool narrow: width < Theme.px(430)
    visible: wanted
    implicitHeight: lines.implicitHeight + 12
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.accent
    border.width: 1
    MouseArea { anchors.fill: parent }   // not through to the display
    GridLayout {
        id: lines
        x: 10; y: 6
        width: parent.width - 16
        columns: offer.narrow ? 3 : 4
        columnSpacing: 6
        rowSpacing: 4
        Text {
            objectName: "rotatorOfferText"
            Layout.fillWidth: true
            Layout.columnSpan: offer.narrow ? 2 : 1
            text: qsTr("Rotate to %1?").arg(offer.o.call || "")
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: Theme.px(15)
            font.bold: true
            elide: Text.ElideRight
        }
        AppButton {
            objectName: "rotatorOfferNo"
            text: "✕"
            Accessible.name: qsTr("Leave the antenna where it is")
            focusPolicy: Qt.NoFocus
            Layout.row: 0
            Layout.column: offer.narrow ? 2 : 3
            Layout.preferredWidth: 40
            Layout.preferredHeight: 40
            onClicked: Engine.forgetRotatorOffer()
        }
        AppButton {
            objectName: "rotatorOfferShort"
            text: qsTr("Rotate %1°").arg(offer.o.short === undefined ? "" : offer.o.short)
            checked: true
            focusPolicy: Qt.NoFocus
            Layout.row: offer.narrow ? 1 : 0
            Layout.column: offer.narrow ? 0 : 1
            Layout.fillWidth: offer.narrow
            Layout.preferredWidth: offer.narrow ? 1 : implicitContentWidth + 28
            Layout.preferredHeight: 40
            onClicked: Engine.turnRotator(offer.o.short)
        }
        AppButton {
            objectName: "rotatorOfferLong"
            text: qsTr("Long path %1°").arg(offer.o.long === undefined ? "" : offer.o.long)
            focusPolicy: Qt.NoFocus
            Layout.row: offer.narrow ? 1 : 0
            Layout.column: offer.narrow ? 1 : 2
            Layout.columnSpan: offer.narrow ? 2 : 1
            Layout.fillWidth: offer.narrow
            Layout.preferredWidth: offer.narrow ? 1 : implicitContentWidth + 28
            Layout.preferredHeight: 40
            onClicked: Engine.turnRotator(offer.o.long)
        }
    }
}
