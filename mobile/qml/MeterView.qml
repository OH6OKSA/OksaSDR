import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "MeterMarks.js" as MeterMarks

// One selectable meter face (SmartSDR style). Tap to choose what it shows.
// TX meters read only while the radio is on the air; otherwise they show "–".
Item {
    id: meter
    // Which remembered selection this face uses: "left" or "right", or
    // "left2" / "right2", the second reading: the lower bar in the two-bar
    // style, the inner face in the two-analog style.
    property string side: "left"
    // The bottom of the page's top row (its header: address, Setup ...
    // Disconnect) in window coordinates; 0 outside a page. The meter
    // chooser stays under it (roadmap 353).
    function pageHeaderBottom() {
        for (let p = meter.parent; p; p = p.parent) {
            if (p.header !== undefined && p.header && p.header.visible && p.header.height > 0)
                return p.header.mapToItem(null, 0, p.header.height).y
        }
        return 0
    }
    readonly property string baseSide: side.startsWith("right") ? "right" : "left"
    // Roadmap 424: the meter's place at its end (1-4; "left3" the third).
    readonly property int ordinal: side === "left2" || side === "right2" ? 2
                                 : side === "left3" || side === "right3" ? 3
                                 : side === "left4" || side === "right4" ? 4 : 1
    readonly property bool lower: ordinal > 1
    // How many meters a style shows at an end, and whether they are faces.
    function styleCount(st) {
        return st === "analog4" || st === "bars4" ? 4 : st === "analog3" || st === "bars3" ? 3
             : st === "two" || st === "analog2" ? 2 : 1
    }
    readonly property bool faces: style === "analog2" || style === "analog3" || style === "analog4"
    // How many of them the host has room for (0: not told); fewer than
    // chosen are said in the chooser.
    property int shownCount: 0
    // "analog", "bar", "two" (two bars) or "analog2" (two analog faces side
    // by side), the meter's own style.
    readonly property string style: baseSide === "left" ? Engine.meterStyleLeft : Engine.meterStyleRight
    property bool compact: false
    // Receive and transmit each have their own choice (e.g. S / SWR).
    readonly property bool txView: Engine.radioTransmitting || Engine.tuning || Engine.previewTx
    readonly property string rxKind: side === "left" ? Engine.meterLeft : side === "right" ? Engine.meterRight
                                   : side === "left2" ? Engine.meterLeft2 : side === "big1" ? Engine.meterBig1
                                   : side === "big2" ? Engine.meterBig2
                                   : side === "left3" ? Engine.meterLeft3 : side === "left4" ? Engine.meterLeft4
                                   : side === "right3" ? Engine.meterRight3 : side === "right4" ? Engine.meterRight4
                                   : Engine.meterRight2
    readonly property string txKind: side === "left" ? Engine.meterLeftTx : side === "right" ? Engine.meterRightTx
                                   : side === "left2" ? Engine.meterLeft2Tx : side === "big1" ? Engine.meterBig1Tx
                                   : side === "big2" ? Engine.meterBig2Tx
                                   : side === "left3" ? Engine.meterLeft3Tx : side === "left4" ? Engine.meterLeft4Tx
                                   : side === "right3" ? Engine.meterRight3Tx : side === "right4" ? Engine.meterRight4Tx
                                   : Engine.meterRight2Tx
    // False for a bar with no style of its own (Big buttons' "big1" /
    // "big2"): its chooser offers only what it shows.
    property bool styleChoice: true
    readonly property string kind: txView ? txKind : rxKind
    // Roadmap 319 b: in receive the microphone's audio is run through the
    // voice chain and measured only while a Mic face shows (also with
    // something over the app for a moment or, on a desktop, another window
    // in front: the microphone stays open then, and the face can be seen).
    readonly property bool micLevelShown: visible && kind === "Mic"
                                          && Qt.application.state !== Qt.ApplicationSuspended
                                          && Qt.application.state !== Qt.ApplicationHidden
    onMicLevelShownChanged: Engine.watchMicLevel(meter, micLevelShown)
    Component.onCompleted: Engine.watchMicLevel(meter, micLevelShown)
    Component.onDestruction: Engine.watchMicLevel(meter, false)

    implicitWidth: compact ? 120 : 180
    // Its lit window in the real look (roadmap 566, 574).
    Loader {
        z: -1
        anchors.fill: parent
        anchors.margins: -3
        active: Theme.real
        source: "RealMeterWindow.qml"
    }
    // Where space is short (iPhone landscape) the host can ask for bars.
    property bool analogAllowed: true
    // Analog stays analog while transmitting too.
    // Roadmap 582: one face with every scale; where it would be too low to
    // read, the analog face of the picked quantity.
    readonly property bool allScales: style === "all" && !lower && analogAllowed && width >= 180 && height >= 80
    readonly property bool analog: ((style === "analog" || style === "all") && !lower || faces) && analogAllowed
    // The bar's height from the host (0: the normal).
    property real slimHeight: 0
    // Height of an analog face; the host sizes it to the space available.
    property real faceHeight: compact ? 66 : 92
    implicitHeight: analog ? faceHeight : slimHeight > 0 ? slimHeight : (compact ? 40 : 50)
    // Width the analog face needs at its height (no empty sides).
    readonly property real analogFitWidth: style === "all" && !lower ? faceHeight * 2.45 : gauge.fitWidth

    // The amplifier's readings are offered while one is set up.
    // An RF2K-S set up in Radio Setup, else a KPA1500 set up there, else a
    // KPA500, or else a PGXL the radio reports.
    // Roadmap 313: the devices' bools, not their maps (every reading).
    readonly property bool kpaAmp: !Engine.hasAmp && Engine.hasKpa
    readonly property bool kpa500Amp: !Engine.hasAmp && !kpaAmp && Engine.hasKpa500
    // Roadmap 480: a KM3KM Mercury LUX on a serial port.
    readonly property bool luxAmp: !Engine.hasAmp && !kpaAmp && !kpa500Amp && Engine.hasLux
    readonly property bool pgxlAmp: !Engine.hasAmp && !kpaAmp && !kpa500Amp && !luxAmp && Engine.hasPgxl
    readonly property bool ampSet: Engine.hasAmp || kpaAmp || kpa500Amp || luxAmp || pgxlAmp
    function ampLive(v) {
        return (pgxlAmp ? !!Engine.pgxl.metersLive
                : luxAmp ? Engine.lux.state === "connected"
                : kpaAmp ? Engine.kpa.state === "connected"
                : kpa500Amp ? Engine.kpa500.state === "connected" : Engine.amp.state === "connected") && v !== undefined
    }
    // A PGXL in OPERATE: the radio's power meter shows its output on the
    // desktop's 2 kW scale (in STANDBY the exciter's own, as before).
    // Read only by a Power meter: every other meter would follow each PGXL
    // reading too (roadmap 310).
    readonly property bool pgxlOperating: kind === "Power" && !!Engine.pgxl.present && !!Engine.pgxl.operate
                                          && !!Engine.pgxl.metersLive

    // value, min, max, text, alarm level and whether the reading is live
    readonly property var reading: {
        const tx = Engine.radioTransmitting
        // The amplifier's readings (an RF2K-S, Radio Setup › Amp) on its own
        // display's scales: forward 0-1600 W, reflected 0-200 W red from
        // 2:1 at the present power, SWR red from 2:1. Temperature red from
        // 70 °C (it trips to standby at 72 °C: ARRL's review, QST Nov 2022);
        // voltage and current around its 50 V PA, no alarm level known.
        // A PGXL's own scales are the desktop applet's: 0-2000 W red from
        // 1500, current 0-70 A red from 60, its 50 V supply. A KPA1500 (a
        // 1500 W amplifier, 50 V PA) on the RF2K-S's scales, current to 70 A
        // (the reference's example reads 61 A); temperature 0-120 °C red from
        // 100 (its heat sink is rated 110 °C and faults at 112 °C, the
        // owner's manual). A KPA500 (500 W, its 60 V PA supply) on 0-600 W,
        // reflected 0-100 W, current to 25 A; no temperature alarm level
        // known (its own HI TEMP fault guards it).
        const amp = kind.indexOf("Amp ") === 0 ? (pgxlAmp ? Engine.pgxl : kpaAmp ? Engine.kpa
                                                  : kpa500Amp ? Engine.kpa500 : luxAmp ? Engine.lux : Engine.amp) : null
        const fwd = amp && amp.fwd !== undefined ? amp.fwd : 0
        switch (kind) {
        case "Amp power":
            return { v: fwd, min: 0, max: pgxlAmp ? 2000 : kpa500Amp ? 600 : 1600, live: ampLive(amp.fwd),
                     text: "Amp " + fwd.toFixed(0) + " W", red: kpa500Amp ? 550 : 1500 }
        case "Amp refl":
            return { v: amp.refl || 0, min: 0, max: kpa500Amp ? 100 : 200, live: ampLive(amp.refl),
                     text: "Refl " + (amp.refl || 0).toFixed(0) + " W",
                     red: fwd >= 1 ? Math.max(1, Math.round(fwd * 0.111)) : 1e9 }
        case "Amp SWR":
            return { v: fwd >= 1 ? (amp.swr || 1) : 1, min: 1, max: 3, live: ampLive(amp.swr) && fwd >= 1,
                     text: "SWR " + (fwd >= 1 && amp.swr !== undefined ? amp.swr.toFixed(2) : "–"), red: 2 }
        case "Amp temp":
            return { v: amp.temp || 0, min: 0, max: kpaAmp ? 120 : 100, live: ampLive(amp.temp),
                     text: "Amp " + (amp.temp || 0).toFixed(0) + " °C", red: kpaAmp ? 100 : kpa500Amp ? 1e9 : 70 }
        case "Amp volts":
            return { v: amp.volts || 0, min: 40, max: kpa500Amp ? 70 : 60, live: ampLive(amp.volts),
                     text: "Amp " + (amp.volts || 0).toFixed(1) + " V", red: 1e9 }
        case "Amp current":
            return { v: amp.amps || 0, min: 0, max: pgxlAmp || kpaAmp ? 70 : kpa500Amp ? 25 : 60, live: ampLive(amp.amps),
                     text: "Amp " + (amp.amps || 0).toFixed(1) + " A", red: 1e9 }
        // A KPA1500's fans: their speed now, 0 (off) to 5, and the minimum
        // set for them (the Amp tab's Fan minimum).
        case "Amp fan":
            return { v: amp.fan || 0, min: 0, max: 5, live: ampLive(amp.fan),
                     text: "Fan " + (amp.fan !== undefined ? amp.fan : "–")
                           + (amp.fanMin !== undefined ? " (min " + amp.fanMin + ")" : ""), red: 1e9 }
        // A Tuner Genius XL: the power through it on the desktop applet's
        // 0-2000 W, SWR red from 2.5 (– below 5 W).
        case "Tuner power":
            return { v: Engine.tgxl.fwd || 0, min: 0, max: 2000, live: !!Engine.tgxl.present,
                     text: "Tuner " + (Engine.tgxl.fwd || 0).toFixed(0) + " W", red: 1500 }
        // A KAT500 (no Tuner Genius XL): its SWR, the last it measured, while
        // the radio transmits.
        case "Tuner SWR": {
            // Roadmap 496 (Larry Averbeck): in receive, the SWR last read in
            // transmit on this band as a mark and a number with its age
            // ("1.35 · 12 min"; on a narrow meter "1.35"), or "not read yet"
            // ("none"), a reminder to check it.
            const last = Engine.tunerSwrLast
            const idle = last.swr !== undefined
                ? { last: last.swr, idle: Number(last.swr).toFixed(2) + " · " + qsTr("%1 min").arg(last.age),
                    idleShort: Number(last.swr).toFixed(2) }
                : { idle: qsTr("not read yet"), idleShort: qsTr("none") }
            // An RF2K-S's or KPA1500's own ATU (roadmap 285): the
            // amplifier's SWR as Amp SWR reads it (it reports no other).
            if (!Engine.tgxl.present && !Engine.kat500.set) {
                const t = Engine.amp.set ? Engine.amp : Engine.kpa
                const tf = t.fwd !== undefined ? t.fwd : 0
                const tlive = t.state === "connected" && t.swr !== undefined && tf >= 1
                return Object.assign({ v: tlive ? Math.max(1, t.swr) : 1, min: 1, max: 3, live: tlive,
                         text: "SWR " + (tlive ? Number(t.swr).toFixed(2) : "–"), red: 2 }, tlive ? {} : idle)
            }
            if (!Engine.tgxl.present) {
                const k = Engine.kat500
                const live = k.state === "connected" && Engine.radioTransmitting && k.swr !== undefined
                return Object.assign({ v: live ? Math.max(1, k.swr) : 1, min: 1, max: 3, live: live,
                         text: "SWR " + (live ? Number(k.swr).toFixed(2) : "–"), red: 2.5 }, live ? {} : idle)
            }
            const on = (Engine.tgxl.fwd || 0) >= 5
            return Object.assign({ v: on ? Math.max(1, Engine.tgxl.swr || 1) : 1, min: 1, max: 3, live: !!Engine.tgxl.present && on,
                     text: "SWR " + (on ? Number(Engine.tgxl.swr || 1).toFixed(2) : "–"), red: 2.5 }, on ? {} : idle)
        }
        case "S":
            return { v: Engine.sMeterDbm, min: -127, max: -13, live: true, text: Engine.sMeterText, red: 1e9 }
        // RADE's SNR while it decodes (Scott L Stanford) on 0-20 dB; – until
        // it is synced.
        case "SNR": {
            const rade = Engine.radeStatus
            const synced = Engine.rade && !!rade.synced
            const snr = rade.snr || 0
            return { v: Math.max(0, Math.min(20, snr)), min: 0, max: 20, live: synced,
                     text: "SNR " + (synced ? snr + " dB" : "–"), red: 1e9 }
        }
        case "Power": {
            // As the desktop's gauge: 0-120 W red from 100, an Aurora or a
            // radio over 100 W 0-600 red from 500, QRP (20 W or less) to
            // 1.2 times its power, red from it.
            const rated = Engine.ratedPowerW
            const scale = pgxlOperating ? 2000 : rated > 100 ? 600 : rated > 0 && rated <= 20 ? rated * 1.2 : 120
            const watts = pgxlOperating ? Engine.pgxl.fwd : Engine.forwardPowerW
            return { v: watts, min: 0, max: scale, live: tx,
                     text: watts.toFixed(0) + " W", red: pgxlOperating ? 1500 : scale * 5 / 6 }
        }
        case "SWR":
            return { v: Engine.swrValid ? Engine.swr : 1, min: 1, max: 3, live: tx && Engine.swrValid,
                     text: "SWR " + (Engine.swrValid ? Engine.swr.toFixed(1) : "–"), red: 2.5 }
        case "ALC": {
            // Roadmap 474 (the user's FT8 photo, 2026-12-21; measured on the
            // FLEX that day: FTx TX level 0 dB reads -0.8 to -1.0 dB, -3 dB
            // -3.8, -6 dB -6.8, never above 0): in the data modes the full
            // level is right, so red only where the radio's ALC acts (0 dB);
            // in voice red from -3 dB as before.
            const data = ["DIGU", "DIGL", "RTTY"].indexOf(Engine.mode) >= 0
            return { v: Engine.alcDbfs, min: -20, max: 0, live: tx && Engine.alcAvailable,
                     text: "ALC " + meter.dbText(Engine.alcDbfs, -20), red: data ? 0 : -3 }
        }
        case "Mic":
            return { v: Engine.micLevelDbfs, min: -40, max: 0, live: Engine.micMeterLive,
                     text: "Mic " + meter.dbText(Engine.micLevelDbfs, -40), red: -3 }
        case "Comp":
            return { v: Engine.compressionDb, min: 0, max: 25, live: tx && Engine.procEnabled,
                     text: Math.round(Engine.compressionDb) > 0 ? "Comp −" + Engine.compressionDb.toFixed(0) + " dB" : "Comp 0 dB", red: 1e9 }
        case "PA temp":
            return { v: Engine.paTempC, min: 0, max: 120, live: Engine.hasPaTemp,
                     text: "Temp " + Engine.paTempC.toFixed(0) + " °C", red: 70 }
        case "Volts":
            return { v: Engine.supplyVolts, min: 10, max: 16, live: Engine.hasSupplyVolts,
                     text: Engine.supplyVolts.toFixed(1) + " V", red: 15 }
        // Where the antenna points (roadmap 184): north at both ends of the
        // scale; no alarm level.
        case "Heading": {
            const rot = Engine.rotator
            const on = rot.link === "on" && !!rot.known
            return { v: on ? rot.heading : 0, min: 0, max: 360, live: on,
                     text: "Az " + (on ? (Math.round(rot.heading) % 360) + "°" : "–"), red: 1e9 }
        }
        // The radio's main fan (John N1JM): its speed, on a scale to 2000 RPM
        // that grows when the fan runs faster (the engine's); no alarm level
        // known.
        case "Fan":
            return { v: Engine.mainFanRpm, min: 0, max: Engine.mainFanMaxRpm > 0 ? Engine.mainFanMaxRpm : 2000,
                     live: Engine.mainFanLive, text: "Fan " + Engine.mainFanRpm.toFixed(0) + " RPM", red: 1e9 }
        }
        return { v: 0, min: 0, max: 1, live: false, text: kind, red: 1e9 }
    }

    // A dB reading below the scale reads "< min" rather than a raw floor
    // value such as -150 dB (no signal at all, e.g. ALC during TUNE).
    function dbText(v, min) {
        return v < min ? "< " + min + " dB" : v.toFixed(0) + " dB"
    }

    // Peak hold, as the desktop S meter's decay choice (Engine.meterPeakHold,
    // shared by both meters): the highest reading stays, then falls back
    // toward the current one. Fast 0.2 s then 20 dB/s, Medium 0.5 s then
    // 10 dB/s, Slow 1 s then 5 dB/s; other scales fall in the same time for
    // their span as the S meter's 114 dB. It starts over whenever the meter
    // shows another quantity (receive/transmit switch, a new choice) or stops
    // reading, so one scale's peak never lands on another's.
    // A heading has no peak.
    readonly property bool peakOn: Engine.meterPeakHold > 0 && kind !== "Heading"
    readonly property int peakHoldMs: [0, 200, 500, 1000][Engine.meterPeakHold]
    readonly property real peakFallDbPerSec: [0, 20, 10, 5][Engine.meterPeakHold]
    property real peak: reading.min
    property double peakHoldUntil: 0
    readonly property real currentValue: reading.live ? reading.v : reading.min
    readonly property string scaleKey: reading.min + "/" + reading.max + "/" + reading.live
    function resetPeak() {
        peak = currentValue
        peakHoldUntil = 0
    }
    onScaleKeyChanged: Qt.callLater(resetPeak)
    onPeakOnChanged: Qt.callLater(resetPeak)
    // Deferred: written while currentValue's binding evaluates (e.g. for
    // the peak tick's visibility), peak would loop back into that binding.
    function updatePeak() {
        if (currentValue >= peak) {
            peak = currentValue
            peakHoldUntil = Date.now() + peakHoldMs
        }
    }
    onCurrentValueChanged: Qt.callLater(updatePeak)
    Timer {
        interval: 100
        repeat: true
        running: meter.peakOn && meter.reading.live && meter.peak > meter.currentValue
        onTriggered: {
            if (Date.now() < meter.peakHoldUntil) return
            const fall = (meter.reading.max - meter.reading.min) * meter.peakFallDbPerSec / 114 * 0.1
            meter.peak = Math.max(meter.currentValue, meter.peak - fall)
        }
    }

    // Only while it is the chosen style: a face not shown costs nothing.
    Loader {
        anchors.fill: parent
        active: meter.allScales
        sourceComponent: AllScalesGauge {
            kind: meter.kind
            value: meter.reading.v
            min: meter.reading.min
            max: meter.reading.max
            red: meter.reading.red
            shortName: meter.shortNames[meter.kind] || meter.kind
            peak: meter.peakOn && meter.reading.live ? meter.peak : NaN
            live: meter.reading.live
            text: meter.reading.text
            ampSet: meter.allScales && meter.ampSet
            readonly property var ampNow: !ampSet ? ({}) : meter.pgxlAmp ? Engine.pgxl : meter.kpaAmp ? Engine.kpa
                                        : meter.kpa500Amp ? Engine.kpa500 : meter.luxAmp ? Engine.lux : Engine.amp
            ampAmps: ampNow.amps || 0
            ampMax: meter.pgxlAmp || meter.kpaAmp ? 70 : meter.kpa500Amp ? 25 : 60
            ampLive: ampSet && meter.ampLive(ampNow.amps)
        }
    }
    AnalogGauge {
        id: gauge
        anchors.fill: parent
        visible: meter.analog && !meter.allScales
        peak: meter.peakOn ? meter.peak : meter.reading.min
        compact: meter.compact
        kind: meter.kind
        value: meter.reading.v
        min: meter.reading.min
        max: meter.reading.max
        red: meter.reading.red
        live: meter.reading.live
        text: meter.reading.text
    }

    BarGauge {
        id: bars
        // The meter is one button that says the reading itself.
        Accessible.ignored: true
        anchors.fill: parent
        visible: !meter.analog
        kind: meter.kind
        value: meter.reading.v
        min: meter.reading.min
        max: meter.reading.max
        red: meter.reading.red
        live: meter.reading.live
        text: meter.reading.text
        peak: meter.peak
        showPeak: meter.peakOn
        // Roadmap 496: Tuner SWR's last reading in receive.
        lastMark: meter.reading.last !== undefined ? meter.reading.last : NaN
        idleText: meter.reading.idle === undefined ? "" : width < 200 && meter.reading.idleShort !== undefined ? meter.reading.idleShort : meter.reading.idle
        headerRightInset: (txTag.visible && !meter.analog ? txTag.width : barCaret.width) + 4
    }
    // Roadmap 325 (Larry Averbeck W9FLA): in receive, the reading the face
    // switches to in transmit, as a short red name ("SWR", "PWR"). On a bar it
    // takes the chooser caret's place, so the header keeps its room; on an
    // analog face it sits in the lower right corner in the scale's font, out
    // of the needle's swing (beyond its end angle) and under the end label.
    // Roadmap 352 (Larry Averbeck W9FLA: "I would avoid using all caps as
    // being harsh ... Pe, Pt and Pa ... Te and Ta and Ve and Va"; the user
    // chose his style, 2026-12-12): the quantity's letter and where it is
    // read, e the radio (exciter), t the tuner, a the amplifier.
    readonly property var shortNames: ({ "Power": "Pe", "Tuner power": "Pt", "Amp power": "Pa",
                                         "PA temp": "Te", "Amp temp": "Ta", "Volts": "Ve", "Amp volts": "Va",
                                         "SWR": "Se", "Tuner SWR": "St", "Amp SWR": "Sa", "Amp refl": "Ra",
                                         "Fan": "Fe", "Amp fan": "Fa", "Amp current": "Ia",
                                         "Heading": "Az", "ALC": "Alc", "Mic": "Mic", "Comp": "Comp", "S": "S", "SNR": "Snr" })
    readonly property string txShort: shortNames[txKind]
                                      || (txKind.indexOf("Amp ") === 0 ? txKind.charAt(4).toUpperCase() + "a" : txKind)
    readonly property bool txTagShown: !txView && txKind.length > 0 && txKind !== rxKind
    Label {
        id: txTag
        objectName: "meterTxTag"
        Accessible.ignored: true
        visible: meter.txTagShown
        text: meter.txShort
        color: Theme.lcd || Theme.warm ? "#8a1018" : Theme.transmitTag
        font.pixelSize: meter.analog ? gauge.fontPx : (meter.compact ? 9 : 10)
        font.bold: true
        // One binding each (no anchors): a face that turns from analog to a
        // bar moves it at once.
        x: meter.analog ? meter.width - width - 1 : meter.width - width
        // On a bar, on the value's baseline (the header's texts share one).
        y: meter.analog ? meter.height - height : headerMetrics.valueBaseline - baselineOffset
    }
    FontMetrics {
        id: headerMetrics
        font.pixelSize: bars.headerFont
        font.bold: true
        // The header's value text is centred in the header's height.
        readonly property real valueBaseline: (bars.headerHeight - height) / 2 + ascent
    }
    Caret {
        id: barCaret
        visible: !meter.analog && !txTag.visible
        anchors.right: parent.right
        y: Math.max(0, (bars.headerHeight - height) / 2)
        color: Theme.textDim
        size: meter.compact ? 9 : 11
    }

    // Open the chooser right under this meter; the popup's margins keep it
    // inside the window (the right meter's opens leftwards).
    TapHandler { onTapped: chooser.open() }
    // One button to a screen reader: what it measures and the reading.
    Accessible.role: Accessible.Button
    // The S unit too, as the face shows it: valueText is the dBm alone, so
    // "S meter: -73 dBm" was said under an S9.
    Accessible.name: qsTr("%1 meter: %2").arg(meter.kind === "S" ? qsTr("S") : MeterMarks.meterName(meter.kind, false))
                     .arg(meter.a11yReading)
    // The reading as the screen reader says it, refreshed once a second
    // while the meter shows: bound to the reading itself, the name was made
    // again with every meter packet (four meters, some 250 times a second,
    // the GUI thread's largest QML cost on 2026-12-05) for a text read only
    // when the meter has the screen reader's focus.
    property string a11yReading: ""
    Timer {
        interval: 1000
        repeat: true
        triggeredOnStart: true
        running: meter.visible
        onTriggered: meter.a11yReading = !meter.reading.live ? qsTr("no reading")
                                         : meter.kind === "S" ? meter.reading.text.trim().split(/\s+/).join(" ")
                                         : (meter.analog ? gauge.valueText : bars.valueText)
    }
    // Roadmap 325: the transmit reading named to a screen reader too.
    Accessible.description: (txTagShown ? qsTr("In transmit: %1. ").arg(MeterMarks.meterName(txKind, false)) : "")
                            + qsTr("Choose what the meter shows")
    Accessible.onPressAction: chooser.open()

    // Style and what the face shows in receive and in transmit, as the
    // app's buttons: the current choice of each is the dark (checked) one.
    Popup {
        id: chooser
        objectName: "meterChooser"
        // Opened by a tap on the meter: the screen reader goes in.
        property bool screenReaderFollows: true
        parent: meter
        y: meter.height + 4
        margins: Theme.spacing
        // Roadmap 353 (Larry Averbeck W9FLA: "I was in the meter window and
        // hit Close. It did and then the Disconnect button under it
        // activated"): a chooser too tall for the room under its meter was
        // pushed up over the top row, its Close right on Disconnect. It may
        // still rise over the meter and the rows under the top row (a meter
        // low in an own layout keeps its room), never over the page's top
        // row: below it, a taller one scrolls.
        onAboutToShow: topMargin = Math.max(Theme.spacing, meter.pageHeaderBottom())
        // Above the window's unsafe bottom (Android's navigation bar or a
        // OnePlus taskbar; the home indicator), as the pages keep: a tall
        // panel scrolls instead of going under it.
        bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        padding: Theme.spacing
        modal: false
        background: Rectangle {
            color: Theme.surface
            border.color: Theme.surfaceRaised
            radius: Theme.radius
            RealPaint {}
        }
        // Room for "2 analog" at a large iPad's font.
        readonly property real cellWidth: Math.max(Theme.buttonWidth * 0.9, 72)
        // Every choice keeps it open; the style buttons follow the title.
        contentItem: PanelContent {
            title: qsTr("Meter")
            panel: chooser
            rowSpacing: Theme.spacing / 2
            // Two bars: one over the other, each with its own receive and
            // transmit choice (the lower bar's from a tap on it).
            GridLayout {
                id: styleGrid
                visible: meter.styleChoice
                columns: Theme.phoneLayout ? choices.length : 3
                columnSpacing: 4
                rowSpacing: 4
                // One row for each: a single meter, faces side by side, bars.
                // Two or more faces, and the face with every scale (roadmap
                // 582), only where there can be room for them (not on a phone).
                readonly property var choices: Theme.phoneLayout
                    ? [{ label: qsTr("Analog"), style: "analog" }, { label: qsTr("Bar"), style: "bar" },
                       { label: qsTr("2 bars"), style: "two" }]
                      .concat(meter.style === "analog2" ? [{ label: qsTr("2 analog"), style: "analog2" }] : [])
                    : [{ label: qsTr("Analog"), style: "analog" }, { label: qsTr("All scales"), style: "all" },
                       { label: qsTr("Bar"), style: "bar" },
                       { label: qsTr("2 analog"), style: "analog2" }, { label: qsTr("3 analog"), style: "analog3" },
                       { label: qsTr("4 analog"), style: "analog4" },
                       { label: qsTr("2 bars"), style: "two" }, { label: qsTr("3 bars"), style: "bars3" },
                       { label: qsTr("4 bars"), style: "bars4" }]
                Repeater {
                    model: styleGrid.choices
                    delegate: AppButton {
                        required property var modelData
                        objectName: "meterStyle" + modelData.style
                        text: modelData.label
                        checked: meter.style === modelData.style
                        focusPolicy: Qt.NoFocus
                        readonly property int across: styleGrid.columns
                        Layout.preferredWidth: (chooser.cellWidth * 4 + 12 - 4 * (across - 1)) / across
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: {
                            // From a meter the new style has no place for, which goes away with it.
                            if (meter.styleCount(modelData.style) < meter.ordinal)
                                chooser.close()
                            Engine.setMeterStyle(meter.baseSide, modelData.style)
                        }
                    }
                }
            }
            Label { text: qsTr("Peak hold"); color: Theme.textDim; font.pixelSize: Math.round(Theme.buttonFont * 0.85) }
            RowLayout {
                spacing: 4
                Repeater {
                    model: [qsTr("Off"), qsTr("Fast"), qsTr("Medium"), qsTr("Slow")]
                    delegate: AppButton {
                        required property string modelData
                        required property int index
                        text: modelData
                        checked: Engine.meterPeakHold === index
                        focusPolicy: Qt.NoFocus
                        Layout.preferredWidth: chooser.cellWidth
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: Engine.meterPeakHold = index
                    }
                }
            }
            Label {
                visible: meter.styleChoice && ((meter.style === "analog" || meter.style === "all") && !meter.lower || meter.faces) && !meter.analogAllowed
                text: meter.faces ? qsTr("Two bars here: analog faces side by side need more room. They return where there is space.")
                                  : qsTr("Bars here: an analog face needs more room. It returns where there is space.")
                color: Theme.textDim
                font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                wrapMode: Text.Wrap
                Layout.preferredWidth: chooser.cellWidth * 4 + 8
            }
            Label {
                objectName: "meterFewer"
                visible: meter.styleChoice && meter.shownCount > 0 && meter.shownCount < meter.styleCount(meter.style)
                         && (meter.analogAllowed || !meter.faces)
                text: qsTr("%1 of %2 here: the others need more room at this end. They return where there is space.")
                      .arg(meter.shownCount).arg(meter.styleCount(meter.style))
                color: Theme.textDim
                font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                wrapMode: Text.Wrap
                Layout.preferredWidth: chooser.cellWidth * 4 + 8
            }
            Repeater {
                // With two bars each has its own choices.
                model: meter.side === "big1" ? [{ title: qsTr("Upper bar: receive"), tx: false }, { title: qsTr("Upper bar: transmit"), tx: true }]
                     : meter.side === "big2" ? [{ title: qsTr("Lower bar: receive"), tx: false }, { title: qsTr("Lower bar: transmit"), tx: true }]
                     : meter.ordinal > 2 ? [{ title: qsTr("Meter %1: receive").arg(meter.ordinal), tx: false },
                                            { title: qsTr("Meter %1: transmit").arg(meter.ordinal), tx: true }]
                     : meter.lower ? (meter.faces || meter.style === "bars3" || meter.style === "bars4"
                                      ? [{ title: qsTr("Second meter: receive"), tx: false }, { title: qsTr("Second meter: transmit"), tx: true }]
                                      : [{ title: qsTr("Lower bar: receive"), tx: false }, { title: qsTr("Lower bar: transmit"), tx: true }])
                     : meter.faces || meter.style === "bars3" || meter.style === "bars4"
                       ? [{ title: qsTr("First meter: receive"), tx: false }, { title: qsTr("First meter: transmit"), tx: true }]
                     : meter.style === "two" ? [{ title: qsTr("Upper bar: receive"), tx: false }, { title: qsTr("Upper bar: transmit"), tx: true }]
                     : [{ title: qsTr("Receive"), tx: false }, { title: qsTr("Transmit"), tx: true }]
                // Each in a framed box of its own with an RX / TX tag in the
                // slice / transmit colour, so where receive ends and transmit
                // begins shows at a glance (a dim title alone did not).
                delegate: Rectangle {
                    id: section
                    required property var modelData
                    readonly property color tagColor: modelData.tx ? Theme.transmitTag : Theme.sliceTag
                    color: Theme.background
                    border.color: Qt.darker(tagColor, 1.4)
                    radius: Theme.radius
                    // Full width also when a section has fewer choices.
                    implicitWidth: Math.max(sectionColumn.implicitWidth, chooser.cellWidth * 4 + 12) + 12
                    implicitHeight: sectionColumn.implicitHeight + 12
                    Layout.preferredWidth: implicitWidth
                    Layout.preferredHeight: implicitHeight
                    Layout.topMargin: Theme.spacing / 2
                    // The radio's readings, then the amplifier's under their
                    // own label (re-read only when an amplifier comes or goes).
                    readonly property var kinds: {
                        meter.ampSet
                        Engine.hasTgxl
                        Engine.hasKat500
                        Engine.rade
                        Engine.hasMainFan
                        Engine.rotators.length
                        return Engine.meterKindsFor(meter.side, section.modelData.tx)
                    }
                    readonly property var radioKinds: kinds.filter(k => k.indexOf("Amp ") !== 0 && k.indexOf("Tuner ") !== 0 && k !== "Heading")
                    readonly property var ampKinds: kinds.filter(k => k.indexOf("Amp ") === 0)
                    readonly property var tunerKinds: kinds.filter(k => k.indexOf("Tuner ") === 0)
                    readonly property var rotatorKinds: kinds.filter(k => k === "Heading")
                    ColumnLayout {
                        id: sectionColumn
                        x: 6
                        y: 6
                        spacing: Theme.spacing / 2
                        RowLayout {
                            spacing: 6
                            Rectangle {
                                color: section.tagColor
                                radius: 3
                                implicitWidth: tagText.implicitWidth + 10
                                implicitHeight: tagText.implicitHeight + 2
                                Label {
                                    id: tagText
                                    anchors.centerIn: parent
                                    text: section.modelData.tx ? qsTr("TX") : qsTr("RX")
                                    color: "#ffffff"
                                    font.bold: true
                                    font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                                }
                            }
                            Label {
                                text: section.modelData.title
                                color: Theme.text
                                font.bold: true
                                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                            }
                        }
                        // Roadmap 372 (Larry Averbeck W9FLA): the radio's own
                        // readings under "Exciter" (the e of 352's Pe, Se ...)
                        // when an amplifier's or a tuner's group follows; with
                        // the radio alone it would say nothing new.
                        Label {
                            visible: section.ampKinds.length > 0 || section.tunerKinds.length > 0
                            text: qsTr("Exciter")
                            color: Theme.textDim
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                        }
                        GridLayout {
                            columns: 4
                            columnSpacing: 4
                            rowSpacing: 4
                            Repeater {
                                model: section.radioKinds
                                delegate: AppButton {
                                    required property string modelData
                                    objectName: "meterKind" + modelData.replace(/ /g, "") + (section.modelData.tx ? "Tx" : "Rx")
                                    text: modelData === "PA temp" ? qsTr("Temp") : modelData
                                    checked: (section.modelData.tx ? meter.txKind : meter.rxKind) === modelData
                                    focusPolicy: Qt.NoFocus
                                    Layout.preferredWidth: chooser.cellWidth
                                    Layout.preferredHeight: Theme.touchTarget
                                    onClicked: Engine.setMeter(meter.side, section.modelData.tx, modelData)
                                }
                            }
                        }
                        Label {
                            visible: section.ampKinds.length > 0
                            text: qsTr("Amplifier")
                            color: Theme.textDim
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                        }
                        GridLayout {
                            visible: section.ampKinds.length > 0
                            columns: 4
                            columnSpacing: 4
                            rowSpacing: 4
                            Repeater {
                                model: section.ampKinds
                                delegate: AppButton {
                                    required property string modelData
                                    objectName: "meterKind" + modelData.replace(/ /g, "") + (section.modelData.tx ? "Tx" : "Rx")
                                    text: MeterMarks.ampLabel(modelData)
                                    Accessible.name: qsTr("Amplifier %1").arg(text)
                                    checked: (section.modelData.tx ? meter.txKind : meter.rxKind) === modelData
                                    focusPolicy: Qt.NoFocus
                                    Layout.preferredWidth: chooser.cellWidth
                                    Layout.preferredHeight: Theme.touchTarget
                                    onClicked: Engine.setMeter(meter.side, section.modelData.tx, modelData)
                                }
                            }
                        }
                        Label {
                            visible: section.tunerKinds.length > 0
                            text: qsTr("Tuner")
                            color: Theme.textDim
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                        }
                        GridLayout {
                            visible: section.tunerKinds.length > 0
                            columns: 4
                            columnSpacing: 4
                            rowSpacing: 4
                            Repeater {
                                model: section.tunerKinds
                                delegate: AppButton {
                                    required property string modelData
                                    objectName: "meterKind" + modelData.replace(/ /g, "") + (section.modelData.tx ? "Tx" : "Rx")
                                    text: modelData === "Tuner power" ? qsTr("Power") : qsTr("SWR")
                                    Accessible.name: qsTr("Tuner %1").arg(text)
                                    checked: (section.modelData.tx ? meter.txKind : meter.rxKind) === modelData
                                    focusPolicy: Qt.NoFocus
                                    Layout.preferredWidth: chooser.cellWidth
                                    Layout.preferredHeight: Theme.touchTarget
                                    onClicked: Engine.setMeter(meter.side, section.modelData.tx, modelData)
                                }
                            }
                        }
                        Label {
                            visible: section.rotatorKinds.length > 0
                            text: qsTr("Rotator")
                            color: Theme.textDim
                            font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                        }
                        Repeater {
                            model: section.rotatorKinds
                            delegate: AppButton {
                                required property string modelData
                                objectName: "meterKind" + modelData + (section.modelData.tx ? "Tx" : "Rx")
                                text: qsTr("Heading")
                                checked: (section.modelData.tx ? meter.txKind : meter.rxKind) === modelData
                                focusPolicy: Qt.NoFocus
                                Layout.preferredWidth: chooser.cellWidth
                                Layout.preferredHeight: Theme.touchTarget
                                onClicked: Engine.setMeter(meter.side, section.modelData.tx, modelData)
                            }
                        }
                    }
                }
            }
        }
    }
}
