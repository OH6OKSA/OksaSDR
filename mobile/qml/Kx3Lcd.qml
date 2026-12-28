import QtQuick
import AetherMobile
import "AntennaNames.js" as Names

// Roadmap 566 (b) (Ian Gilchrist VK1HF, with a picture of the radio): the
// KX3's one display: the S meter over the SWR and RF bars, the filter's shape
// under them, VFO A, the small signs, and VFO B or the UTC clock. Amber with
// dark segments in the real look, a plain panel in the simple one.
Item {
    id: lcd
    objectName: "kx3Lcd"
    // Engine.kx3State(), read once by the page for all the KX3 blocks.
    property var st: ({})
    property var formatMhz
    // What a knob sets or DISP shows, in VFO B's place (Kx3Adjust).
    property var adjust: null
    signal frequencyTapped()
    signal modeTapped()

    readonly property bool amber: Theme.lcd
    readonly property color ink: amber ? "#1a1206" : Theme.text
    readonly property real ghost: amber ? 0.1 : 0.16
    function slice(letter) { return Engine.slices.find(s => s.letter === letter) || null }
    readonly property var a: slice("A") || Engine.slices.find(s => s.active) || null
    readonly property var b: slice("B")
    readonly property bool tx: Engine.transmitting
    // "RIT +120": the offset the OFS knob turns.
    function offset(name, on, hz) { return on && hz !== 0 ? name + (hz > 0 ? " +" : " −") + Math.abs(hz) : name }
    // S1..S9 on the first 45 %, then +20, +40 and +60 dB.
    readonly property real sPart: {
        const over = Engine.sMeterDbm + 73
        return over <= 0 ? Math.max(0, (over + 48) / 48) * 0.45 : Math.min(1, 0.45 + over / 60 * 0.55)
    }
    // CWT: the upper half of the S meter shows how far off a CW signal is,
    // its middle box on the pitch (the KX3's manual, page 13).
    readonly property bool cwt: Engine.cwTune && Engine.cwMode && !tx
    readonly property int cwtBox: Engine.cwTuneNow.signal ? 18 + Math.max(-5, Math.min(5, Math.round((Engine.cwTuneNow.hz || 0) / 13.4))) : -1
    readonly property string instead: {
        if (!adjust) return ""
        if (adjust.shown.length > 0) return adjust.shown
        switch (adjust.page) {
        case 1: return Engine.supplyVolts > 0 ? Engine.supplyVolts.toFixed(1) + " V" : "– V"
        case 2: return Engine.paTempC > 0 ? "PA " + Math.round(Engine.paTempC) + " °C" : "PA – °C"
        case 3: return Math.round(Engine.sMeterDbm) + " dBm"
        }
        return ""
    }
    readonly property bool clockOn: b === null || (!!adjust && adjust.page === 0)
    readonly property real swrPart: Engine.swrValid ? Math.min(1, Math.max(0, (Engine.swr - 1) / 2)) : 0
    readonly property real rfPart: Math.min(1, Math.max(0, Engine.forwardPowerW / 100))
    readonly property real pad: Math.max(8, height * 0.055)
    readonly property real leftW: width * 0.29
    readonly property real rightW: Math.max(34, width * 0.085)
    readonly property real midX: pad + leftW + width * 0.02
    readonly property real midW: width - midX - rightW - pad
    readonly property real digitA: Math.max(14, Math.min(height * 0.4, midW / 6.3))
    // Room for nine digits beside the signs left of them.
    readonly property real digitB: Math.max(10, Math.min(digitA * 0.72, height * 0.27, (midW - receiveSigns.width - small) / 7))
    readonly property real small: Math.max(9, Math.min(height * 0.064, width * 0.0175))

    Rectangle {
        anchors.fill: parent
        radius: 6
        gradient: Gradient {
            GradientStop { position: 0; color: lcd.amber ? "#ffb23e" : Theme.surface }
            GradientStop { position: 1; color: lcd.amber ? "#f0982a" : Theme.surface }
        }
        border.width: lcd.amber ? 0 : 1
        border.color: Theme.surfaceRaised
        RealLight { pic: "well"; pad: 3; edge: 36 }
    }

    component Sign: Text {
        property bool on: true
        color: lcd.ink
        opacity: on ? 1 : lcd.ghost
        font.pixelSize: lcd.small
        font.bold: true
    }
    component Blocks: Row {
        property real part: 0
        property int count: 12
        property int single: -2
        spacing: 2
        Repeater {
            model: parent.count
            Rectangle {
                required property int index
                width: (parent.width - (parent.count - 1) * 2) / parent.count
                height: parent.height
                color: lcd.ink
                opacity: (parent.single > -2 && index >= 12 ? index === parent.single
                          : parent.part * parent.count > index + 0.5) ? 1 : lcd.ghost
            }
        }
    }

    // ---- S meter, SWR and RF ----
    Item {
        id: bars
        x: lcd.pad
        y: lcd.pad
        width: lcd.leftW
        height: lcd.height * 0.44
        readonly property real barH: Math.max(8, height * 0.26)
        Repeater {
            model: [["S1", 0], ["3", 0.1125], ["5", 0.225], ["7", 0.3375], ["9", 0.45], ["+20", 0.633], ["40", 0.817], ["60", 1]]
            Sign {
                required property var modelData
                required property int index
                x: Math.max(0, Math.min(bars.width - width, bars.width * modelData[1] - (index === 0 ? 0 : width / 2)))
                y: 0
                text: modelData[0]
                visible: !lcd.cwt || modelData[1] < 0.5
                font.pixelSize: lcd.small * 0.92
            }
        }
        Sign { visible: lcd.cwt; x: bars.width * 18.5 / 24 - width / 2; text: "CWT ▼"; font.pixelSize: lcd.small * 0.92 }
        Blocks { id: sBar; single: lcd.cwt ? lcd.cwtBox : -2; y: lcd.small * 1.35; width: parent.width; height: bars.barH; count: 24; part: lcd.tx ? 0 : lcd.sPart }
        Blocks { y: sBar.y + bars.barH + 3; width: parent.width * 0.4; height: bars.barH; count: 9; part: lcd.tx ? lcd.swrPart : 0 }
        Blocks { x: parent.width * 0.46; y: sBar.y + bars.barH + 3; width: parent.width * 0.54; height: bars.barH; count: 13; part: lcd.tx ? lcd.rfPart : 0 }
        Repeater {
            model: [["SWR", 0], ["2", 0.2], ["3", 0.385], ["RF", 0.485], ["50", 0.73], ["100", 0.97]]
            Sign {
                required property var modelData
                x: Math.max(0, Math.min(bars.width - width, bars.width * modelData[1] - (modelData[1] === 0 ? 0 : width / 2)))
                y: sBar.y + bars.barH * 2 + 6
                text: modelData[0]
                font.pixelSize: lcd.small * 0.92
            }
        }
    }
    // ---- The filter: its edges on a line of 0 to 4 kHz (CW round the middle) ----
    Canvas {
        id: shape
        x: lcd.pad
        y: lcd.height * 0.58
        width: lcd.leftW
        height: lcd.height * 0.4 - lcd.pad - lcd.small * 1.3
        readonly property real lo: Math.min(Math.abs(Engine.filterLow), Math.abs(Engine.filterHigh))
        readonly property real hi: Math.max(Math.abs(Engine.filterLow), Math.abs(Engine.filterHigh))
        readonly property bool round: Engine.filterLow < 0 && Engine.filterHigh > 0
        readonly property real span: Math.max(4000, (round ? 2 * hi : hi) * 1.15)
        readonly property color ink: lcd.ink
        onLoChanged: requestPaint()
        onHiChanged: requestPaint()
        onRoundChanged: requestPaint()
        onInkChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"); c.reset()
            const w = width, h = height, base = h - 4, top = Math.max(h * 0.1, base - w * 0.3)
            const at = (f) => w * 0.06 + (f / span) * w * 0.88
            const x0 = round ? at(span / 2 + Engine.filterLow) : at(lo), x1 = round ? at(span / 2 + Engine.filterHigh) : at(hi)
            c.fillStyle = ink; c.strokeStyle = ink
            c.fillRect(0, base, w, 2)
            for (let i = 0; i <= 4; ++i) c.fillRect(at(span * i / 4) - 1, base - 4, 2, 4)
            const slant = Math.min((x1 - x0) * 0.22, h * 0.45)
            c.beginPath(); c.moveTo(x0, base); c.lineTo(x0 + slant, top); c.lineTo(x1 - slant, top); c.lineTo(x1, base); c.closePath()
            c.globalAlpha = 0.9; c.fill(); c.globalAlpha = 1
        }
    }
    Sign {
        x: lcd.pad
        width: lcd.leftW
        horizontalAlignment: Text.AlignHCenter
        y: lcd.height - lcd.pad - height
        text: qsTr("%1 to %2 Hz").arg(Engine.filterLow).arg(Engine.filterHigh)
        font.pixelSize: lcd.small * 0.92
    }

    // ---- VFO A, the signs, VFO B or the clock ----
    readonly property real rowsH: digitA + small * 1.4 + digitB + 8
    readonly property real space: Math.max(0, (height - 2 * pad - rowsH) / 4)
    SegmentText {
        id: segA
        anchors.right: parent.right
        anchors.rightMargin: lcd.rightW + lcd.pad
        y: lcd.pad + lcd.space
        width: implicitWidth + 6
        height: lcd.digitA + 4
        digitH: lcd.digitA
        text: lcd.a && lcd.formatMhz ? lcd.formatMhz(lcd.a.frequency) : ""
        ink: lcd.ink
        ghost: lcd.amber ? 0.07 : 0.05
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Frequency %1 kHz").arg(lcd.a ? (lcd.a.frequency * 1000).toFixed(3) : "")
        Accessible.description: qsTr("Opens frequency entry")
        Accessible.onPressAction: lcd.frequencyTapped()
        TapHandler { onTapped: lcd.frequencyTapped() }
    }
    // Under A what it transmits with, left of B how it receives.
    Row {
        id: signs
        x: lcd.midX
        y: segA.y + segA.height + lcd.space
        spacing: lcd.small * 1.1
        Sign { text: lcd.st.ant ? Names.antennaShort(lcd.st.ant, Engine.antennaNames) : "ANT1" }
        Sign { text: "ATU"; on: Engine.atuTuned }
        Sign { text: lcd.offset("RIT", Engine.ritOn, Engine.ritHz); on: Engine.ritOn }
        Sign { text: lcd.offset("XIT", Engine.xitOn, Engine.xitHz); on: Engine.xitOn }
        Sign { text: "SPLIT"; on: !!lcd.st.split }
        Sign { text: "CMP"; on: !!lcd.st.proc }
        Sign { text: "VOX"; on: !!lcd.st.vox }
    }
    Grid {
        id: receiveSigns
        x: lcd.midX
        anchors.verticalCenter: segB.verticalCenter
        columns: 3
        columnSpacing: lcd.small * 0.9
        rowSpacing: lcd.small * 0.35
        Sign { text: Engine.agcMode === "off" ? "AGC" : "AGC-" + Engine.agcMode.charAt(0).toUpperCase(); on: Engine.agcMode !== "off" }
        Sign { text: lcd.st.gain > 0 ? "PRE " + lcd.st.gain : "PRE"; on: lcd.st.gain > 0 }
        Sign { text: lcd.st.gain < 0 ? "ATT " + (-lcd.st.gain) : "ATT"; on: lcd.st.gain < 0 }
        Sign { text: "NB"; on: !!lcd.st.nb }
        Sign { text: "NR"; on: !!lcd.st.nr }
        Sign { text: "APF"; on: !!lcd.st.apf }
        Sign { text: "NTCH"; on: !!lcd.st.notch }
        Sign { objectName: "kx3LcdLock"; text: "LOCK"; on: Engine.locked }
    }
    property string clock: ""
    Timer {
        interval: 1000
        repeat: true
        triggeredOnStart: true
        running: lcd.visible && lcd.clockOn
        onTriggered: lcd.clock = new Date().toISOString().slice(11, 19)
    }
    SegmentText {
        id: segB
        anchors.right: segA.right
        y: lcd.height - lcd.pad - lcd.space - height
        width: implicitWidth + 6
        height: lcd.digitB + 4
        digitH: lcd.digitB
        visible: lcd.instead.length === 0
        text: !lcd.clockOn ? (lcd.formatMhz ? lcd.formatMhz(lcd.b.frequency) : "") : lcd.clock
        ink: lcd.ink
        ghost: lcd.amber ? 0.07 : 0.05
        Accessible.role: Accessible.StaticText
        Accessible.name: !lcd.clockOn ? qsTr("VFO B %1 kHz").arg((lcd.b.frequency * 1000).toFixed(3)) : qsTr("UTC %1").arg(lcd.clock)
    }

    Sign {
        objectName: "kx3LcdInstead"
        visible: lcd.instead.length > 0
        anchors.right: segB.right
        anchors.rightMargin: 6
        anchors.verticalCenter: segB.verticalCenter
        text: lcd.instead
        font.pixelSize: Math.round(lcd.digitB * 0.82)
        Accessible.role: Accessible.StaticText
        Accessible.name: lcd.instead
    }

    // ---- Right edge: the mode, which VFO, and the one that transmits ----
    component Badge: Rectangle {
        property string letter: ""
        property bool lit: true
        width: lcd.small * 1.7
        height: width
        radius: 3
        color: "transparent"
        border.color: lcd.ink
        border.width: 2
        opacity: lit ? 1 : lcd.ghost
        Sign { anchors.centerIn: parent; text: parent.letter; font.pixelSize: lcd.small * 1.1 }
    }
    readonly property real rightX: width - pad - rightW + small * 0.4
    Sign {
        id: modeSign
        objectName: "kx3LcdMode"
        x: lcd.rightX
        y: lcd.pad + lcd.space
        text: Engine.mode
        font.pixelSize: lcd.small * 1.25
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Mode %1").arg(Engine.mode)
        Accessible.onPressAction: lcd.modeTapped()
        TapHandler { margin: 14; onTapped: lcd.modeTapped() }
    }
    Badge { id: badgeA; x: lcd.rightX; y: segA.y + segA.height - height; letter: "A"; lit: !!lcd.a }
    Sign {
        x: badgeA.x
        y: (badgeA.y + badgeA.height + badgeB.y) / 2 - height / 2
        text: lcd.b && lcd.b.tx ? "▼ TX" : "▲ TX"
        on: !!(lcd.a && lcd.a.tx) || !!(lcd.b && lcd.b.tx)
        color: lcd.tx ? (lcd.amber ? "#a01010" : Theme.transmitText) : lcd.ink
    }
    Badge { id: badgeB; x: lcd.rightX; y: segB.y + segB.height - height; letter: "B"; visible: !lcd.clockOn && lcd.instead.length === 0 }
    Sign { x: lcd.rightX; y: segB.y + segB.height - height; visible: lcd.clockOn && lcd.instead.length === 0; text: "UTC" }
}
