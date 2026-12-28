import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 455: the Maestro's slice keys as its panel has them (the user's
// photo, 2026-12-20): RX A · TX A | A·B | RX B · TX B, each with its long
// press printed under it (RIT, XIT, A<>B) and the RIT / XIT light between
// RX and TX. RX lights green, TX red, as the Maestro's rings.
Item {
    id: ak
    property var st: ({})
    Timer {
        interval: 250
        repeat: true
        running: ak.visible
        triggeredOnStart: true
        onTriggered: ak.st = Engine.maestroState()
    }
    function slice(l) { return ak.st[l] || ({}) }
    component Light: Rectangle {
        property var s: ({})
        Layout.preferredWidth: 10
        Layout.preferredHeight: 10
        Layout.alignment: Qt.AlignVCenter
        Layout.bottomMargin: Theme.rim ? 23 : 0
        radius: 5
        color: s.rit ? Theme.good : s.xit ? Theme.transmit : Theme.surfaceRaised
        border.color: Theme.textDim
    }
    RowLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4
        Repeater {
            model: ["A", "AB", "B"]
            RowLayout {
                id: part
                required property string modelData
                readonly property var s: ak.slice(modelData)
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: modelData === "AB" ? 1 : 2.2
                spacing: 4
                MaestroKey {
                    round: true
                    visible: part.modelData === "AB"
                    objectName: "maestroAB"
                    text: qsTr("A·B")
                    sub: qsTr("A<>B")
                    Accessible.name: qsTr("A to B; hold to swap A and B")
                    onClicked: Engine.maestroKey("ab", "", false)
                    onPressAndHold: Engine.maestroKey("ab", "", true)
                }
                MaestroKey {
                    round: true
                    visible: part.modelData !== "AB"
                    objectName: "maestroRx" + part.modelData
                    text: qsTr("RX %1").arg(part.modelData)
                    sub: qsTr("RIT")
                    faceOn: Theme.good
                    checked: !!part.s.exists
                    Accessible.name: qsTr("RX %1 on or off, or to the other panadapter while two are open; hold for RIT").arg(part.modelData)
                    onClicked: Engine.maestroKey("rx", part.modelData, false)
                    onPressAndHold: Engine.maestroKey("rx", part.modelData, true)
                }
                Light { visible: part.modelData !== "AB"; s: part.s }
                MaestroKey {
                    round: true
                    visible: part.modelData !== "AB"
                    objectName: "maestroTx" + part.modelData
                    text: qsTr("TX %1").arg(part.modelData)
                    sub: qsTr("XIT")
                    faceOn: Theme.transmit
                    checked: !!part.s.tx
                    Accessible.name: qsTr("TX %1; hold for XIT").arg(part.modelData)
                    onClicked: Engine.maestroKey("tx", part.modelData, false)
                    onPressAndHold: Engine.maestroKey("tx", part.modelData, true)
                }
            }
        }
    }
}
