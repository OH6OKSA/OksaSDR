import QtQuick
import QtQuick.Layouts
import AetherMobile
import "AntennaNames.js" as Names

// Roadmap 558 (Ian Gilchrist VK1HF): a group of the Elecraft KX3's front
// panel keys, `group` naming which: "band" (BAND +, BAND −, FREQ ENT), "tx"
// (MSG, ATU TUNE, XMIT), "mode" (MODE to XIT), "dsp" (PRE to DLY) and "disp"
// (RATE, DISP). The tap's name in white and the hold's in yellow under it,
// as on the radio; what is on is lit: the key for the tap's function, the
// yellow name with a bar for the hold's. What they do: MobileEngineKx3.cpp.
Item {
    id: kk
    property string group: "band"
    // MSG: the page's macros panel.
    signal messages()
    // Engine.kx3State(), read once by the page for all of these blocks.
    property var st: ({})
    // The knob above a key sets it, and the display shows it (566 b).
    property var adjust: null
    // key, tap's name, hold's name ("" none), what a screen reader says.
    readonly property var groups: ({
        band: [["bandUp", "BAND +", "RCL", qsTr("Band up; hold for the memories")],
               ["bandDown", "BAND −", "STORE", qsTr("Band down; hold to store a memory")],
               ["freqEnt", "FREQ ENT", "", qsTr("Enter a frequency")]],
        tx: [["msg", "MSG", "REC", qsTr("Messages; hold to record or write one")],
             ["atu", "ATU TUNE", "ANT", qsTr("ATU tune; hold for the next antenna")],
             ["xmit", "XMIT", "TUNE", qsTr("Transmit on or off; hold for a tune carrier")]],
        mode: [["mode", "MODE", "ALT", qsTr("Next mode; hold for its alternate")],
               ["ab", "A/B", "REV", qsTr("Swap A and B; hold to listen on B")],
               ["data", "DATA", "TEXT", qsTr("Data mode; hold for decoded text")],
               ["aToB", "A▸B", "SPLIT", qsTr("Copy A to B; hold for split")],
               ["rit", "RIT", "PF1", qsTr("RIT; hold for function 1")],
               ["xit", "XIT", "PF2", qsTr("XIT; hold for function 2")]],
        dsp: [["pre", "PRE", "NR", qsTr("Preamplifier; hold for noise reduction")],
              ["attn", "ATTN", "NB", qsTr("Attenuator; hold for the noise blanker")],
              ["apf", "APF", "NTCH", qsTr("Audio peak filter; hold for the automatic notch")],
              ["spot", "SPOT", "CWT", qsTr("Tune onto the signal; hold to bring the display close")],
              ["cmp", "CMP", "PITCH", qsTr("Speech compression; hold for the CW pitch")],
              ["dly", "DLY", "VOX", qsTr("The delay's settings; hold for VOX or break-in")]],
        disp: [["rate", "RATE", "KHZ", qsTr("Next tuning step; hold for 1 kHz")],
               ["disp", "DISP", "MENU", qsTr("Display settings; hold for Radio Setup")]]
    })
    function on(key) {
        switch (key) {
        case "xmit": return Engine.pttLatched
        case "atu": return Engine.atuTuned
        case "data": return !!kk.st.data
        case "rit": return Engine.ritOn
        case "xit": return Engine.xitOn
        case "pre": return kk.st.gain > 0
        case "attn": return kk.st.gain < 0
        case "apf": return !!kk.st.apf
        case "cmp": return !!kk.st.proc
        case "disp": return !!kk.adjust && kk.adjust.page >= 0
        }
        return false
    }
    function holdOn(key) {
        switch (key) {
        case "xmit": return Engine.tuning
        case "ab": return !!kk.st.rev
        case "data": return !!kk.st.text
        case "aToB": return !!kk.st.split
        case "pre": return !!kk.st.nr
        case "attn": return !!kk.st.nb
        case "apf": return !!kk.st.notch
        case "spot": return kk.adjust && kk.adjust.on ? Engine.cwTune : !!kk.st.cwt
        case "dly": return !!kk.st.vox
        case "rate": return !!kk.st.khz
        }
        return false
    }
    function shown(key, name) {
        // The preamplifier's step and the antenna in use, as the KX3's display
        // tells them.
        // The panel's own words in the real look: its display tells the rest.
        const plate = { bandUp: "BAND+", bandDown: "BAND−", freqEnt: "FREQ\nENT", atu: "ATU\nTUNE", ab: "A / B", aToB: "A ► B" }
        if (Theme.lcd) return plate[key] || name
        if (key === "pre" && kk.st.gain > 0) return "PRE " + kk.st.gain
        if (key === "attn" && kk.st.gain < 0) return "ATTN " + (-kk.st.gain)
        return name
    }
    GridLayout {
        anchors.fill: parent
        anchors.margins: 3
        rowSpacing: 6
        columnSpacing: 6
        columns: kk.group === "dsp" ? 6
                 : kk.group === "mode" ? (kk.width > kk.height * 3 ? 6 : 2)
                 : kk.group === "disp" ? (kk.width > kk.height * 1.2 ? 2 : 1)
                 : (kk.width > kk.height * 1.3 ? 3 : 1)
        Repeater {
            model: kk.groups[kk.group]
            MaestroKey {
                id: k
                required property var modelData
                readonly property string key: modelData[0]
                objectName: "kx3:" + key
                text: kk.shown(key, modelData[1])
                sub: key === "atu" && kk.st.ant && !Theme.lcd ? Names.antennaShort(kk.st.ant, Engine.antennaNames) : modelData[2]
                subColor: Theme.light && !Theme.lcd ? "#7a5600" : "#f0c94a"
                subLit: kk.holdOn(key)
                legend: true
                faceUp: Theme.lcd ? (kk.group === "dsp" || kk.group === "tx" ? "#25292e" : "#5a6068")
                        : Theme.light || !Theme.real ? Theme.buttonFace : kk.group === "dsp" ? "#25292e" : "#4a5057"
                faceOn: key === "xmit" ? Theme.transmit : key === "atu" ? Theme.good : Theme.buttonFaceOn
                checked: kk.on(key)
                Accessible.name: modelData[3]
                onClicked: {
                    if (kk.adjust && kk.adjust.tapped(key)) return
                    if (key === "msg") kk.messages()
                    else Engine.kx3Key(key, false)
                }
                // KHZ held on: the KX3's lock.
                Timer {
                    interval: 3000
                    running: k.pressed && k.key === "rate" && !!kk.adjust && kk.adjust.on
                    // The hold before it had turned KHZ on: back.
                    onTriggered: { Engine.kx3Key("rate", true); Engine.locked = true }
                }
                onPressAndHold: {
                    if (kk.adjust && kk.adjust.held(key)) return
                    if (key === "msg") Engine.kx3Key("rec", true)
                    else if (key === "ab") Engine.kx3Key("rev", true)
                    else if (modelData[2].length > 0) Engine.kx3Key(key, true)
                }
                onReleased: if (key === "ab") Engine.kx3Key("rev", false)
                onCanceled: if (key === "ab") Engine.kx3Key("rev", false)
                // A page built anew (a turned device) under a held REV.
                Component.onDestruction: if (key === "ab") Engine.kx3Key("rev", false)
            }
        }
    }
}
