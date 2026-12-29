import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "RadioSlices.js" as RadioSlices
import "MeterMarks.js" as MeterMarks
import "CallsModes.js" as CallsModes

// Big buttons (roadmap 55, Michael Walker): the operating page covered by a
// few large controls for the car (mounted, used as the law allows), gloves
// or a glance: the frequency and mode large, the slice as the main screen's
// chip with the set power and two bar meters of their own choosing (roadmap
// 58, the user), − and +
// filling the middle (one tuning step a tap, repeating while held), the step
// as two halves (the left a smaller step, the right a larger, roadmap 69),
// and PTT across the bottom. It lies over the page rather than in a popup,
// so the page keeps the keyboard: Space and a Bluetooth PTT button key, the
// arrows tune. Out by holding Exit, so a stray tap does not leave it.
Rectangle {
    id: big
    objectName: "bigButtonsView"
    color: Theme.background
    readonly property bool landscape: width > height * 1.2
    // Upright with the knob, a window too low for the column even at three
    // quarters (a split window, 533 x 505): the two meters give way first,
    // as on a low phone on its side (the user, 2026-12-04, "3y").
    readonly property bool knobTightUp: knob && !landscape && kfFitUpright < 0.75
    // A low screen on its side (a phone): the step beside Exit, so PTT keeps
    // a height to press and read.
    readonly property bool lowLandscape: landscape && height < 480
    // The CW tuning indicator (roadmap 238) beside the frequency, where that
    // does not make the frequency smaller.
    readonly property bool tuneBeside: landscape || knob || width >= 700
    // Roadmap 294 (Peter W2JV: see the station while turning; the user's
    // layout, 2026-12-04): the knob view keeps the smallest phone's sizes
    // (OnePlus 343 dp: knob 176, step buttons 64, PTT 89) on every phone, a
    // tablet the same at 1.5 times; the spectrum and waterfall take the rest
    // ("ylimääräinen tila tulee käyttää vesiputoukselle, ei kasvattamalla
    // nappeja").
    // Roadmap 428 (the user, 2026-12-16, the OnePlus Open's inner screen:
    // "skaalautuu on pitänyt säilyttää aina"): the tablet's 1.5 only where
    // the height holds it. Between a phone and a tablet (a foldable opened,
    // a split window, a small Mac window) the knob, Step, PTT and the
    // frequency grow only as far as the room allows after the spectrum's
    // own height. The phone's sizes are the floor, except a window lower
    // than a phone's upright page (a split window, 533 x 505): there the
    // knob column shrinks to three quarters before PTT leaves the screen.
    // A phone on its side keeps its own arrangement (the knob at the right,
    // as high as the column).
    readonly property real kf: !knob ? (Theme.phoneLayout ? 1 : 1.5)
                               : Theme.phoneLayout && landscape ? 1
                               : Math.max(kfFit >= 1 || landscape ? 1 : 0.75,
                                          Math.min(Theme.phoneLayout ? 1 : 1.5, kfFit))
    // The height the scaled parts may take: the grid's room less the rows
    // that do not scale (top row, slice chips, meters), the gaps and the
    // spectrum at its preferred height (two touch targets and a half).
    readonly property real kfRoomBase: height - marginTop - marginBottom - 2 * Theme.spacing
                                       - bigTopRow.implicitHeight - Theme.spacing
                                       - (chipRow ? bigChipRow.implicitHeight + Theme.spacing : 0)
                                       - Theme.touchTarget * 2.4
    readonly property real kfRoom: kfRoomBase - (knobTight || knobTightUp ? 0 : bigMetersHeight + Theme.spacing)
                                   - (landscape ? 3 : 4) * Theme.spacing
    readonly property real bigMetersHeight: landscape ? bigMetersLand.implicitHeight : bigMetersPort.implicitHeight
    // Per unit of kf: the frequency's line, the knob, and upright PTT under it.
    readonly property real kfFit: kfRoom / (landscape ? 64 * 1.3 + 176 : 45 * 1.3 + 176 + 89)
    // The upright column's fit alone (it decides knobSide, so it reads
    // nothing that depends on the arrangement).
    readonly property real kfFitUpright: (kfRoomBase - bigMetersPort.implicitHeight - 5 * Theme.spacing)
                                         / (45 * 1.3 + 176 + 89)
    // The knob on a phone on its side lower than the column needs (the
    // OnePlus cover 263 high; the iPhone SE on its side, 334, holds all):
    // the two meters give way, the spectrum and the knob's size stay (the
    // user, 2026-12-04, "3y").
    readonly property bool knobTight: knob && landscape && height < 300
    // A tablet on its side: the knob in the bottom right corner, the
    // spectrum and waterfall across the whole width above it (the user,
    // 2026-12-04, the iPad mini too); Step and PTT at the knob's left, as
    // high as the knob. A phone on its side has no room for that row: the
    // knob stays at the right.
    readonly property bool knobCorner: knob && landscape && !Theme.phoneLayout
    readonly property real knobSize: 176 * kf
    readonly property real knobStepWidth: 64 * kf
    readonly property real knobPttHeight: 89 * kf
    // The corner's knob and, left of it, the 402 column (roadmap 428).
    readonly property real knobCornerRoom: knobSize + knobStepWidth * 1.3 + 2 * Theme.spacing
    // Roadmap 289 (Peter W2JV): tuned with a VFO knob in place of − and +
    // (Controls › View; the user, 2026-12-04: the knob alone).
    readonly property bool knob: Engine.bigKnob
    // The calls chip in Big buttons: the calls pad on and a voice mode.
    readonly property bool callsShown: Engine.callsPad && CallsModes.shown(Engine.mode)
    // The page's formatter (14.074.000).
    property var formatMhz: (mhz) => mhz.toFixed(6)
    // The page's safe area, given by the page.
    property real marginLeft: 0
    property real marginRight: 0
    property real marginTop: 0
    property real marginBottom: 0
    // The frequency tapped: the page opens its frequency entry.
    signal frequencyTapped()
    // Every slice as a chip, as on the main screen (by letter): up to two in
    // the top row, more on a row of their own. The frequency, mode, − / +
    // and the meters follow the active one.
    readonly property var allSlices: {
        const list = []
        for (const s of Engine.slices) list.push(s)
        return list.sort((x, y) => x.letter.localeCompare(y.letter))
    }
    // With two radios (413 a) a phone upright gives them their own row: with
    // the names two did not fit beside Exit and the mode.
    readonly property bool chipRow: RadioSlices.list(Engine).length > 2
                                    || (!!Engine.other && Theme.phoneLayout && !landscape)
    // Roadmap 313: the engine's bool (the devices' maps change with every
    // reading).
    readonly property bool ampOperating: Engine.ampOperating
    // The meters' reading size (the first version's S reading), larger on a
    // tablet, and the chips' text from it.
    readonly property real readingPx: Math.round(Math.max(Theme.px(24), Math.min(44, height * 0.03)))
    function stepText(hz) {
        return hz >= 1000 ? (hz / 1000) + " kHz" : hz + " Hz"
    }
    readonly property var steps: Engine.stepList.slice().sort((a, b) => a - b)
    readonly property int stepIndex: steps.indexOf(Engine.stepHz)
    // The next smaller (-1) or larger (+1) step, stopping at the ends.
    function stepBy(direction) {
        if (steps.length === 0) return
        const i = stepIndex < 0 ? (direction > 0 ? -1 : steps.length) : stepIndex
        const next = Math.max(0, Math.min(steps.length - 1, i + direction))
        if (next !== stepIndex) Engine.setStepHz(steps[next])
    }

    // Touches never reach the page under it (the page also turns its own
    // controls off meanwhile: tap handlers under an item that takes a press
    // still get it, and a tap on a meter here opened the page's mode list).
    // Big buttons' log (roadmap 75, Michael Walker): the call and the two
    // reports in big type in place of the buttons, PTT kept at the bottom.
    // The call is the Log tab's too (Engine.workedCall), and so is My park.
    property bool logging: false
    property string logTimeOn: ""
    property string logRstSent: "59"
    property string logRstRcvd: "59"
    property string logResult: ""
    // In the log since a moment ago, as the Log tab says it (roadmap 542).
    property bool loggedNow: false
    function checkLogged() {
        loggedNow = logCall.text.trim().length >= 3 && (Engine.workedInfo(logCall.text).nowTime || "").length > 0
    }
    function openLog() {
        const d = Engine.qsoDefaults()
        // Empty in FT8, FT4 and JS8 until a report is known (dB, not 599).
        logRstSent = d.rstSent || d.rst || (d.mode ? "" : "59")
        logRstRcvd = d.rstRcvd || d.rst || (d.mode ? "" : "59")
        logTimeOn = ""
        logCall.text = Engine.workedCall
        checkLogged()
        logging = true
        logCall.forceActiveFocus()
    }
    function closeLog() {
        logCall.focus = false
        logging = false
    }
    // − / + step a report: an RST's strength digit (59, 599) from 1 to 9,
    // an FTx report in dB.
    function stepReport(rst, direction) {
        if (rst.length === 0) return "+00"
        if (/^[1-5][1-9][1-9]?$/.test(rst)) {
            const strength = Math.max(1, Math.min(9, parseInt(rst[1]) + direction))
            return rst[0] + strength + rst.slice(2)
        }
        if (/^[+-]?[0-9]{1,2}$/.test(rst)) {
            const db = Math.max(-30, Math.min(30, parseInt(rst) + direction))
            return (db < 0 ? "-" : "+") + String(Math.abs(db)).padStart(2, "0")
        }
        return rst
    }
    function logIt() {
        const call = logCall.text.trim().toUpperCase()
        if (call.length < 3) return
        const ok = Engine.logQso({
            call: call, rstSent: logRstSent, rstRcvd: logRstRcvd, comment: "", timeOn: logTimeOn,
            sig: "", sigInfo: "", mySig: Engine.mySig, mySigInfo: Engine.mySig.length > 0 ? Engine.myRef : ""
        })
        if (ok) {
            logResult = qsTr("Logged %1").arg(call)
            Engine.workedCall = ""
            closeLog()
        }
    }
    Timer { running: big.logResult.length > 0; interval: 4000; onTriggered: big.logResult = "" }

    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }

    // The tuning step as one bar of two halves (Michael Walker: "split the
    // Bar and have an UP and DOWN"): the left half a smaller step (▼ at its
    // edge), the right a larger (▲), the step itself across the middle. An
    // end dims its half; neither wraps round.
    component StepBar: Item {
        id: bar
        property int fontPx: Theme.buttonFont
        // The step between the two glyphs, clear of both.
        implicitWidth: Math.max(stepLabel.implicitWidth + 2 * (glyph.advanceWidth + 20) + 2,
                                Theme.touchTarget * 2)
        implicitHeight: Theme.touchTarget
        TextMetrics { id: glyph; font.pixelSize: bar.fontPx; text: "▼" }
        RowLayout {
            anchors.fill: parent
            spacing: 2
            Repeater {
                model: [-1, 1]
                delegate: AppButton {
                    id: half
                    required property int modelData
                    objectName: modelData < 0 ? "bigStepDown" : "bigStepUp"
                    text: modelData < 0 ? "▼" : "▲"
                    font.pixelSize: bar.fontPx
                    leftPadding: 10
                    rightPadding: 10
                    enabled: modelData < 0 ? big.stepIndex !== 0
                                           : big.stepIndex < big.steps.length - 1
                    Accessible.name: modelData < 0 ? qsTr("Smaller tuning step") : qsTr("Larger tuning step")
                    Accessible.description: qsTr("Step %1").arg(big.stepText(Engine.stepHz))
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentItem: Text {
                        text: half.text
                        font: half.font
                        horizontalAlignment: half.modelData < 0 ? Text.AlignLeft : Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        color: Theme.buttonText
                        opacity: half.enabled ? 1.0 : 0.4
                    }
                    onClicked: big.stepBy(modelData)
                }
            }
        }
        // Over both halves; a tap on it falls to the half under it.
        Label {
            id: stepLabel
            objectName: "bigStep"
            anchors.centerIn: parent
            Accessible.ignored: true
            text: qsTr("Step %1").arg(big.stepText(Engine.stepHz))
            font.pixelSize: bar.fontPx
            color: Theme.buttonText
        }
    }

    // A slice as the main screen's chip, working as it does there: its
    // letter and, on the transmit slice, the red tag with the set power
    // ("TX 100 W", a % on an Aurora, AMP with an amplifier in Operate). A tap
    // makes it the active slice, a tap on the tag opens the power slider, a
    // hold the menu (Make TX slice, Close slice).
    // Log (roadmap 75): in the Step row, or the top row on a low landscape
    // phone where Step sits there (the top row has no room for it upright).
    component LogButton: AppButton {
        objectName: "bigLog"
        text: qsTr("Log")
        Accessible.name: qsTr("Log a contact")
        focusPolicy: Qt.NoFocus
        font.pixelSize: Math.round(Math.max(Theme.buttonFont, big.readingPx * 0.7))
        leftPadding: 16
        rightPadding: 16
        onClicked: big.openLog()
    }

    component SliceChip: AppButton {
        id: chip
        property var slice
        // As SliceChip.qml: its radio, this page's or the other of two (413 a).
        property var radio: Engine
        readonly property bool here: radio === Engine
        readonly property string radioText: Engine.other ? chip.radio.radioLabel : ""
        function choose() {
            if (chip.here) Engine.chooseSlice(chip.slice.id)
            else chip.radio.showRadio(chip.slice.id)
        }
        objectName: "bigSlice" + slice.letter
        checked: chip.here && !!slice.active
        leftPadding: 10
        rightPadding: 10
        font.pixelSize: Math.round(Math.max(Theme.buttonFont, big.readingPx * 0.7))
        focusPolicy: Qt.NoFocus
        Accessible.name: (chip.radioText ? chip.radioText + ": " : "") + qsTr("Slice %1%2").arg(slice.letter)
                         .arg(slice.tx ? qsTr(", the transmit slice, %1").arg(chip.powerText) : "")
        // As the page's slice chips: the active one's double tap opens the
        // hold's menu for a screen reader.
        Accessible.description: chip.checked ? qsTr("Opens Make TX slice and Close slice")
                                             : qsTr("Makes it the active slice")
        Accessible.onPressAction: chip.checked ? sliceMenu.popup(chip, 0, chip.height) : chip.choose()
        // An Aurora in watts as the main slice box (roadmap 406 B).
        readonly property string powerText: (chip.radio.rfPowerIsPercent ? Math.round(chip.radio.rfPower * 5) : chip.radio.rfPower) + " W"
                                            + (chip.radio.ampOperating ? " AMP" : "")
        onClicked: chip.choose()
        onPressAndHold: sliceMenu.popup(chip, 0, chip.height)
        // The letter at the left, the tag at the right and room between
        // them, so a tap in the middle selects the slice (a large hand in the
        // car hit the tag).
        contentItem: Item {
            implicitWidth: letter.width + (tag.visible ? tag.width + Theme.touchTarget * 0.6 : Theme.touchTarget * 0.4)
            implicitHeight: Math.max(letter.implicitHeight, tag.height)
            Text {
                id: letter
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: (chip.slice.letter || "") + (chip.radioText ? " " + chip.radioText : "")
                width: Math.min(implicitWidth, chip.font.pixelSize * 8)
                elide: Text.ElideRight
                font.pixelSize: chip.font.pixelSize
                font.bold: true
                color: chip.checked ? Theme.buttonTextOn : Theme.buttonText
            }
            Rectangle {
                id: tag
                visible: !!chip.slice.tx
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: tagText.implicitWidth + 10
                height: tagText.implicitHeight + 4
                radius: 4
                color: Theme.transmitTag
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Transmit power %1").arg(chip.powerText)
                Accessible.description: qsTr("Opens the power slider")
                Accessible.onPressAction: chip.here ? powerPopup.open() : chip.choose()
                Text {
                    id: tagText
                    Accessible.ignored: true
                    anchors.centerIn: parent
                    text: "TX " + chip.powerText
                    font.pixelSize: chip.font.pixelSize
                    font.bold: true
                    color: "#ffffff"
                }
                // Its own tap, the tag alone; the rest of the chip selects
                // the slice.
                MouseArea {
                    objectName: "bigSliceTxPower"
                    anchors.fill: parent
                    onClicked: chip.here ? powerPopup.open() : chip.choose()
                }
            }
        }
        SlicePowerPopup {
            id: powerPopup
            objectName: "bigSlicePowerPopup"
            ampOperating: big.ampOperating
        }
        SliceMenu {
            id: sliceMenu
            slice: chip.slice
            radio: chip.radio
        }
    }

    // A meter as the first version's S bar, readable in the car: its name,
    // a thick bar and the reading large beside it. A tap chooses what it
    // shows (the main meters' chooser, receive and transmit each, kept apart
    // from them), through the meter face hidden under it.
    component BigMeter: Item {
        id: bm
        property alias side: face.side
        implicitHeight: Math.max(big.readingPx * 1.25, Theme.touchTarget * 0.6)
        MeterView {
            id: face
            anchors.fill: parent
            opacity: 0
            compact: true
            analogAllowed: false
            styleChoice: false
        }
        readonly property var r: face.reading
        // S: the S units (S9+10); the others: the number and unit alone.
        readonly property string value: !r.live ? "–"
            : face.kind === "S" ? r.text.split(" ")[0] : r.text.replace(/^[A-Za-z]+ (?=[-−0-9<])/, "")
        // S9 and over red, as the first version; the others at their alarm.
        readonly property real redAt: face.kind === "S" ? -73 : r.red
        RowLayout {
            anchors.fill: parent
            spacing: Theme.spacing
            Label {
                text: MeterMarks.meterName(face.kind, true)
                color: Theme.textDim
                font.pixelSize: Math.round(big.readingPx * 0.6)
                Layout.preferredWidth: nameMetrics.advanceWidth
                TextMetrics { id: nameMetrics; font.pixelSize: Math.round(big.readingPx * 0.6); text: "Power" }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Math.round(big.readingPx * 0.9)
                radius: 4
                color: Theme.surface
                Rectangle {
                    height: parent.height
                    width: bm.r.live ? parent.width * Math.max(0, Math.min(1, (bm.r.v - bm.r.min) / (bm.r.max - bm.r.min))) : 0
                    radius: 4
                    color: bm.r.v >= bm.redAt ? Theme.transmit : Theme.accent
                }
                // Roadmap 302 (Tommy Pierson): the meter's Peak hold, the
                // main bars' amber mark over the bar's edges (the hidden
                // face tracks the peak and its fall).
                Rectangle {
                    objectName: "bigMeterPeak"
                    readonly property real frac: (face.peak - bm.r.min) / Math.max(1e-6, bm.r.max - bm.r.min)
                    visible: face.peakOn && bm.r.live && frac > 0.01
                    width: 4
                    height: parent.height + 6
                    y: -3
                    x: Math.max(0, Math.min(parent.width - width, parent.width * Math.min(1, frac) - width / 2))
                    radius: 1
                    color: Theme.light ? "#8a5500" : "#f0b429"
                }
            }
            Label {
                text: bm.value
                color: Theme.text
                font.pixelSize: big.readingPx
                font.bold: true
                horizontalAlignment: Text.AlignRight
                // A fixed width, so the bar does not jump with the reading.
                Layout.preferredWidth: valueMetrics.advanceWidth
                TextMetrics { id: valueMetrics; font.pixelSize: big.readingPx; font.bold: true; text: "S9+40" }
            }
        }
    }

    component BigMeters: ColumnLayout {
        spacing: Theme.spacing / 2
        BigMeter {
            objectName: "bigMeter1"
            side: "big1"
            Layout.fillWidth: true
        }
        BigMeter {
            objectName: "bigMeter2"
            side: "big2"
            Layout.fillWidth: true
        }
    }

    // Roadmap 294: the spectrum over the waterfall with the knob, the VFO a
    // line on them. A second view of the pan: it tells the radio nothing of
    // its size (the main display's sets the resolution). In the 3D mode the
    // 3D surface over its waterfall, as everywhere (the user, 2026-12-04:
    // 3D in use everywhere, the app drops to 2D if it stutters); the main
    // display's 3D rests while Big buttons covers it, so one 3D view runs.
    component KnobSpectrum: Item {
        id: knobStrip
        clip: true
        Rectangle { anchors.fill: parent; color: Theme.dark.surface; radius: Theme.radius }
        // The pan drawn twice as wide and moved so the passband (the slice
        // listened to) sits in the middle, as the main display centres it
        // (roadmap 42; the user, 2026-12-05: in Big buttons the slice was
        // not centred: the strip put the VFO line there, the passband of a
        // USB or DIGU slice beside it).
        readonly property real centreMhz: Engine.frequencyMhz + (Engine.filterLow + Engine.filterHigh) / 2e6
        readonly property real frac: Engine.panBandwidthMhz > 0
            ? (centreMhz - (Engine.panCenterMhz - Engine.panBandwidthMhz / 2)) / Engine.panBandwidthMhz : 0.5
        readonly property real vfoFrac: Engine.panBandwidthMhz > 0
            ? (Engine.frequencyMhz - (Engine.panCenterMhz - Engine.panBandwidthMhz / 2)) / Engine.panBandwidthMhz : 0.5
        // Near the pan's edge the strip cannot put the passband in its
        // middle (it shows half the pan): the pan follows, once the knob
        // has rested a moment.
        readonly property bool offCentre: Engine.panBandwidthMhz > 0 && Math.abs(frac - 0.5) > 0.26
        onOffCentreChanged: if (offCentre && visible) recentre.restart()
        onVisibleChanged: if (offCentre && visible) recentre.restart()
        Timer {
            id: recentre
            interval: 300
            onTriggered: if (knobStrip.offCentre && knobStrip.visible) Engine.panTo(knobStrip.centreMhz)
        }
        SpectrumItem {
            id: knobSpec
            engine: Engine
            reportsPixels: false
            width: parent.width * 2
            // Kept over the strip (no empty side past the span's edge).
            x: Math.min(0, Math.max(parent.width - width, parent.width / 2 - parent.frac * width))
            height: parent.height
            spectrumFraction: 0.45
        }
        // Roadmap 303 (the user's Android in 3D: the strip's top was empty):
        // the 3D surface in the 3D mode, as the main display draws it.
        Spectrum3DItem {
            objectName: "bigKnob3D"
            visible: Engine.spectrum3D
            engine: Engine
            x: knobSpec.x
            y: 0
            width: knobSpec.width
            height: Math.round(knobSpec.height * knobSpec.spectrumFraction - knobSpec.bandPlanHeight)
            floorDbm: knobSpec.noiseFloorDbm - Engine.spectrum3DFloorDepth
            rangeDb: Math.max(10, Math.min(120, Engine.traceRangeDb))
            colorGain: Engine.spectrum3DGain
        }
        // Roadmap 303: the slice's filter, as on the main display: a fill
        // over the spectrum (in 3D the surface shows it), bright edges
        // through the waterfall.
        Item {
            objectName: "bigKnobPassband"
            visible: Engine.panBandwidthMhz > 0 && Engine.filterHigh > Engine.filterLow
            readonly property real pxPerMhz: knobSpec.width / Engine.panBandwidthMhz
            x: knobSpec.x + (Engine.frequencyMhz + Engine.filterLow / 1e6 - (Engine.panCenterMhz - Engine.panBandwidthMhz / 2)) * pxPerMhz
            width: Math.max(2, (Engine.filterHigh - Engine.filterLow) / 1e6 * pxPerMhz)
            height: parent.height
            Rectangle {
                visible: !Engine.spectrum3D
                width: parent.width
                height: parent.height * knobSpec.spectrumFraction
                color: Theme.passband
                opacity: 0.22
            }
            Rectangle {
                width: 1.5
                height: parent.height
                color: Theme.passband
                opacity: 0.9
            }
            Rectangle {
                x: parent.width - width
                width: 1.5
                height: parent.height
                color: Theme.passband
                opacity: 0.9
            }
        }
        Rectangle {
            width: 2
            height: parent.height
            color: Theme.accent
            x: knobSpec.x + parent.vfoFrac * knobSpec.width - 1
        }
    }

    // The tuning lock, as the info panel's (tap to lock; it flashes when a
    // tune is refused), sized to the frequency beside it.
    component BigLock: Item {
        id: lockItem
        property real iconPx: 28
        objectName: "bigLock"
        implicitWidth: Math.max(Theme.touchTarget, lockCanvas.width + 16)
        implicitHeight: Math.max(Theme.touchTarget, lockCanvas.height + 8)
        Accessible.role: Accessible.Button
        Accessible.name: Engine.locked ? qsTr("Tuning lock, on") : qsTr("Tuning lock, off")
        Accessible.onPressAction: Engine.locked = !Engine.locked
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: Theme.warning
            opacity: 0
            NumberAnimation on opacity { id: bigLockFlash; from: 0.8; to: 0; duration: 500; running: false }
        }
        Canvas {
            id: lockCanvas
            anchors.centerIn: parent
            width: Math.round(lockItem.iconPx)
            height: Math.round(lockItem.iconPx * 1.25)
            property bool locked: Engine.locked
            onLockedChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                const w = width, h = height
                const col = locked ? Theme.warning : Theme.textDim
                ctx.strokeStyle = col
                ctx.fillStyle = col
                const lw = Math.max(1.5, w * 0.13)
                ctx.lineWidth = lw
                const bodyTop = h * 0.48
                if (locked) {
                    ctx.fillRect(0, bodyTop, w, h - bodyTop)
                } else {
                    ctx.strokeRect(lw / 2, bodyTop, w - lw, h - bodyTop - lw / 2)
                }
                const r = w * 0.3
                // Open, the shackle stands as far right as its stroke stays inside
                // the box (0.72 of the width put its right side 0.085 of it past
                // the edge, cut off: roadmap 391, Ian Gilchrist VK1HF).
                const cx = locked ? w / 2 : w - r - lw / 2
                ctx.beginPath()
                ctx.moveTo(cx - r, locked ? bodyTop : h * 0.36)
                ctx.lineTo(cx - r, h * 0.3)
                ctx.arc(cx, h * 0.3, r, Math.PI, 0, false)
                ctx.lineTo(cx + r, bodyTop)
                ctx.stroke()
            }
        }
        TapHandler { onTapped: Engine.locked = !Engine.locked }
        Connections {
            target: Engine
            function onTuneBlocked() { bigLockFlash.restart() }
        }
    }

    // Roadmap 294: the step's halves beside the knob, the step itself in the
    // knob's middle; the Step row is not needed.
    component KnobStep: AppButton {
        property int direction: 1
        visible: big.knob
        objectName: direction < 0 ? "bigKnobStepDown" : "bigKnobStepUp"
        text: direction < 0 ? "▼" : "▲"
        font.pixelSize: Math.round(Math.max(Theme.px(22), big.readingPx))
        enabled: direction < 0 ? big.stepIndex !== 0 : big.stepIndex < big.steps.length - 1
        Accessible.name: direction < 0 ? qsTr("Smaller tuning step") : qsTr("Larger tuning step")
        // Wider screens: the buttons share the row's width with the knob
        // (no empty sides), at least the smallest design's 64.
        Layout.fillWidth: true
        Layout.preferredWidth: big.knobStepWidth
        Layout.minimumWidth: big.knobStepWidth
        Layout.fillHeight: true
        onClicked: big.stepBy(direction)
    }

    // One step down or up a tap, repeating while held.
    // Tune, the calls pad and Mute (roadmap 390, Ian Gilchrist VK1HF, for
    // a motorbike: "Could we have a Tune somewhere, and maybe the callsign
    // chip feature you added. And a mute button please."): upright between
    // − and +, on its side beside −, taking their room, so PTT keeps its
    // size (the user's picture, "390 ok"). Calls only where the calls pad
    // shows (Setup › App, a voice mode); the other two share its room then.
    component BigExtras: GridLayout {
        // Across (one row) beside PTT on a phone on its side, where the row
        // is too low for a column (roadmap 428); a column elsewhere.
        property bool across: false
        columns: across ? 3 : 1
        rowSpacing: Theme.spacing / 2
        columnSpacing: Theme.spacing / 2
        readonly property int labelPx: Math.round(Math.max(Theme.px(17), big.readingPx * 0.6))
        // Roadmap 402 (Ian Gilchrist VK1HF, after build 254: "the TUNE button
        // needs to be the ATU button ... the button you press to kick off a
        // tune process"): with the radio's ATU it is ATU, as the ATU button
        // in the normal view (the user, 2026-12-15: the same colour codes):
        // green with ✓ while the frequency is tuned, a press starts the
        // tuner's cycle. A radio without an ATU keeps Tune (the carrier).
        AppButton {
            objectName: "bigTune"
            readonly property bool atu: Engine.hasTuner
            text: atu ? (Engine.atuTuned ? qsTr("ATU ✓") : qsTr("ATU"))
                      : Engine.tuning ? qsTr("Tune ●") : qsTr("Tune")
            Accessible.name: atu ? (Engine.atuTuned ? qsTr("ATU, tuned") : qsTr("ATU"))
                                 : Engine.tuning ? qsTr("Tune, sending; tap to stop") : qsTr("Tune")
            checked: atu ? Engine.atuTuned : Engine.tuning
            faceOn: atu ? Theme.stateTuned : Theme.buttonFaceOn
            textOn: atu ? "white" : Theme.buttonTextOn
            enabled: !atu || Engine.tuneAvailable
            font.pixelSize: parent.labelPx
            leftPadding: 2
            rightPadding: 2
            Layout.fillWidth: true
            // Equal shares across (the chip has no width of its own).
            Layout.preferredWidth: parent.across ? big.knobStepWidth : -1
            Layout.fillHeight: true
            // Equal shares of the column (the chip has no height of its own).
            Layout.preferredHeight: Theme.touchTarget
            Layout.minimumHeight: 36
            Layout.verticalStretchFactor: 1
            focusPolicy: Qt.NoFocus
            onClicked: atu ? Engine.atuPressed() : Engine.toggleTune()
        }
        CallChip {
            objectName: "bigCalls"
            visible: big.callsShown
            Layout.fillWidth: true
            // Equal shares across (the chip has no width of its own).
            Layout.preferredWidth: parent.across ? big.knobStepWidth : -1
            Layout.fillHeight: true
            // Equal shares of the column (the chip has no height of its own).
            Layout.preferredHeight: Theme.touchTarget
            Layout.minimumHeight: 36
            Layout.verticalStretchFactor: 1
        }
        AppButton {
            objectName: "bigMute"
            text: Engine.muted ? qsTr("Muted") : qsTr("Mute")
            Accessible.name: Engine.muted ? qsTr("Receive muted; tap to hear it") : qsTr("Mute receive")
            checked: Engine.muted
            font.pixelSize: parent.labelPx
            leftPadding: 2
            rightPadding: 2
            Layout.fillWidth: true
            // Equal shares across (the chip has no width of its own).
            Layout.preferredWidth: parent.across ? big.knobStepWidth : -1
            Layout.fillHeight: true
            // Equal shares of the column (the chip has no height of its own).
            Layout.preferredHeight: Theme.touchTarget
            Layout.minimumHeight: 36
            Layout.verticalStretchFactor: 1
            focusPolicy: Qt.NoFocus
            onClicked: Engine.muted = !Engine.muted
        }
    }
    component TuneButton: AppButton {
        id: tune
        property int direction: 1
        objectName: direction > 0 ? "bigTuneUp" : "bigTuneDown"
        text: direction > 0 ? "+" : "−"
        Accessible.name: direction > 0 ? qsTr("Tune up one step") : qsTr("Tune down one step")
        // The size the layout starts from is fixed: taken from the font, which
        // follows the size the layout gives, it made a layout loop that hung
        // the app on a turn or a resize (Kurt Hanisch DL5EAG, beta 77).
        implicitWidth: Theme.touchTarget * 2
        implicitHeight: Theme.touchTarget * 2
        font.pixelSize: Math.min(width, height) * 0.45
        font.bold: true
        autoRepeat: true
        autoRepeatDelay: 400
        autoRepeatInterval: 150
        focusPolicy: Qt.NoFocus
        Layout.fillWidth: true
        Layout.fillHeight: true
        onClicked: {
            Engine.tuneBySteps(direction)
            Engine.haptic("step")
        }
    }

    GridLayout {
        visible: !big.logging
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing + big.marginLeft
        anchors.rightMargin: Theme.spacing + big.marginRight
        anchors.topMargin: Theme.spacing + big.marginTop
        anchors.bottomMargin: Theme.spacing + big.marginBottom
        columns: big.landscape ? 3 : 1
        columnSpacing: Theme.spacing
        rowSpacing: Theme.spacing

        // The top row and the slices across the whole width, upright and on
        // its side.
        RowLayout {
            id: bigTopRow
            Layout.fillWidth: true
            Layout.columnSpan: big.landscape ? 3 : 1
            // As large as the slice chips beside it, and out after half the
            // usual press and hold (Michael Walker: "a big bigger and less of
            // a HOLD time by 1/2").
            AppButton {
                id: exitButton
                objectName: "bigExit"
                text: qsTr("Exit")
                Accessible.name: qsTr("Exit big buttons")
                // The hold keeps a large hand in the car from leaving by a
                // brush; a screen reader's double tap is no brush, and it
                // cannot hold (it is press and release at once), so it exits.
                Accessible.onPressAction: Engine.bigButtons = false
                focusPolicy: Qt.NoFocus
                font.pixelSize: Math.round(Math.max(Theme.buttonFont, big.readingPx * 0.7))
                leftPadding: 16
                rightPadding: 16
                property bool exiting: false
                onPressedChanged: if (pressed) exiting = false
                Timer {
                    running: exitButton.pressed
                    interval: Qt.styleHints.mousePressAndHoldInterval / 2
                    onTriggered: {
                        exitButton.exiting = true
                        Engine.bigButtons = false
                    }
                }
                onClicked: if (!exiting) holdHint.visible = true
            }
            Label {
                id: holdHint
                visible: false
                text: qsTr("hold to exit")
                // Amber: in the dim text colour it went unseen (roadmap 161).
                // Not bold, which is wider and pushed the mode off a phone's row.
                color: Theme.warning
                font.pixelSize: Theme.px(14)
                Timer { running: holdHint.visible; interval: 2500; onTriggered: holdHint.visible = false }
            }
            Repeater {
                model: big.chipRow ? [] : RadioSlices.list(Engine)
                // Where the row is tight the room between a chip's letter and
                // its TX tag gives way first (roadmap 316, the user's "Ota
                // 316 mukaan": on the OnePlus at 115 % text, DIGU and the
                // knob view's right edge were cut), down to 6 px.
                delegate: SliceChip {
                    required property var modelData
                    // By id (letter order, as allSlices): a tuning step
                    // updates the chip in place.
                    radio: modelData.radio
                    slice: RadioSlices.slice(modelData)
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    Layout.minimumWidth: implicitWidth - Theme.touchTarget * (slice.tx ? 0.6 : 0.4) + 6
                }
            }
            // On its side the lock between the slice and the step (390).
            BigLock {
                visible: big.landscape
                Layout.alignment: Qt.AlignVCenter
                iconPx: Theme.px(22)
            }
            Item { Layout.fillWidth: true }
            StepBar {
                visible: big.lowLandscape
                fontPx: Theme.px(20)
            }
            LogButton {
                visible: big.lowLandscape
            }
            // The mode with its chooser, as on the main screen (the user,
            // build 172 on Android: "Yläkulmasta pitää pystyä mode valitsemaan").
            ModeButton {
                objectName: "bigMode"
                fontSize: Theme.px(28)
            }
        }
        RowLayout {
            id: bigChipRow
            visible: big.chipRow
            Layout.fillWidth: true
            Layout.columnSpan: big.landscape ? 3 : 1
            spacing: Theme.spacing
            Repeater {
                model: big.chipRow ? RadioSlices.list(Engine) : []
                delegate: SliceChip {
                    required property var modelData
                    // By id (letter order, as allSlices): a tuning step
                    // updates the chip in place.
                    radio: modelData.radio
                    slice: RadioSlices.slice(modelData)
                    Layout.fillWidth: true
                }
            }
        }
        // On its side the meters across the whole width too, − and + lower
        // beside the frequency, Step and PTT (the user).
        BigMeters {
            id: bigMetersLand
            visible: big.landscape && !big.knobTight
            Layout.fillWidth: true
            Layout.columnSpan: 3
        }
        // Landscape: − at the left, the rest in the middle, + at the right.
        RowLayout {
            visible: big.landscape && !big.knob
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.horizontalStretchFactor: 1
            spacing: Theme.spacing / 2
            TuneButton { direction: -1; Layout.fillWidth: true; Layout.fillHeight: true }
            BigExtras {
                Layout.fillHeight: true
                Layout.preferredWidth: Theme.buttonWidth * 1.1
                Layout.maximumWidth: Layout.preferredWidth
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.horizontalStretchFactor: 2
            spacing: Theme.spacing
            // The frequency at the left and the tuning lock at the right
            // (the user, 2026-12-05: "taajuus lukema voisi olla vasemmassa
            // laidassa niin oikeaan mahtuisi vielä taajuuslukko kuvake").
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing
                Label {
                    id: bigFreqLabel
                    objectName: "bigFrequency"
                    Layout.fillWidth: true
                    text: big.formatMhz(Engine.frequencyMhz)
                    color: Engine.transmitting ? Theme.transmit : Theme.text
                    font.pixelSize: big.landscape ? Math.min(big.height * 0.16, big.knob ? 64 * big.kf : 96) : (big.knob ? Math.min(big.width * 0.13, 45 * big.kf) : Math.min(big.width * 0.17, 96))
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 24
                    horizontalAlignment: Text.AlignLeft
                    // Tap for direct entry, as on the page.
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Frequency %1 kHz").arg((Engine.frequencyMhz * 1000).toFixed(3))
                    Accessible.description: qsTr("Opens frequency entry")
                    Accessible.onPressAction: big.frequencyTapped()
                    TapHandler { onTapped: big.frequencyTapped() }
                }
                CwTuneMark {
                    place: big.tuneBeside
                    Layout.alignment: Qt.AlignVCenter
                    unit: Math.round(Math.max(11, Math.min(20, bigFreqLabel.font.pixelSize * 0.24)))
                    textPx: Math.round(unit * 1.1)
                }
                BigLock {
                    // On its side in the top row (390: PTT keeps the room).
                    visible: !big.landscape
                    Layout.alignment: Qt.AlignVCenter
                    iconPx: Math.round(bigFreqLabel.font.pixelSize * 0.62)
                }
            }
            // A phone upright: a low row of its own, so that the frequency
            // keeps its size (the room comes from − / + and PTT).
            CwTuneMark {
                place: !big.tuneBeside
                oneLine: true
                unit: Math.round(Math.max(14, Math.min(20, big.width * 0.045)))
                textPx: unit
            }
            // Upright the two bars under the frequency.
            BigMeters {
                id: bigMetersPort
                visible: !big.landscape && !big.knobTightUp
                Layout.fillWidth: true
            }
            KnobSpectrum {
                objectName: "bigKnobSpectrum"
                visible: big.knob
                Layout.fillWidth: true
                Layout.fillHeight: true
                // All the height the fixed rows leave.
                Layout.verticalStretchFactor: 100
                Layout.preferredHeight: Theme.touchTarget * 2.4
                // On a low phone on its side what is left (PTT stays whole).
                Layout.minimumHeight: big.landscape ? Theme.touchTarget : Theme.touchTarget * 1.6
            }
            // Portrait: − and + side by side in the middle.
            RowLayout {
                visible: !big.landscape
                Layout.fillWidth: true
                // The rest of the height: − and + as PTT, Step two fifths of
                // them, large enough for a big hand in the car (the user).
                // The knob row: the knob's height (no stretch factor without
                // fillHeight: Qt ignores it and warns in the log).
                Layout.verticalStretchFactor: big.knob ? -1 : 5
                Layout.fillHeight: !big.knob
                Layout.preferredHeight: big.knob ? big.knobSize : -1
                Layout.maximumHeight: big.knob ? big.knobSize : Number.POSITIVE_INFINITY
                spacing: Theme.spacing
                // Big buttons is either − and + or the knob alone (the user,
                // 2026-12-04).
                TuneButton { direction: -1; visible: !big.knob }
                BigExtras {
                    visible: !big.knob
                    Layout.fillHeight: true
                    Layout.preferredWidth: Math.max(Theme.buttonWidth * 1.3, big.width * 0.26)
                    Layout.maximumWidth: Layout.preferredWidth
                }
                // Roadmap 428 (the user, 2026-12-16: the knob view had no
                // ATU, calls or Mute of 402): ▲ over ▼ at the knob's left,
                // ATU / calls / Mute at its right, in the room the two step
                // buttons had; the spectrum and PTT keep theirs.
                ColumnLayout {
                    visible: big.knob
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: big.knobStepWidth
                    Layout.minimumWidth: big.knobStepWidth
                    spacing: Theme.spacing / 2
                    KnobStep { direction: 1 }
                    KnobStep { direction: -1 }
                }
                VfoKnob {
                    label: big.stepText(Engine.stepHz)
                    visible: big.knob
                    Layout.fillHeight: true
                    Layout.preferredWidth: big.knobSize
                    Layout.maximumWidth: big.knobSize
                    Layout.alignment: Qt.AlignHCenter
                }
                BigExtras {
                    visible: big.knob
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: big.knobStepWidth
                    Layout.minimumWidth: big.knobStepWidth
                }
                TuneButton { direction: 1; visible: !big.knob }
            }
            RowLayout {
                visible: !big.lowLandscape && !(big.knob && !big.landscape)
                Layout.fillWidth: true
                Layout.fillHeight: !big.knobCorner
                Layout.rightMargin: big.knobCorner ? big.knobCornerRoom : 0
                Layout.maximumHeight: big.knobCorner ? big.knobSize - big.knobPttHeight - Theme.spacing : Number.POSITIVE_INFINITY
                Layout.verticalStretchFactor: big.knobCorner ? -1 : 2
                Layout.preferredHeight: big.knobCorner ? big.knobSize - big.knobPttHeight - Theme.spacing : Theme.touchTarget * 1.3
                Layout.minimumHeight: Theme.touchTarget
                spacing: Theme.spacing
                LogButton {
                    visible: !big.lowLandscape
                    Layout.fillHeight: true
                }
                StepBar {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    fontPx: Math.round(Math.max(Theme.px(22), big.readingPx))
                }
            }
            // PTT; with the knob upright Log beside it, as wide as the step
            // button above (the user, 2026-12-04).
            RowLayout {
                Layout.fillWidth: true
                Layout.rightMargin: big.knobCorner ? big.knobCornerRoom : 0
                Layout.verticalStretchFactor: (big.knob && !big.landscape) || big.knobCorner ? -1 : 5
                Layout.fillHeight: !(big.knob && !big.landscape) && !big.knobCorner
                Layout.preferredHeight: (big.knob && !big.landscape) || big.knobCorner ? big.knobPttHeight : Theme.touchTarget * 2
                Layout.minimumHeight: Theme.touchTarget
                spacing: Theme.spacing
                LogButton {
                    visible: big.knob && !big.landscape
                    Layout.fillHeight: true
                    // As wide as the step button above it (the OnePlus has
                    // Log 65 under a 64 step button).
                    Layout.preferredWidth: Math.max(implicitWidth, (parent.width - big.knobSize - 2 * Theme.spacing) / 2)
                }
                BigExtras {
                    visible: big.knob && big.landscape && !big.knobCorner
                    across: true
                    Layout.fillHeight: true
                    // Two buttons, or three with the calls chip in a voice mode.
                    Layout.preferredWidth: big.knobStepWidth * (big.callsShown ? 3.3 : 2.2)
                    Layout.maximumWidth: Layout.preferredWidth
                }
                PttButton {
                    objectName: "bigPtt"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    // Large enough to read on a tablet's large button too, and
                    // inside a low one on a phone on its side.
                    fontPx: Math.round(Math.max(Math.min(40, big.height * 0.1), Math.min(80, big.height * 0.06)))
                }
            }
        }
        TuneButton {
            visible: big.landscape && !big.knob
            direction: 1
            Layout.horizontalStretchFactor: 1
        }
        VfoKnob {
            label: big.stepText(Engine.stepHz)
            visible: big.landscape && big.knob && !big.knobCorner
            Layout.fillHeight: true
            // The smallest design's knob (a tablet 1.5 times), at most as
            // high as the column: the display takes the width it leaves.
            Layout.preferredWidth: Math.min(height, big.knobSize)
            Layout.maximumWidth: big.knobSize
        }
    }
    // A tablet on its side: the knob in the bottom right corner (outside the
    // layout, its rows leave its width free).
    BigExtras {
        visible: big.knobCorner && !big.logging
        anchors.right: cornerKnob.left
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.spacing
        anchors.bottomMargin: Theme.spacing + big.marginBottom
        width: big.knobStepWidth * 1.3
        height: big.knobSize
    }
    VfoKnob {
        id: cornerKnob
        objectName: "vfoKnobCorner"
        label: big.stepText(Engine.stepHz)
        visible: big.knobCorner && !big.logging
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.spacing + big.marginRight
        anchors.bottomMargin: Theme.spacing + big.marginBottom
        width: big.knobSize
        height: big.knobSize
    }
    // "Logged CALL" for a moment over the frequency, outside the layout so
    // it never widens the top row.
    Rectangle {
        objectName: "bigLogResult"
        visible: big.logResult.length > 0 && !big.logging
        anchors.horizontalCenter: parent.horizontalCenter
        y: Theme.spacing + big.marginTop + Theme.touchTarget + Theme.spacing
        z: 3
        width: resultText.implicitWidth + 2 * Theme.spacing
        height: resultText.implicitHeight + Theme.spacing
        radius: height / 2
        color: Theme.surface
        border.color: Theme.good
        Label {
            id: resultText
            anchors.centerIn: parent
            text: big.logResult
            color: Theme.good
            font.pixelSize: Theme.px(18)
            font.bold: true
        }
    }

    ColumnLayout {
        id: logPanel
        objectName: "bigLogPanel"
        visible: big.logging
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing + big.marginLeft
        anchors.rightMargin: Theme.spacing + big.marginRight
        anchors.topMargin: Theme.spacing + big.marginTop
        anchors.bottomMargin: Theme.spacing + big.marginBottom
        spacing: Theme.spacing
        readonly property int bigPx: Math.round(big.readingPx * 1.2)

        RowLayout {
            Layout.fillWidth: true
            AppButton {
                objectName: "bigLogCancel"
                text: qsTr("Cancel")
                focusPolicy: Qt.NoFocus
                font.pixelSize: Math.round(Math.max(Theme.buttonFont, big.readingPx * 0.7))
                leftPadding: 16
                rightPadding: 16
                onClicked: big.closeLog()
            }
            Label {
                Layout.fillWidth: true
                text: Engine.mySig.length > 0 && Engine.myRef.length > 0 ? Engine.mySig + " " + Engine.myRef.toUpperCase() : ""
                color: Theme.textDim
                font.pixelSize: Theme.px(16)
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
            // The mode with its chooser, as on the main screen (the user,
            // build 172 on Android: "Yläkulmasta pitää pystyä mode valitsemaan").
            ModeButton {
                objectName: "bigMode"
                fontSize: Theme.px(28)
            }
        }
        // Upright: the call, its lookup, then Log; on its side one row, as
        // the on-screen keyboard takes the lower part.
        GridLayout {
            Layout.fillWidth: true
            columns: big.landscape ? 2 : 1
            columnSpacing: Theme.spacing
            rowSpacing: Theme.spacing
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing
                AppTextField {
                    id: logCall
                    objectName: "bigLogCall"
                    Accessible.name: qsTr("Callsign")
                    Layout.fillWidth: true
                    // Sized to what it holds, about 16 characters (roadmap 158)
                    Layout.maximumWidth: Math.ceil(16 * font.pixelSize * 0.62) + leftPadding + rightPadding
                    placeholderText: qsTr("Callsign")
                    font.pixelSize: logPanel.bigPx
                    font.family: "monospace"
                    font.capitalization: Font.AllUppercase
                    inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    onTextChanged: {
                        if (!big.logging) return
                        Engine.workedCall = text
                        if (text.length > 0 && big.logTimeOn.length === 0)
                            big.logTimeOn = Qt.formatDateTime(new Date(new Date().getTime() + new Date().getTimezoneOffset() * 60000), "HHmm")
                        if (text.length === 0) big.logTimeOn = ""
                        lookupDelay.restart()
                    }
                    // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
                    EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                    onAccepted: big.logIt()
                    Keys.onEscapePressed: big.closeLog()
                }
                VoiceButton {
                    objectName: "bigLogVoice"
                    Layout.preferredHeight: logCall.height
                    Layout.preferredWidth: logCall.height
                    font.pixelSize: Math.round(logPanel.bigPx * 0.8)
                }
            }
            AppButton {
                objectName: "bigLogSave"
                text: (big.loggedNow ? qsTr("Log %1 again") : qsTr("Log %1")).arg(logCall.text.trim().toUpperCase())
                enabled: logCall.text.trim().length >= 3
                checked: enabled
                primary: true
                focusPolicy: Qt.NoFocus
                font.pixelSize: Math.round(Math.max(Theme.buttonFont, big.readingPx * 0.8))
                Layout.fillWidth: true   // the rest of the row beside a call field sized to its content (roadmap 158)
                Layout.preferredHeight: Math.max(Theme.touchTarget, logPanel.bigPx * 1.6)
                onClicked: big.logIt()
            }
        }
        // A call the voice button heard (roadmap 79), with its report.
        Connections {
            target: Engine
            enabled: big.logging
            function onVoiceHeard(call, report) {
                logCall.text = call
                if (report.length > 0) big.logRstSent = report
            }
        }
        Label {
            objectName: "bigLogVoiceStatus"
            visible: Engine.voiceInputOffered && Engine.voiceInputStatus.length > 0
            Layout.fillWidth: true
            text: Engine.voiceInputStatus
            color: Theme.textDim
            font.pixelSize: Theme.px(16)
            wrapMode: Text.Wrap
        }
        Timer {
            id: lookupDelay
            interval: 600
            onTriggered: {
                if (logCall.text.trim().length >= 3) Engine.lookupCallsign(logCall.text)
                big.checkLogged()
            }
        }
        Connections {
            target: Engine
            enabled: big.logging
            function onQsoLogChanged() { big.checkLogged() }
        }
        Label {
            objectName: "bigLogLookup"
            Layout.fillWidth: true
            readonly property var info: Engine.callLookup
            visible: logCall.text.trim().length >= 3 && text.length > 0
            text: (info.call || "").toUpperCase() !== logCall.text.trim().toUpperCase() ? ""
                  : [info.name, info.qth || info.country].filter(s => s && s.length > 0).join(", ")
            color: Theme.text
            font.pixelSize: Theme.px(18)
            elide: Text.ElideRight
        }
        GridLayout {
            Layout.fillWidth: true
            columns: big.landscape ? 2 : 1
            columnSpacing: Theme.spacing * 3
            rowSpacing: Theme.spacing
            Repeater {
                model: [{ key: "sent", name: qsTr("Sent") }, { key: "rcvd", name: qsTr("Rcvd") }]
                delegate: RowLayout {
                    id: reportRow
                    required property var modelData
                    readonly property string value: modelData.key === "sent" ? big.logRstSent : big.logRstRcvd
                    function step(direction) {
                        const next = big.stepReport(value, direction)
                        if (modelData.key === "sent") big.logRstSent = next
                        else big.logRstRcvd = next
                    }
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Label {
                        text: reportRow.modelData.name
                        color: Theme.textDim
                        font.pixelSize: Theme.px(18)
                        Layout.preferredWidth: Theme.px(56)
                    }
                    AppButton {
                        objectName: "bigLogDown_" + reportRow.modelData.key
                        text: "−"
                        Accessible.name: qsTr("%1 report down").arg(reportRow.modelData.name)
                        focusPolicy: Qt.NoFocus
                        font.pixelSize: logPanel.bigPx
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(Theme.touchTarget, logPanel.bigPx * 1.6)
                        onClicked: reportRow.step(-1)
                    }
                    Label {
                        objectName: "bigLogReport_" + reportRow.modelData.key
                        text: reportRow.value
                        color: Theme.text
                        font.pixelSize: logPanel.bigPx
                        font.bold: true
                        font.family: "monospace"
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: logPanel.bigPx * 2.4
                    }
                    AppButton {
                        objectName: "bigLogUp_" + reportRow.modelData.key
                        text: "+"
                        Accessible.name: qsTr("%1 report up").arg(reportRow.modelData.name)
                        focusPolicy: Qt.NoFocus
                        font.pixelSize: logPanel.bigPx
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(Theme.touchTarget, logPanel.bigPx * 1.6)
                        onClicked: reportRow.step(1)
                    }
                }
            }
        }
        // PTT takes the rest, as on Big buttons' own page (the on-screen
        // keyboard covers it while the call is typed).
        PttButton {
            objectName: "bigLogPtt"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Theme.spacing
            Layout.preferredHeight: Theme.touchTarget * 2
            Layout.minimumHeight: Theme.touchTarget
            fontPx: Math.round(Math.max(Math.min(40, big.height * 0.1), Math.min(80, big.height * 0.06)))
        }
    }

    // Roadmap 184: this view covers the display, where the antenna's STOP and
    // the question after a tuned spot are: here only while there is a turn to
    // stop or a question to answer, under the top row.
    RotatorLabel {
        id: bigRotator
        elsewhere: !turning
        z: 9
        // Upright over the two meters, so that the frequency stays readable.
        y: {
            const m = bigMetersPort
            const under = Theme.spacing + big.marginTop + bigTopRow.height + 6
            if (!m.visible) return under
            let at = 0
            for (let p = m; p && p !== big; p = p.parent) at += p.y
            return Math.max(under, at)
        }
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacing + big.marginRight
        itemHeight: 40
        cover: 1
        onOpened: bigRotatorPanel.open()
    }
    RotatorPanel { id: bigRotatorPanel }
    RotatorOffer {
        z: 9
        y: bigRotator.y + (bigRotator.visible ? bigRotator.height + 6 : 0)
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacing + big.marginRight
        width: Math.min(parent.width - 2 * anchors.rightMargin, Theme.px(520))
    }
}
