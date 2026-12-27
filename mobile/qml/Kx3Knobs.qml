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
    readonly property real knobH: Math.min(height * 0.72, (width - 20) / 3 + 34)
    Row {
        x: 3
        y: 3
        spacing: 10
        DualKnob {
            objectName: "kx3Af"
            width: (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: "AF"
            outerLabel: "RF · SQL"
            pressLabel: "MON"
            valueText: kn.s.exists ? qsTr("AF %1 · %2 %3").arg(kn.s.gain).arg(kn.s.fm ? qsTr("SQL") : qsTr("AGC-T")).arg(kn.s.fm ? kn.s.squelch : kn.s.agcT) : ""
            onInnerTurned: (steps) => Engine.maestroKnob(kn.letter, "af", steps)
            onOuterTurned: (steps) => Engine.maestroKnob(kn.letter, "agc", steps)
            onPressed: Engine.kx3Key("mon", false)
            onHeld: Engine.maestroPress(kn.letter, "af", true)
        }
        DualKnob {
            objectName: "kx3Pbt"
            width: (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: kn.s.centreWidth ? qsTr("Shift") : "PBT I"
            outerLabel: kn.s.centreWidth ? qsTr("Width") : "PBT II"
            pressLabel: "NORM"
            valueText: kn.s.exists ? qsTr("%1 … %2 Hz").arg(kn.s.lo).arg(kn.s.hi) : ""
            onInnerTurned: (steps) => Engine.maestroKnob(kn.letter, kn.s.centreWidth ? "shift" : "low", steps)
            onOuterTurned: (steps) => Engine.maestroKnob(kn.letter, kn.s.centreWidth ? "width" : "high", steps)
            onPressed: Engine.kx3Key("norm", false)
            onHeld: Engine.maestroPress(kn.letter, "filter", true)
        }
        DualKnob {
            objectName: "kx3Pwr"
            width: (kn.width - 26) / 3
            height: kn.knobH
            innerLabel: "KEYER · MIC"
            outerLabel: "PWR"
            pressLabel: qsTr("TX menu")
            valueText: kn.st.cw ? qsTr("%1 WPM · %2").arg(Engine.cwSpeed).arg(Engine.rfPower)
                                : qsTr("%1 dB · %2").arg(Engine.micGainDb.toFixed(1)).arg(Engine.rfPower)
            onInnerTurned: (steps) => Engine.maestroKnob("", "mic", steps)
            onOuterTurned: (steps) => Engine.maestroKnob("", "power", steps)
            onPressed: Engine.maestroPress("", "tx", false)
        }
    }
    Kx3Keys {
        group: "dsp"
        st: kn.keysSt
        x: 0
        y: kn.knobH + kn.gap
        width: kn.width
        height: Math.max(26, kn.height - kn.knobH - kn.gap)
    }
}
