import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 455: the Maestro's A STEP B and A LOCK B keys, between the two
// VFO knobs as on its panel (the user's photo, 2026-12-20). Step: the next
// step (a hold the previous), its size under the key; Lock lights red.
// Stacked in a tall block, side by side in a wide one.
Item {
    id: sl
    property var st: ({})
    Timer {
        interval: 250
        repeat: true
        running: sl.visible
        triggeredOnStart: true
        onTriggered: sl.st = Engine.maestroState()
    }
    function slice(l) { return sl.st[l] || ({}) }
    function stepText(hz) { return !hz ? "" : hz >= 1000 ? (hz / 1000) + "k" : String(hz) }
    GridLayout {
        anchors.fill: parent
        anchors.margins: 4
        columns: sl.width > sl.height * 1.6 ? 6 : 3
        rowSpacing: 4
        columnSpacing: 2
        Repeater {
            model: [{ k: "step", l: "A" }, { k: "step", l: "" }, { k: "step", l: "B" },
                    { k: "lock", l: "A" }, { k: "lock", l: "" }, { k: "lock", l: "B" }]
            Item {
                id: cell
                required property var modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: modelData.l === "" ? 1.2 : 1
                Text {
                    visible: cell.modelData.l === ""
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: Theme.rim ? -11 : 0
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: cell.modelData.k === "step" ? qsTr("Step") : qsTr("Lock")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(12)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 8
                }
                MaestroKey {
                    round: true
                    visible: cell.modelData.l !== ""
                    anchors.fill: parent
                    objectName: "maestro" + (cell.modelData.k === "step" ? "Step" : "Lock") + cell.modelData.l
                    text: cell.modelData.l
                    sub: cell.modelData.k === "step" ? sl.stepText(sl.slice(cell.modelData.l).step) : ""
                    faceOn: cell.modelData.k === "lock" ? Theme.transmit : Theme.buttonFaceOn
                    checked: cell.modelData.k === "lock" && !!sl.slice(cell.modelData.l).locked
                    Accessible.name: cell.modelData.k === "step" ? qsTr("Step %1; hold for the previous step").arg(cell.modelData.l)
                                                                 : qsTr("Lock %1").arg(cell.modelData.l)
                    onClicked: Engine.maestroKey(cell.modelData.k, cell.modelData.l, false)
                    onPressAndHold: if (cell.modelData.k === "step") Engine.maestroKey("step", cell.modelData.l, true)
                }
            }
        }
    }
}
