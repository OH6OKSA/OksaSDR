import QtQuick
import QtQuick.Layouts
import AetherMobile

// Roadmap 455: the Maestro's transmit keys: MOX (latched), TUNE, ATU (a
// hold Bypass), F1-F3 (a hold F4-F6, each with a function chosen in Setup ›
// MIDI/Keys › Maestro keys) and the transmit knob (inner mic level, CW
// speed in CW; outer RF power; the press the TX tab).
Item {
    id: tk
    property var st: ({})
    Timer {
        interval: 250
        repeat: true
        running: tk.visible
        triggeredOnStart: true
        onTriggered: tk.st = Engine.maestroState()
    }
    // The line printed round MOX, TUNE and ATU on the Maestro's panel.
    Rectangle {
        visible: Theme.rim
        y: 2
        width: tk.width - Math.min(110, tk.width * 0.3) - 6
        height: tk.height - 4
        color: "transparent"
        border.color: "#7d8790"
        border.width: 1
        radius: 2
    }
    RowLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 6
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: Theme.rim ? 4 : 0
            columns: 3
            rowSpacing: 4
            columnSpacing: 4
            MaestroKey {
                objectName: "maestroMox"
                tagged: true
                text: qsTr("MOX")
                // The latched PTT only (TUNE and the ATU light their own).
                checked: Engine.pttLatched
                onClicked: Engine.maestroKey("mox", "", false)
            }
            MaestroKey {
                objectName: "maestroTune"
                tagged: true
                text: qsTr("TUNE")
                checked: Engine.tuning
                onClicked: Engine.maestroKey("tune", "", false)
            }
            MaestroKey {
                objectName: "maestroAtu"
                text: qsTr("ATU")
                // As the Maestro's: green when tuned, its long press (Bypass)
                // under it; while it tunes or after a failure, that instead.
                sub: Engine.atuTuned || Engine.atuStatusText === qsTr("Bypass") || Engine.atuStatusText.length === 0
                     ? qsTr("Bypass") : Engine.atuStatusText
                faceOn: Theme.good
                checked: Engine.atuTuned
                Accessible.name: qsTr("ATU %1; hold to bypass").arg(Engine.atuStatusText)
                onClicked: Engine.maestroKey("atu", "", false)
                onPressAndHold: Engine.maestroKey("atu", "", true)
            }
            Repeater {
                model: 3
                MaestroKey {
                    required property int index
                    readonly property int fkey: (tk.st.bank || 0) * 3 + index
                    readonly property string fn: (tk.st.keys || [])[fkey] || ""
                    objectName: "maestroF" + (index + 1)
                    text: "F" + (fkey + 1)
                    // As the Maestro's F1 with F4 printed under it; a
                    // function chosen for it before that.
                    readonly property string other: "F" + ((1 - (tk.st.bank || 0)) * 3 + index + 1)
                    sub: fn.length > 0 ? fn + " · " + other : other
                    Accessible.name: qsTr("F%1: %2; hold for F%3").arg(fkey + 1).arg(fn.length > 0 ? fn : qsTr("no function"))
                                     .arg((1 - (tk.st.bank || 0)) * 3 + index + 1)
                    onClicked: Engine.maestroKey("f", "", false, index)
                    onPressAndHold: Engine.maestroKey("f", "", true, index)
                }
            }
        }
        DualKnob {
            objectName: "maestroTxKnob"
            Layout.preferredWidth: Math.min(110, tk.width * 0.3)
            Layout.fillHeight: true
            innerLabel: tk.st.cw ? qsTr("Speed") : qsTr("Mic")
            outerLabel: qsTr("Power")
            pressLabel: qsTr("TX menu")
            valueText: tk.st.cw ? qsTr("%1 WPM · %2").arg(Engine.cwSpeed).arg(Engine.rfPower) : qsTr("%1 dB · %2").arg(Engine.micGainDb.toFixed(1)).arg(Engine.rfPower)
            onInnerTurned: (steps) => Engine.maestroKnob("", "mic", steps)
            onOuterTurned: (steps) => Engine.maestroKnob("", "power", steps)
            onPressed: Engine.maestroPress("", "tx", false)
        }
    }
}
