import QtQuick
import AetherMobile

// What the KX3's keys set with a knob (its owner's manual, page 7: "to adjust
// the parameter for this switch function, use the knob immediately above the
// switch"; roadmap 566 b). One for the page: the keys start it, the knobs turn
// it and the display shows it in VFO B's place. Any key ends it, and so do
// eight seconds without a turn, so that a volume knob is one again.
Item {
    id: aj
    visible: false
    // The display is on the page; without it the keys do as before.
    property bool on: false
    property var st: ({})
    property string what: ""
    // DISP: 0 the clock, 1 the supply, 2 the PA's temperature, 3 the signal;
    // -1 VFO B as usual.
    property int page: -1
    // Which of the three knobs: AF, PBT or KEYER / MIC; -1 none.
    readonly property int column: ({ NR: 0, NB: 0, MON: 0, NTCH: 1, CMP: 2, PITCH: 2, DLY: 2, PWR: 2 })[what] ?? -1
    readonly property var dsp: ({ NR: "NR", NB: "NB", NTCH: "ANF" })
    property int fresh: 0
    onOnChanged: if (!on) { what = ""; page = -1 }
    function start(name) { what = name; end.restart(); read.restart() }
    function stop() { what = ""; end.stop() }
    Timer { id: end; interval: 8000; onTriggered: aj.what = "" }
    // The radio's answer comes a moment later.
    Timer { id: read; interval: 300; onTriggered: aj.fresh++ }
    readonly property int processor: st.proc ? 1 + Engine.procLevel : 0
    readonly property string shown: {
        aj.fresh
        switch (what) {
        case "": return ""
        case "NR": case "NB": case "NTCH": return what + " " + Engine.dspLevel(dsp[what])
        case "MON": return "MON " + (Engine.monitor ? Engine.monitorGain : "OFF")
        case "CMP": return "CMP " + ["OFF", "NOR", "DX", "DX+"][processor]
        case "PITCH": return "PITCH " + Engine.cwPitch
        case "DLY": return "DLY " + (st.cw ? Engine.cwBreakInDelay : Engine.phone.voxDelay)
        case "PWR": return "PWR " + Engine.rfPower
        }
        return ""
    }
    function turn(steps) {
        const within = (v, lo, hi) => Math.max(lo, Math.min(hi, v))
        switch (what) {
        case "NR": case "NB": case "NTCH":
            Engine.setDspLevel(dsp[what], within(Engine.dspLevel(dsp[what]) + steps * 2, 0, 100)); break
        case "MON":
            if (!Engine.monitor) Engine.monitor = true
            Engine.monitorGain = within(Engine.monitorGain + steps * 2, 0, 100); break
        case "CMP": {
            const to = within(processor + steps, 0, 1 + Engine.procLevelMax)
            if (to > 0) Engine.procLevel = to - 1
            Engine.procEnabled = to > 0
            break
        }
        case "PITCH": Engine.cwPitch = within(Engine.cwPitch + steps * 10, 100, 1200); break
        case "DLY":
            if (st.cw) Engine.cwBreakInDelay = within(Engine.cwBreakInDelay + steps * 10, 0, 2000)
            else Engine.setPhone("voxDelay", within(Engine.phone.voxDelay + steps * 2, 0, 100))
            break
        case "PWR": Engine.rfPower = within(Engine.rfPower + steps, 0, 100); break
        }
        fresh++
        end.restart()
        read.restart()
    }
    // A key's tap: true when it is done here.
    function tapped(key) {
        if (!on) return false
        const was = what
        stop()
        if (key === "cmp" || key === "dly") {
            const name = key.toUpperCase()
            if (was !== name) start(name)
            return true
        }
        if (key === "disp") { page = page < 0 ? 1 : -1; return true }
        // As on the KX3: KHZ held three seconds locks, a tap of RATE unlocks.
        if (key === "rate" && Engine.locked) { Engine.locked = false; return true }
        return false
    }
    function held(key) {
        if (!on) return false
        stop()
        const name = ({ pre: "NR", attn: "NB", apf: "NTCH" })[key]
        if (name) {
            const wasOn = !!({ NR: st.nr, NB: st.nb, NTCH: st.notch })[name]
            Engine.kx3Key(key, true)
            if (!wasOn && Engine.dspKeys.indexOf(dsp[name]) >= 0) start(name)
            return true
        }
        if (key === "cmp") { start("PITCH"); return true }
        if (key === "spot") { Engine.cwTune = !Engine.cwTune; return true }
        return false
    }
    function scroll(steps) { page = (page + (steps > 0 ? 1 : 3)) % 4 }
}
