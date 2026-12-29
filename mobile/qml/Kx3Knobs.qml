import QtQuick
import AetherMobile

// Roadmap 558: the KX3's three concentric knobs and the six keys under them:
// AF with RF gain / squelch (the press MON), PBT I and II (the filter's low
// and high edge, or after a hold shift and width; the press NORM, the mode's
// normal width) and KEYER / MIC with PWR (the press the transmit settings).
// They turn the slice in use, by the Maestro blocks' engine (455).
Item {
    id: kn
    // Engine.maestroState() and kx3State(), read once by the page.
    property var st: ({})
    property var keysSt: ({})
    readonly property string letter: {
        const s = Engine.slices.find(x => x.active)
        return s ? s.letter : ""
    }
    readonly property var s: kn.st[kn.letter] || ({})
    readonly property real gap: 8
    // Width and shift in CW and data, low and high cut in voice, as on the
    // KX3 (its manual, page 12); the other pair after a tap.
    readonly property bool shifts: plate && (keysSt.cw || keysSt.data) ? !s.centreWidth : !!s.centreWidth
    // The real look prints the panel as the radio's (566 b): the keys in its
    // bottom row, level with XMIT, over them the knobs with their names, and
    // RX and TX over those. Its knobs are as large as the B knob beside.
    readonly property bool plate: Theme.lcd
    readonly property real type: Math.max(Theme.panelType, Math.min(15 * Math.max(1, Theme.panelScale), d * 0.11))
    readonly property real fitD: Math.max(40, Math.min(width / 3 - 56 * Theme.panelScale, (height * 0.715 - 52 * Theme.panelScale) / 1.12))
    property var adjust: null
    readonly property int set: adjust ? adjust.column : -1
    property real d: fitD
    readonly property real knobH: plate ? d : Math.min(height * 0.72, (width - 20) / 3 + 34)
    readonly property real keysH: plate ? height * 0.285 : Math.max(26, height - knobH - gap)
    component Bracket: Item {
        property string word: ""
        height: kn.type * 1.2
        Rectangle { x: 0; y: parent.height / 2; width: (parent.width - tag.width) / 2 - 6; height: 1.5; color: "#f2f4f6" }
        Rectangle { x: parent.width - width; y: parent.height / 2; width: (parent.width - tag.width) / 2 - 6; height: 1.5; color: "#f2f4f6" }
        Rectangle { x: 0; y: parent.height / 2; width: 1.5; height: parent.height / 2; color: "#f2f4f6" }
        Rectangle { x: parent.width - 1.5; y: parent.height / 2; width: 1.5; height: parent.height / 2; color: "#f2f4f6" }
        Text { id: tag; anchors.centerIn: parent; text: parent.word; color: "#f2f4f6"; font.pixelSize: kn.type; font.bold: true }
    }
    readonly property real cell: width / 3
    readonly property real area: height - keysH
    readonly property real midY: area / 2 + type * 1.3
    readonly property real bracketY: Math.max(0, midY - d / 2 - d * 0.05 - type * 3.4 - 3 * Theme.panelScale)
    Bracket { visible: kn.plate; x: kn.cell * 0.12; width: kn.cell * 1.76; y: kn.bracketY; word: "RX" }
    Bracket { visible: kn.plate; x: kn.cell * 2.12; width: kn.cell * 0.76; y: kn.bracketY; word: "TX" }
    Repeater {
        model: kn.plate ? [["AF / RF - SQL", "MON"], ["PBT I / II", "NORM"], ["KEYER / MIC", "PWR"]] : []
        Kx3Plate {
            required property var modelData
            required property int index
            x: index * kn.cell
            y: kn.midY - height / 2
            width: kn.cell
            height: kn.d * 1.5
            d: kn.d
            name: modelData[0]
            press: modelData[1]
        }
    }
    Row {
        x: kn.plate ? (kn.cell - kn.d) / 2 : 3
        y: kn.plate ? kn.midY - kn.d / 2 : 3
        spacing: kn.plate ? kn.cell - kn.d : 10
        DualKnob {
            objectName: "kx3Af"
            printed: kn.plate
            width: kn.plate ? kn.d : (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: "AF"
            outerLabel: "RF · SQL"
            pressLabel: "MON"
            valueText: kn.s.exists ? qsTr("AF %1 · %2 %3").arg(kn.s.gain).arg(kn.s.fm ? qsTr("SQL") : qsTr("AGC-T")).arg(kn.s.fm ? kn.s.squelch : kn.s.agcT) : ""
            onInnerTurned: (steps) => kn.set === 0 ? kn.adjust.turn(steps) : Engine.maestroKnob(kn.letter, "af", steps)
            onOuterTurned: (steps) => kn.set === 0 ? kn.adjust.turn(steps) : Engine.maestroKnob(kn.letter, "agc", steps)
            onPressed: kn.set >= 0 ? kn.adjust.stop() : Engine.kx3Key("mon", false)
            // MON is printed in yellow: held, the knob sets its level.
            onHeld: kn.adjust && kn.adjust.on ? kn.adjust.start("MON") : Engine.maestroPress(kn.letter, "af", true)
        }
        DualKnob {
            objectName: "kx3Pbt"
            printed: kn.plate
            width: kn.plate ? kn.d : (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: kn.shifts ? qsTr("Shift") : "PBT I"
            outerLabel: kn.shifts ? qsTr("Width") : "PBT II"
            pressLabel: "NORM"
            valueText: kn.s.exists ? qsTr("%1 … %2 Hz").arg(kn.s.lo).arg(kn.s.hi) : ""
            onInnerTurned: (steps) => kn.set === 1 ? kn.adjust.turn(steps) : Engine.maestroKnob(kn.letter, kn.shifts ? "shift" : "low", steps)
            onOuterTurned: (steps) => kn.set === 1 ? kn.adjust.turn(steps) : Engine.maestroKnob(kn.letter, kn.shifts ? "width" : "high", steps)
            // On the panel NORM is the hold, and a tap changes what it turns.
            onPressed: kn.set >= 0 ? kn.adjust.stop() : kn.plate ? Engine.maestroPress(kn.letter, "filter", true) : Engine.kx3Key("norm", false)
            onHeld: kn.plate ? Engine.kx3Key("norm", true) : Engine.maestroPress(kn.letter, "filter", true)
        }
        DualKnob {
            objectName: "kx3Pwr"
            printed: kn.plate
            width: kn.plate ? kn.d : (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: "KEYER · MIC"
            outerLabel: "PWR"
            pressLabel: qsTr("TX menu")
            valueText: kn.st.cw ? qsTr("%1 WPM · %2").arg(Engine.cwSpeed).arg(Engine.rfPower)
                                : qsTr("%1 dB · %2").arg(Engine.micGainDb.toFixed(1)).arg(Engine.rfPower)
            onInnerTurned: (steps) => kn.set === 2 ? kn.adjust.turn(steps) : Engine.maestroKnob("", "mic", steps)
            onOuterTurned: (steps) => kn.set === 2 ? kn.adjust.turn(steps) : Engine.maestroKnob("", "power", steps)
            onPressed: kn.set >= 0 ? kn.adjust.stop() : Engine.maestroPress("", "tx", false)
            onHeld: if (kn.adjust && kn.adjust.on) kn.adjust.start("PWR")
        }
    }
    Kx3Keys {
        group: "dsp"
        st: kn.keysSt
        adjust: kn.adjust
        x: 0
        y: kn.plate ? kn.height - kn.keysH : kn.knobH + kn.gap
        width: kn.width
        height: kn.keysH
    }
}
