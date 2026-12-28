import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 455: the Maestro's four slice knobs (A and B): audio (inner AF,
// outer AGC-T, squelch in FM; the press solo, a hold mute) and the filter
// (inner low, outer high, or after a hold centre / width; the press the
// next preset width).
Item {
    id: sk
    property var st: ({})
    Timer {
        interval: 250
        repeat: true
        running: sk.visible
        triggeredOnStart: true
        onTriggered: sk.st = Engine.maestroState()
    }
    function slice(l) { return sk.st[l] || ({}) }
    RowLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 6
        Repeater {
            model: ["A", "B"]
            ColumnLayout {
              id: pair
              required property string modelData
              Layout.fillWidth: true
              Layout.fillHeight: true
              spacing: 0
              // The Maestro's bracket with the slice's letter over its pair.
              Item {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.px(14)
                Rectangle { anchors.verticalCenter: parent.verticalCenter; x: 8; width: parent.width / 2 - 18; height: 1; color: Theme.textDim }
                Rectangle { anchors.verticalCenter: parent.verticalCenter; x: parent.width / 2 + 10; width: parent.width / 2 - 18; height: 1; color: Theme.textDim }
                Rectangle { x: 8; y: parent.height / 2; width: 1; height: parent.height / 2; color: Theme.textDim }
                Rectangle { x: parent.width - 9; y: parent.height / 2; width: 1; height: parent.height / 2; color: Theme.textDim }
                Text { anchors.centerIn: parent; text: pair.modelData; color: Theme.text; font.pixelSize: Theme.px(13); font.bold: true }
              }
              RowLayout {
                readonly property string modelData: pair.modelData
                readonly property var s: sk.slice(modelData)
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 6
                opacity: s.exists || Theme.real ? 1 : 0.45
                DualKnob {
                    objectName: "maestroAudio" + parent.modelData
                    dimmed: Theme.real && !parent.s.exists
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    innerLabel: qsTr("AF")
                    outerLabel: parent.s.fm ? qsTr("SQL") : qsTr("AGC-T")
                    pressLabel: parent.s.mute ? qsTr("muted") : qsTr("Solo")
                    valueText: parent.s.exists ? qsTr("AF %1 · %2 %3").arg(parent.s.gain).arg(parent.s.fm ? qsTr("SQL") : qsTr("AGC-T")).arg(parent.s.fm ? parent.s.squelch : parent.s.agcT) : ""
                    onInnerTurned: (steps) => Engine.maestroKnob(parent.modelData, "af", steps)
                    onOuterTurned: (steps) => Engine.maestroKnob(parent.modelData, "agc", steps)
                    onPressed: Engine.maestroPress(parent.modelData, "af", false)
                    onHeld: Engine.maestroPress(parent.modelData, "af", true)
                }
                DualKnob {
                    objectName: "maestroFilter" + parent.modelData
                    dimmed: Theme.real && !parent.s.exists
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    innerLabel: parent.s.centreWidth ? qsTr("Shift") : qsTr("Low")
                    outerLabel: parent.s.centreWidth ? qsTr("Width") : qsTr("High")
                    pressLabel: qsTr("BW select")
                    valueText: parent.s.exists ? qsTr("%1 … %2 Hz").arg(parent.s.lo).arg(parent.s.hi) : ""
                    onInnerTurned: (steps) => Engine.maestroKnob(parent.modelData, parent.s.centreWidth ? "shift" : "low", steps)
                    onOuterTurned: (steps) => Engine.maestroKnob(parent.modelData, parent.s.centreWidth ? "width" : "high", steps)
                    onPressed: Engine.maestroPress(parent.modelData, "filter", false)
                    onHeld: Engine.maestroPress(parent.modelData, "filter", true)
                }
              }
            }
        }
    }
}
