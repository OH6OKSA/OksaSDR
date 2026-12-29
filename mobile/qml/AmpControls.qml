import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The amplifier: an RF-KIT RF2K-S over its own REST API
// (MobileEngineAmp.cpp), or with a: Engine.kpa an Elecraft KPA1500
// (MobileEngineKpa.cpp: its drive and faults instead of the RF2K-S's
// frequency, interface and status; control over its TCP connection: the
// antennas ANT1 / ANT2, the ATU mode, the fault clear, Tune its ATU's full
// search, the fans' minimum speed). Its state, forward and reflected power, SWR, the
// PA's temperature, voltage and current, band, frequency, tuner, antenna and
// interface, as the amplifier reports them; with Control on (Radio Setup ›
// Amp), Operate / Standby, the internal antennas and the error reset, each
// confirmed first, none while the radio transmits, and shown only as the
// amplifier reads them back; and Tune, a carrier for the amplifier's own
// tuner (Engine.ampTune). A KPA1500's fan minimum (− / +, roadmap 103)
// goes without a question and also while transmitting: it switches no RF,
// and the amplifier still speeds the fans up as it warms. With a:
// Engine.kpa500 an Elecraft KPA500 (MobileEngineElecraft.cpp: no antennas,
// ATU or tune of its own; fan minimum 0-6; with Control its band follows the
// radio's TX frequency; its power On / Off as its own power button, On also
// while it is silent, as it is off). The tab shows once an amplifier is set up.
ColumnLayout {
    id: ampTab
    spacing: Theme.spacing / 2

    property var a: Engine.amp
    readonly property bool kpa: a.model === "KPA1500"
    readonly property bool kpa500: a.model === "KPA500"
    // Roadmap 480: a KM3KM Mercury LUX over a serial port (experimental):
    // antennas 1-3, Operate / Standby, no tune or fault reset of its own.
    readonly property bool lux: a.model === "Mercury LUX"
    readonly property bool elecraft: kpa || kpa500
    readonly property int fanMax: kpa500 ? 6 : 5
    readonly property bool reading: a.state === "connected"
    readonly property bool control: !!a.control
    readonly property bool transmitting: Engine.radioTransmitting
    // A command can go: control on, the amplifier read, the radio in
    // receive and no other command waiting for its answer.
    readonly property bool canCommand: control && reading && !transmitting && !a.pending
                                       && (!kpa || (a.link === "connected" && !a.tune))
                                       && (!kpa500 || !a.busy)
    // A KPA1500's or KPA500's fan minimum: the same, but also while transmitting.
    readonly property bool canFan: (kpa && control && reading && !a.pending && a.link === "connected" && !a.tune)
                                   || (kpa500 && control && reading && !a.pending && !a.busy)
    // A KPA500's power: over the bridge's link also while the amplifier is
    // silent (off it answers nothing; On wakes it), never while transmitting.
    readonly property bool poweredOn: reading && a.power === true
    readonly property bool canPower: kpa500 && control && !!a.linkUp && !transmitting && !a.pending && !a.busy
    // The tune carrier for the amplifier's tuner is on, or STANDBY is
    // being asked for it.
    readonly property bool tuneRunning: !!a.tune
    function antennaState(n) {
        const list = a.antennaList || []
        for (let i = 0; i < list.length; ++i)
            if (list[i].type === "INTERNAL" && list[i].number === n) return list[i].state
        return ""
    }
    readonly property var external: {
        const list = a.antennaList || []
        for (let i = 0; i < list.length; ++i)
            if (list[i].type === "EXTERNAL") return list[i]
        return null
    }

    // Forward peak, as the desktop applet's forward gauge: the highest
    // reading of the last 3 s, the marker falling back over the full scale
    // in about 3.7 s. Between the amplifier's readings (half a second in
    // receive, 250 ms while transmitting) it keeps the peaks in sight.
    readonly property real fwdNow: reading && a.fwd !== undefined ? a.fwd : 0
    property var fwdSamples: []
    property real fwdPeak: 0
    function recordForward() {
        const now = Date.now()
        fwdSamples = fwdSamples.filter(x => now - x[0] <= 3000).concat([[now, fwdNow]])
        if (fwdNow >= fwdPeak) fwdPeak = fwdNow
    }
    onFwdNowChanged: Qt.callLater(recordForward)
    onReadingChanged: { fwdSamples = []; fwdPeak = 0 }
    Timer {
        interval: 100
        repeat: true
        running: ampTab.fwdPeak > ampTab.fwdNow
        onTriggered: {
            const now = Date.now()
            ampTab.fwdSamples = ampTab.fwdSamples.filter(x => now - x[0] <= 3000)
            const windowMax = ampTab.fwdSamples.reduce((m, x) => Math.max(m, x[1]), ampTab.fwdNow)
            ampTab.fwdPeak = Math.max(windowMax, ampTab.fwdPeak - 1600 / 3.7 * 0.1)
        }
    }
    function num(v, digits, unit) {
        return v === undefined ? "–" : Number(v).toFixed(digits) + (unit ? " " + unit : "")
    }
    function text(v) { return v === undefined || v === "" ? "–" : v }

    component Info: RowLayout {
        property string label
        property string value
        Layout.fillWidth: true
        Label { text: parent.label; color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        Label {
            text: parent.value
            color: Theme.text
            font.pixelSize: Theme.px(15)
            font.bold: true
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
            Layout.maximumWidth: ampTab.width * 0.6
        }
    }

    // ---- Name, link and Operate / Standby (shown, not a button) ----
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: (ampTab.a.device || "RF2K-S") + (ampTab.a.name ? "  " + ampTab.a.name : "")
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(17)
            font.bold: true
            elide: Text.ElideRight
        }
        Rectangle {
            objectName: "ampOperate"
            visible: ampTab.reading && ampTab.a.operate !== undefined
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Amplifier %1").arg(ampTab.a.operate || "")
            radius: 4
            color: ampTab.a.operate === "OPERATE" ? Theme.transmit : Theme.surfaceRaised
            border.color: ampTab.a.operate === "OPERATE" ? Theme.transmit : Theme.textDim
            implicitWidth: operateText.implicitWidth + 16
            implicitHeight: operateText.implicitHeight + 8
            Label {
                id: operateText
                anchors.centerIn: parent
                text: ampTab.a.operate || ""
                color: ampTab.a.operate === "OPERATE" ? "white" : Theme.text
                font.pixelSize: Theme.px(14)
                font.bold: true
            }
        }
    }
    Label {
        objectName: "ampState"
        Layout.fillWidth: true
        text: {
            const a = ampTab.a
            if (!a.on) return qsTr("Reading is off (Radio Setup › Amp).")
            if (a.state === "connected" && ampTab.lux)
                return (!ampTab.control ? qsTr("Read from %1, read only.") : qsTr("Read from %1.")).arg(a.target)
                       + " " + qsTr("Experimental: KM3KM publishes no protocol; this follows a capture of its own software (thanks Rick N0VT).")
            if (a.state === "connecting" && ampTab.lux) return qsTr("Opened %1, waiting for the amplifier's status…").arg(a.target)
            if (a.state === "connected")
                return ampTab.kpa500 ? (!ampTab.control ? qsTr("Read from %1, read only.").arg(a.target) : qsTr("Read from %1.").arg(a.target))
                     : ampTab.kpa && !ampTab.control ? qsTr("Read from %1 every half second, read only.").arg(a.target)
                     : qsTr("Read from %1, every half second.").arg(a.target)
            if (a.state === "failed") return qsTr("%1 not reached: %2. Trying again…").arg(a.target).arg(a.error)
            if (a.state === "connecting" && a.linkUp)
                return ampTab.control ? qsTr("Link to %1 open, but the amplifier does not answer: it is off (Power › On below wakes it), or the bridge is not connected to it.").arg(a.target)
                                      : qsTr("Link to %1 open, but the amplifier does not answer: it is off, or the bridge is not connected to it.").arg(a.target)
            if (a.state === "connecting") return qsTr("Connecting to %1…").arg(a.target)
            return qsTr("Read while connected to a radio.")
        }
        color: ampTab.reading ? Theme.textDim : (ampTab.a.state === "failed" ? Theme.transmit : Theme.textDim)
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // A fault or error first, where it is seen without scrolling (the
    // KPA1500 goes to STANDBY on one).
    Label {
        objectName: "ampError"
        Layout.fillWidth: true
        visible: !!ampTab.a.ifaceError || !!ampTab.a.fault
        text: ampTab.a.fault ? qsTr("Amplifier fault: %1").arg(ampTab.a.fault)
                             : qsTr("Amplifier error: %1").arg(ampTab.a.ifaceError || "")
        color: Theme.transmit
        font.pixelSize: Theme.px(15)
        font.bold: true
        wrapMode: Text.Wrap
    }

    // ---- Power and SWR on the amplifier's own scales (upstream's applet:
    // forward 0-1600 W, reflected 0-200 W; SWR red from 2:1) ----
    GridLayout {
        Layout.fillWidth: true
        columns: ampTab.width >= 560 ? 3 : 1
        columnSpacing: Theme.spacing
        rowSpacing: 4
        BarGauge {
            objectName: "ampForward"
            panel: true
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(50, Theme.px(52))
            kind: qsTr("Forward")
            min: 0
            max: ampTab.kpa500 ? 600 : 1600
            red: ampTab.kpa500 ? 550 : 1500
            live: ampTab.reading && ampTab.a.fwd !== undefined
            value: ampTab.a.fwd || 0
            text: qsTr("Forward") + " " + ampTab.num(ampTab.a.fwd, 0, "W")
            peak: ampTab.fwdPeak
            showPeak: true
        }
        BarGauge {
            objectName: "ampReflected"
            panel: true
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(50, Theme.px(52))
            kind: qsTr("Reflected")
            min: 0
            max: ampTab.kpa500 ? 100 : 200
            // 2:1 SWR at the present forward power is 11 % reflected; no
            // red zone in receive.
            red: (ampTab.a.fwd || 0) >= 1 ? Math.max(1, ampTab.a.fwd * 0.111) : 1e9
            live: ampTab.reading && ampTab.a.refl !== undefined
            value: ampTab.a.refl || 0
            text: qsTr("Reflected") + " " + ampTab.num(ampTab.a.refl, 0, "W")
        }
        BarGauge {
            objectName: "ampSwr"
            panel: true
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(50, Theme.px(52))
            kind: qsTr("SWR")
            min: 1
            max: 3
            red: 2
            // Held at 1 below 1 W forward, as the amplifier applets do.
            live: ampTab.reading && ampTab.a.swr !== undefined
            value: (ampTab.a.fwd || 0) >= 1 ? (ampTab.a.swr || 1) : 1
            text: qsTr("SWR") + " " + ((ampTab.a.fwd || 0) >= 1 ? ampTab.num(ampTab.a.swr, 2, "") : "–")
        }
    }

    // ---- The rest, as label and value ----
    GridLayout {
        Layout.fillWidth: true
        columns: ampTab.width >= 560 ? 2 : 1
        columnSpacing: Theme.spacing * 2
        rowSpacing: 2
        Info { label: qsTr("Temperature"); value: ampTab.num(ampTab.a.temp, 0, "°C") }
        // The fans' speed now (0 off to 5) and the minimum set for them.
        Info {
            objectName: "kpaFan"
            visible: ampTab.elecraft
            label: qsTr("Fan")
            value: ampTab.kpa500 ? (ampTab.a.fanMin === undefined ? "–" : qsTr("min %1").arg(ampTab.a.fanMin))
                 : ampTab.a.fan === undefined ? "–"
                 : ampTab.a.fanMin === undefined ? String(ampTab.a.fan)
                 : qsTr("%1 (min %2)").arg(ampTab.a.fan).arg(ampTab.a.fanMin)
        }
        Info { label: qsTr("Voltage"); value: ampTab.num(ampTab.a.volts, 1, "V") }
        Info { label: qsTr("Current"); value: ampTab.num(ampTab.a.amps, ampTab.kpa ? 0 : 1, "A") }
        Info { visible: ampTab.kpa; label: qsTr("Drive"); value: ampTab.num(ampTab.a.drive, 0, "W") }
        Info { label: qsTr("Band"); value: ampTab.text(ampTab.a.band) }
        Info { visible: !ampTab.elecraft && !ampTab.lux; label: qsTr("Frequency"); value: ampTab.text(ampTab.a.freq) }
        Info { visible: !ampTab.kpa500; label: qsTr("Antenna"); value: ampTab.text(ampTab.a.antenna) }
        Info {
            visible: !ampTab.kpa500 && !ampTab.lux
            label: qsTr("Tuner")
            value: ampTab.a.tuner === undefined ? "–"
                 : ampTab.a.tuner + (ampTab.a.tunerSetup && ampTab.a.tunerSetup !== "–" ? " (" + ampTab.a.tunerSetup + ")" : "")
        }
        Info { visible: !ampTab.elecraft && !ampTab.lux; label: qsTr("Interface"); value: ampTab.text(ampTab.a.iface) }
        Info { visible: !ampTab.elecraft && !ampTab.lux; label: qsTr("Status"); value: ampTab.text(ampTab.a.status) }
        Info { visible: !ampTab.lux; label: qsTr("Firmware"); value: ampTab.text(ampTab.a.firmware) }
    }

    // ---- Control (Radio Setup › Amp › Control the amplifier) ----
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        visible: ampTab.control
        spacing: Theme.spacing / 2

        // A KPA500's power as a pair, as its own power button: On dark while
        // it answers as on, Off while it answers as off (^ON0) just before it
        // goes silent; each asks first.
        RowLayout {
            visible: ampTab.kpa500
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("Power"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            AppButton {
                objectName: "ampPowerOn"
                Accessible.name: qsTr("%1: %2").arg(qsTr("Power")).arg(text)
                text: qsTr("On")
                checked: ampTab.poweredOn
                enabled: ampTab.canPower && !ampTab.poweredOn
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: confirm.ask("poweron", 0)
            }
            AppButton {
                objectName: "ampPowerOff"
                Accessible.name: qsTr("%1: %2").arg(qsTr("Power")).arg(text)
                text: qsTr("Off")
                checked: ampTab.reading && ampTab.a.power === false
                enabled: ampTab.canPower && ampTab.poweredOn
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: confirm.ask("poweroff", 0)
            }
        }
        // Operate / Standby as a pair, the amplifier's present mode the dark
        // one; the other asks first.
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("Mode"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            AppButton {
                objectName: "ampStandby"
                text: qsTr("Standby")
                checked: ampTab.a.operate === "STANDBY"
                enabled: ampTab.canCommand && ampTab.a.operate !== undefined
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: if (!checked) confirm.ask("standby", 0)
            }
            AppButton {
                objectName: "ampOperateButton"
                text: qsTr("Operate")
                checked: ampTab.a.operate === "OPERATE"
                enabled: ampTab.canCommand && ampTab.a.operate !== undefined
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: if (!checked) confirm.ask("operate", 0)
            }
        }
        // The internal antennas 1-4, the active one dark; one the amplifier
        // has not set up is dim. The external antenna is shown, not switched.
        RowLayout {
            visible: !ampTab.kpa500
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("Antenna"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            Repeater {
                // A fixed model: the buttons stay while the readings change.
                // A KPA1500's two connectors, ANT1 and ANT2.
                model: ampTab.lux ? 3 : ampTab.kpa ? 2 : 4
                delegate: AppButton {
                    required property int index
                    readonly property int number: index + 1
                    readonly property string antState: ampTab.lux ? (ampTab.a.antenna === undefined ? "" : ampTab.a.antenna === number ? "ACTIVE" : "AVAILABLE")
                        : !ampTab.kpa ? ampTab.antennaState(number)
                        : ampTab.a.antenna === undefined ? ""
                        : ampTab.a.antenna === "ANT" + number ? "ACTIVE" : "AVAILABLE"
                    objectName: "ampAntenna" + number
                    visible: antState !== ""
                    text: ampTab.kpa ? "ANT" + number : number
                    checked: antState === "ACTIVE"
                    // The active one stays bright (it is the present state);
                    // a tap on it asks nothing.
                    enabled: ampTab.canCommand && antState !== "DISABLED"
                    Accessible.name: qsTr("Antenna %1").arg(number)
                    Layout.preferredWidth: ampTab.kpa ? Math.max(Theme.touchTarget, implicitWidth) : Theme.touchTarget
                    onClicked: if (!checked) confirm.ask("antenna", number)
                }
            }
            Rectangle {
                visible: ampTab.external !== null
                readonly property bool active: !!ampTab.external && ampTab.external.state === "ACTIVE"
                Accessible.role: Accessible.StaticText
                Accessible.name: active ? qsTr("External antenna, active") : qsTr("External antenna, not active")
                radius: Theme.radius
                color: active ? Theme.buttonFaceOn : "transparent"
                border.color: Theme.textDim
                implicitWidth: extText.implicitWidth + 12
                implicitHeight: Theme.touchTarget
                Label {
                    id: extText
                    anchors.centerIn: parent
                    text: ampTab.external ? ampTab.external.label.replace(/^External/i, "EXT") : ""
                    color: parent.active ? Theme.buttonTextOn : Theme.textDim
                    font.pixelSize: Theme.buttonFont
                }
            }
        }
        // A KPA1500's ATU mode for this band and antenna, as a pair.
        RowLayout {
            visible: ampTab.kpa
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("ATU"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            AppButton {
                objectName: "kpaAtuIn"
                Accessible.name: qsTr("%1: %2").arg(qsTr("ATU")).arg(text)
                text: qsTr("In line")
                checked: ampTab.a.atu === "INLINE"
                enabled: ampTab.canCommand && ampTab.a.atu !== undefined
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: if (!checked) confirm.ask("atuIn", 0)
            }
            AppButton {
                objectName: "kpaAtuBypass"
                Accessible.name: qsTr("%1: %2").arg(qsTr("ATU")).arg(text)
                text: qsTr("Bypass")
                checked: ampTab.a.atu === "BYPASS"
                enabled: ampTab.canCommand && ampTab.a.atu !== undefined
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: if (!checked) confirm.ask("atuBypass", 0)
            }
        }
        // A KPA1500's fans: the minimum speed, 0 (off) to 5 (a KPA500's to 6),
        // a step a tap; what the amplifier reads back between − and +.
        RowLayout {
            visible: ampTab.elecraft
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("Fan minimum"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            AppButton {
                objectName: "kpaFanDown"
                text: "−"
                enabled: ampTab.canFan && ampTab.a.fanMin !== undefined && ampTab.a.fanMin > 0
                Accessible.name: qsTr("Lower the fan's minimum speed")
                Layout.preferredWidth: Theme.touchTarget
                onClicked: ampTab.kpa500 ? Engine.kpa500SetFanMinimum(ampTab.a.fanMin - 1) : Engine.kpaSetFanMinimum(ampTab.a.fanMin - 1)
            }
            Label {
                objectName: "kpaFanMin"
                text: ampTab.a.fanMin === undefined ? "–" : String(ampTab.a.fanMin)
                color: Theme.text
                font.pixelSize: Theme.px(17)
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                Layout.preferredWidth: Theme.touchTarget
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Fan minimum speed %1 of %2").arg(text).arg(ampTab.fanMax)
            }
            AppButton {
                objectName: "kpaFanUp"
                text: "+"
                enabled: ampTab.canFan && ampTab.a.fanMin !== undefined && ampTab.a.fanMin < ampTab.fanMax
                Accessible.name: qsTr("Raise the fan's minimum speed")
                Layout.preferredWidth: Theme.touchTarget
                onClicked: ampTab.kpa500 ? Engine.kpa500SetFanMinimum(ampTab.a.fanMin + 1) : Engine.kpaSetFanMinimum(ampTab.a.fanMin + 1)
            }
        }
        // Tune: the amplifier's own tuner needs a carrier and its Tune
        // pressed (on its screen, or over VNC); this sends the carrier, in
        // STANDBY, and keeps it while the app is away, 20 s at most.
        // A KPA500's band, following the radio's TX frequency (Control on).
        Label {
            objectName: "kpa500Band"
            visible: ampTab.kpa500 && !!ampTab.a.bandTracking
            Layout.fillWidth: true
            text: qsTr("Band: %1").arg(ampTab.a.bandTracking || "")
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.Wrap
        }
        RowLayout {
            visible: !ampTab.kpa500 && !ampTab.lux
            Layout.fillWidth: true
            spacing: 4
            Label { text: qsTr("Tuner"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
            AppButton {
                objectName: "ampTune"
                text: ampTab.a.tune === "carrier" ? qsTr("Stop  %1 s").arg(ampTab.a.tuneLeft)
                    : ampTab.tuneRunning ? qsTr("Stop") : qsTr("Tune")
                checked: ampTab.tuneRunning
                enabled: ampTab.tuneRunning || (ampTab.canCommand && ampTab.a.operate !== undefined)
                Accessible.name: ampTab.tuneRunning ? qsTr("Stop the tune carrier") : qsTr("Tune carrier for the amplifier's tuner")
                Layout.preferredWidth: Math.max(Theme.buttonWidth * 2 + 4, implicitWidth)
                // Outside the amplifier's tune power (RF2K-S 4-39 W, KPA1500
                // 10-50 W) the engine refuses with the reason, no question.
                readonly property bool powerOk: ampTab.kpa ? Engine.tunePower >= 10 && Engine.tunePower <= 50
                                                           : Engine.tunePower >= 4 && Engine.tunePower <= 39
                onClicked: ampTab.tuneRunning ? (ampTab.kpa ? Engine.kpaTuneStop() : Engine.ampTuneStop())
                         : !powerOk ? (ampTab.kpa ? Engine.kpaTune() : Engine.ampTune())
                         : confirm.ask("tune", 0)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            AppButton {
                objectName: "ampReset"
                visible: !ampTab.lux
                text: ampTab.elecraft ? qsTr("Clear fault") : qsTr("Reset error")
                enabled: ampTab.canCommand
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                onClicked: confirm.ask("reset", 0)
            }
            Label {
                objectName: "ampCommandState"
                Layout.fillWidth: true
                text: ampTab.a.tune === "carrier"
                      ? (ampTab.kpa ? (ampTab.a.tuning ? qsTr("The amplifier's ATU is tuning…")
                                                      : qsTr("Carrier on at %1 W for the amplifier's ATU.").arg(Engine.tunePower))
                         : ampTab.a.tuner === "TUNING" ? qsTr("The amplifier is tuning…")
                         : qsTr("Carrier on at %1 W: press Tune on the amplifier's screen (VNC).").arg(Engine.tunePower))
                    : ampTab.a.tune === "standby" ? qsTr("Asking the amplifier for STANDBY…")
                    : ampTab.a.pending === "power on" ? qsTr("Waking the amplifier: it answers once it has started…")
                    : ampTab.a.pending === "power off" ? qsTr("Turning the amplifier off…")
                    : ampTab.a.pending ? qsTr("Asking the amplifier…")
                    : ampTab.kpa500 && ampTab.a.busy ? qsTr("The KAT500's tune holds the amplifier in STANDBY…")
                    : ampTab.kpa && ampTab.a.link === "connecting" ? qsTr("Control link: connecting…")
                    : ampTab.kpa && ampTab.a.link === "failed"
                      ? qsTr("Control link not connected (%1): the KPA1500 takes one TCP connection; Elecraft's KPA1500 Utility may hold it. Trying again…").arg(ampTab.a.linkError)
                    : ampTab.transmitting ? (ampTab.elecraft ? qsTr("Not while transmitting (the fan minimum works).") : qsTr("Not while transmitting."))
                    : ampTab.a.result || ""
                color: ampTab.a.tune === "carrier" ? Theme.warning
                     : ampTab.kpa && ampTab.a.link === "failed" ? Theme.transmit
                     : ampTab.a.pending || ampTab.transmitting || (ampTab.kpa && ampTab.a.link === "connecting") ? Theme.textDim
                     : ampTab.a.resultOk ? Theme.good : Theme.transmit
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        text: ampTab.lux
              ? (ampTab.control ? qsTr("Each change asks you first and none works while the radio transmits; the tab shows only what the amplifier reads back. The readings come while it transmits; the tuner and a fault reset stay on the amplifier itself.")
                                : qsTr("Read only: nothing is sent that changes the amplifier. Control in Radio Setup › Amp adds Operate / Standby and the antenna."))
              : ampTab.control && ampTab.kpa500
              ? qsTr("Each change asks you first and none works while the radio transmits; the tab shows only what the amplifier reads back. Power turns the amplifier on or off as its own power button does (On needs its rear power switch on). Its band follows the radio's TX frequency (a Flex gives the KPA500 no band data), never while transmitting. The fan minimum changes at a tap, also while transmitting.")
              : ampTab.kpa500
              ? qsTr("Read only: nothing is sent that changes the amplifier, and its band does not follow the radio. Control in Radio Setup › Amp adds the power, Operate / Standby, the band following the radio, the fan minimum and the fault clear.")
              : ampTab.control && ampTab.kpa
              ? qsTr("Each change asks you first and none works while the radio transmits; the tab shows only what the amplifier reads back. Tune starts the ATU's full search and sends the carrier it needs. The fan minimum changes at a tap, also while transmitting; the amplifier still speeds the fans up as it warms.")
              : ampTab.control
              ? qsTr("Each change asks you first and none works while the radio transmits; the tab shows only what the amplifier reads back. Tune sends the carrier the amplifier's tuner needs; its Tune is pressed on the amplifier's own screen.")
              : ampTab.kpa
              ? qsTr("Read only: nothing is sent that changes the amplifier. Control in Radio Setup › Amp adds Operate / Standby, the antenna, the ATU, Tune, the fan minimum and the fault clear.")
              : qsTr("Read only: nothing is sent that changes the amplifier. Control in Radio Setup › Amp adds Operate / Standby, the antenna and the error reset.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // One confirmation per change, naming it, as the app's other offers
    // (SetupSuggestion); it closes by itself when the change could no
    // longer go (the radio keyed, the link lost, control turned off).
    Dialog {
        id: confirm
        objectName: "ampConfirm"
        // Named on its item: Accessible on a Popup itself is refused ("must be
        // attached to an object deriving from Item").
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => confirmTitle.text)
        property string action: ""
        property int antenna: 0
        function ask(what, n) {
            action = what
            antenna = n
            open()
        }
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(440, parent ? parent.width - 24 : 400)
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
        readonly property bool stillPossible: action === "poweron" ? ampTab.canPower && !ampTab.poweredOn
                                            : action === "poweroff" ? ampTab.canPower && ampTab.poweredOn
                                            : ampTab.canCommand
        onStillPossibleChanged: if (!stillPossible && opened) close()
        // "antenna 1" for an internal one, the external one by its label.
        readonly property string activeAntenna: {
            const label = ampTab.a.antenna || ""
            return /^[0-9]+$/.test(label) ? qsTr("antenna %1").arg(label) : (label || qsTr("the present antenna"))
        }
        // The antenna asked for, by the amplifier's own name for it.
        readonly property string askedAntenna: ampTab.kpa ? "ANT" + antenna : qsTr("antenna %1").arg(antenna)

        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                id: confirmTitle
                objectName: "ampConfirmTitle"
                Layout.fillWidth: true
                text: confirm.action === "poweron" ? qsTr("Turn the KPA500 on?")
                    : confirm.action === "poweroff" ? qsTr("Turn the KPA500 off?")
                    : confirm.action === "operate" ? qsTr("Put the amplifier in OPERATE?")
                    : confirm.action === "standby" ? qsTr("Put the amplifier in STANDBY?")
                    : confirm.action === "antenna" ? qsTr("Switch the amplifier to %1?").arg(confirm.askedAntenna)
                    : confirm.action === "atuIn" ? qsTr("Put the amplifier's ATU in line?")
                    : confirm.action === "atuBypass" ? qsTr("Bypass the amplifier's ATU?")
                    : confirm.action === "tune" ? (ampTab.kpa ? qsTr("Tune the amplifier's ATU?") : qsTr("Send a tune carrier for the amplifier?"))
                    : ampTab.elecraft ? qsTr("Clear the amplifier's fault?")
                    : qsTr("Reset the amplifier's error?")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(18)
                font.bold: true
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: confirm.action === "poweron"
                      ? qsTr("The amplifier starts as with its own power button; its rear power switch must be on. Its readings and controls come once it answers, in a few seconds.")
                    : confirm.action === "poweroff"
                      ? qsTr("The amplifier turns off as with its own power button and answers nothing until it is turned on again (On here wakes it while its rear power switch is on).")
                    : confirm.action === "operate" && ampTab.kpa500
                      ? qsTr("The next transmission goes through the amplifier. The KPA500 gives its 500 W from about 30 W; much more drive faults it: the radio's power is now %1.").arg(Engine.rfPower + (Engine.rfPowerIsPercent ? " %" : " W"))
                        + (!Engine.rfPowerIsPercent && Engine.rfPower > 40 ? " " + qsTr("Lower it first.") : "")
                        + (ampTab.a.bandTracking ? " " + qsTr("Band: %1").arg(ampTab.a.bandTracking) : "")
                    : confirm.action === "operate" && ampTab.kpa
                      ? qsTr("The next transmission goes through the amplifier. The KPA1500 gives 1500 W from 50-60 W and faults above 65 W in: the radio's power is now %1.").arg(Engine.rfPower + (Engine.rfPowerIsPercent ? " %" : " W"))
                        + (!Engine.rfPowerIsPercent && Engine.rfPower > 65 ? " " + qsTr("Lower it to 50-60 W first.") : "")
                    : confirm.action === "operate"
                      ? qsTr("The next transmission goes through the amplifier: check that the radio's power suits it.")
                    : confirm.action === "standby"
                      ? qsTr("The radio's signal goes past the amplifier, not amplified.")
                    : confirm.action === "antenna"
                      ? qsTr("The amplifier's output moves from %1 to %2. Check that %2 is connected and suits this band.").arg(confirm.activeAntenna).arg(confirm.askedAntenna)
                    : confirm.action === "atuIn"
                      ? qsTr("The ATU matches the antenna on this band and antenna with its stored settings (Tune trains it).")
                    : confirm.action === "atuBypass"
                      ? qsTr("The antenna is connected straight, without the ATU: check that its SWR suits the power.")
                    : confirm.action === "tune" && ampTab.kpa
                      ? qsTr("The amplifier goes to STANDBY, its ATU starts a full-search tune and the radio transmits a TUNE carrier at %1 W until the amplifier shows the tune done, for up to 20 s. Put it back in OPERATE afterwards.").arg(Engine.tunePower)
                    : confirm.action === "tune"
                      ? qsTr("The amplifier goes to STANDBY and the radio transmits a TUNE carrier at %1 W for up to 20 s, also while you open the amplifier's own screen (VNC) to press its Tune. It stops by itself once the amplifier has tuned, or after 20 s.").arg(Engine.tunePower)
                    : ampTab.kpa500
                      ? qsTr("Clears the KPA500's present fault (fault %1). Deal with the cause first.").arg(ampTab.a.fault || "–")
                    : ampTab.kpa
                      ? qsTr("Clears the KPA1500's present fault (a temperature fault clears only as it cools). Deal with the cause first.")
                      : qsTr("Clear the RF-KIT's error state? Make sure the cause of the error has been resolved first.")
                color: Theme.textDim
                font.pixelSize: Theme.px(15)
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "ampConfirmNo"
                    text: qsTr("Cancel")
                    Layout.fillWidth: true
                    onClicked: confirm.close()
                }
                AppButton {
                    objectName: "ampConfirmYes"
                    text: confirm.action === "poweron" ? qsTr("On")
                        : confirm.action === "poweroff" ? qsTr("Off")
                        : confirm.action === "operate" ? qsTr("Operate")
                        : confirm.action === "standby" ? qsTr("Standby")
                        : confirm.action === "antenna" ? (ampTab.kpa ? confirm.askedAntenna : qsTr("Antenna %1").arg(confirm.antenna))
                        : confirm.action === "atuIn" ? qsTr("In line")
                        : confirm.action === "atuBypass" ? qsTr("Bypass")
                        : confirm.action === "tune" ? qsTr("Tune")
                        : ampTab.elecraft ? qsTr("Clear")
                        : qsTr("Reset")
                    checked: true
                    primary: true
                    Layout.fillWidth: true
                    onClicked: {
                        const what = confirm.action
                        const n = confirm.antenna
                        confirm.close()
                        if (ampTab.lux) {
                            if (what === "operate" || what === "standby") Engine.luxSetOperate(what === "operate")
                            else if (what === "antenna") Engine.luxSelectAntenna(n)
                        } else if (ampTab.kpa500) {
                            if (what === "poweron" || what === "poweroff") Engine.kpa500SetPower(what === "poweron")
                            else if (what === "operate" || what === "standby") Engine.kpa500SetOperate(what === "operate")
                            else if (what === "reset") Engine.kpa500ClearFault()
                        } else if (ampTab.kpa) {
                            if (what === "operate" || what === "standby") Engine.kpaSetOperate(what === "operate")
                            else if (what === "antenna") Engine.kpaSelectAntenna(n)
                            else if (what === "atuIn" || what === "atuBypass") Engine.kpaSetAtu(what === "atuIn")
                            else if (what === "reset") Engine.kpaClearFault()
                            else if (what === "tune") Engine.kpaTune()
                        } else if (what === "operate" || what === "standby") Engine.ampSetOperate(what === "operate")
                        else if (what === "antenna") Engine.ampSelectAntenna(n)
                        else if (what === "reset") Engine.ampResetError()
                        else if (what === "tune") Engine.ampTune()
                    }
                }
            }
        }
    }
}
