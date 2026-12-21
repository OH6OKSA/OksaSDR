import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// TX audio chain (Ian Gilchrist VK1HF, 2026-12-22): the whole way from the
// microphone to the air on one screen, so one can see what is on and where.
// This device's stages in the order they run (lit while on, grey while off
// or passed by), the link to the radio, the radio's own stages with their
// settings, and where the monitor (MON) is taken: it comes back from the
// radio before the radio's processing, so PROC, DEXP and the rest are heard
// only on another receiver (Ian's test on the air). The order of the
// radio's stages inside the radio is not published; they are drawn in the
// order of its TX settings. Every value is live; nothing here changes
// anything.
Popup {
    id: view
    objectName: "txChainView"
    Component.onCompleted: contentItem.parent.Accessible.name = qsTr("TX audio chain")
    parent: Overlay.overlay
    modal: true
    anchors.centerIn: parent
    width: parent ? parent.width * 0.95 : 800
    height: parent ? parent.height * 0.9 : 600
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius }

    readonly property var chain: Engine.txChain
    readonly property var phone: Engine.phone
    readonly property bool deviceMic: Engine.usingDeviceMicrophone
    readonly property bool daxIn: Engine.dax
    // eSSB acts only on this device's microphone, and not in CW.
    readonly property bool essbActs: deviceMic && !daxIn && !Engine.cwMode
    readonly property bool amMode: ["AM", "SAM", "DSB"].indexOf(Engine.mode) >= 0

    function db(v) {
        const n = Math.round((v || 0) * 10) / 10
        return (n > 0 ? "+" : "") + String(n).replace("-", "\u2212") + " dB"
    }
    readonly property var stageNames: ({
        gate: qsTr("Gate"), eq: qsTr("EQ"), comp: qsTr("Comp"), deess: qsTr("De-ess"),
        tube: qsTr("Tube"), exc: qsTr("EVO"), reverb: qsTr("Reverb")
    })
    readonly property var stageOnKeys: ({
        gate: "gateOn", eq: "eqOn", comp: "compOn", deess: "deessOn",
        tube: "tubeOn", exc: "excOn", reverb: "reverbOn"
    })
    function stageDetail(k) {
        const c = chain
        if (k === "gate") return db(c.gateThreshold)
        if (k === "eq") return qsTr("low cut %1 · bass %2 · presence %3")
                               .arg(c.lowCut ? c.lowCut + " Hz" : qsTr("off")).arg(db(c.bass)).arg(db(c.presence))
        if (k === "comp") return qsTr("%1 · %2:1 · makeup %3").arg(db(c.compThreshold)).arg(Math.round(c.compRatio || 0)).arg(db(c.compMakeup))
        if (k === "deess") return qsTr("%1 · %2k").arg(db(c.deessThreshold)).arg((c.deessFreq || 0) / 1000)
        if (k === "tube") return qsTr("drive %1 · %2 · mix %3 %").arg(db(c.tubeDrive)).arg(["A", "B", "C"][c.tubeModel] || "").arg(Math.round(c.tubeMix || 0))
        if (k === "exc") return qsTr("air %1 · bass %2 · %3").arg(db(c.excAir)).arg(db(c.excBass)).arg(c.excMode ? qsTr("odd") : qsTr("even"))
        if (k === "reverb") return qsTr("mix %1 % · %2 s").arg(Math.round(c.reverbMix || 0)).arg((c.reverbDecay || 0).toFixed(1))
        return ""
    }
    function radioEqDetail() {
        const bands = Engine.eqTxBands || []
        const labels = Engine.eqBandLabels || []
        const set = []
        for (let i = 0; i < bands.length; ++i) {
            if (bands[i] !== 0) set.push(labels[i] + " " + (bands[i] > 0 ? "+" : "") + String(bands[i]).replace("-", "\u2212"))
        }
        return set.length === 0 ? qsTr("flat") : set.join(" · ")
    }
    function procDetail() {
        if (Engine.procLevelMax === 2) return ["NOR", "DX", "DX+"][Engine.procLevel] || ""
        return qsTr("level %1").arg(Engine.procLevel)
    }

    // The overlaps, as the eSSB tab warns of them.
    readonly property var overlaps: {
        const o = []
        if (!essbActs) return o
        if (chain.compOn && Engine.procEnabled) o.push(qsTr("Double compression: this device's Comp and the radio's PROC"))
        if (chain.gateOn && phone.dexpOn) o.push(qsTr("Double gating: this device's Gate and the radio's DEXP"))
        if (chain.eqOn && Engine.eqTxEnabled) o.push(qsTr("Double EQ: this device's EQ and the radio's TX equalizer"))
        if (chain.eqOn && (chain.lowCut || 0) > 0)
            o.push(Engine.txFilterLow >= chain.lowCut
                   ? qsTr("Two low cuts: the radio's TX filter (%1 Hz) is higher, so this device's low cut (%2 Hz) changes nothing").arg(Engine.txFilterLow).arg(chain.lowCut)
                   : qsTr("Two low cuts: this device's low cut (%2 Hz) is above the radio's TX filter (%1 Hz) and sets the edge").arg(Engine.txFilterLow).arg(chain.lowCut))
        return o
    }

    // One block of the chain. kind: "stage" (lit while on), "fixed" (always
    // there), "tap" (the monitor), "end" (the air).
    component Node: Rectangle {
        id: node
        property string title: ""
        property string detail: ""
        property bool on: true
        property string kind: "stage"
        readonly property color edge: kind === "tap" ? Theme.warning
                                    : kind === "end" ? Theme.transmit
                                    : on ? Theme.accent : Theme.textDim
        implicitWidth: Math.max(Theme.px(120), col.implicitWidth + 16)
        implicitHeight: col.implicitHeight + 12
        radius: Theme.radius
        color: on && kind === "stage" ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.14) : "transparent"
        border.width: on || kind !== "stage" ? 2 : 1
        border.color: edge
        opacity: on || kind !== "stage" ? 1 : 0.45
        Accessible.role: Accessible.StaticText
        Accessible.name: title + (kind === "stage" ? (on ? qsTr(", on") : qsTr(", off")) : "") + (detail.length ? ", " + detail : "")
        ColumnLayout {
            id: col
            anchors.centerIn: parent
            spacing: 2
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: node.title + (node.kind === "stage" ? (node.on ? "" : "  " + qsTr("off")) : "")
                color: node.kind === "stage" ? (node.on ? Theme.text : Theme.textDim) : node.edge
                font.pixelSize: Theme.px(15)
                font.bold: node.on && node.kind !== "fixed"
            }
            Label {
                visible: node.detail.length > 0
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Theme.px(220)
                horizontalAlignment: Text.AlignHCenter
                text: node.detail
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.WordWrap
            }
        }
    }
    component Arrow: Label {
        text: "\u2192"
        color: Theme.textDim
        font.pixelSize: Theme.px(22)
        height: Theme.px(40)
        verticalAlignment: Text.AlignVCenter
        Accessible.ignored: true
    }
    component Section: Label {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        color: Theme.textDim
        font.pixelSize: Theme.px(16)
        Accessible.role: Accessible.Heading
        wrapMode: Text.WordWrap
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("TX audio chain")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(22)
                Layout.fillWidth: true
            }
            AppButton { objectName: "txChainClose"; text: qsTr("Close"); onClicked: view.close() }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("From the microphone to the air, in order. Lit: on. Grey: off or passed by.")
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: body.implicitHeight
            ScrollBar.vertical: AppScrollBar {}

            ColumnLayout {
                id: body
                width: parent.width
                spacing: Theme.spacing / 2

                // ---- This device ----
                Section {
                    text: view.daxIn ? qsTr("Source: DAX (a computer program's audio; the microphone and eSSB are not used)")
                          : view.deviceMic ? qsTr("On this device: eSSB")
                          : qsTr("On this device: not used (the microphone is plugged into the radio)")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: !view.daxIn
                    Node { kind: "fixed"; title: qsTr("Microphone"); detail: view.deviceMic ? qsTr("this device") : qsTr("the radio's socket"); on: true }
                    Arrow { visible: view.deviceMic }
                    Repeater {
                        model: view.deviceMic ? (view.chain.order || []) : []
                        delegate: Row {
                            required property string modelData
                            spacing: 6
                            Node {
                                title: view.stageNames[modelData] || modelData
                                detail: view.stageDetail(modelData)
                                on: view.essbActs && !!view.chain[view.stageOnKeys[modelData]]
                            }
                            Arrow {}
                        }
                    }
                    Node {
                        visible: view.deviceMic
                        kind: "fixed"
                        title: qsTr("Mic level")
                        detail: view.db(Engine.micGainDb)
                    }
                    Arrow { visible: view.deviceMic }
                    Node {
                        visible: view.deviceMic
                        kind: "fixed"
                        title: qsTr("Limiter")
                        detail: qsTr("always on, stops clipping")
                    }
                }

                // ---- The link ----
                Section {
                    visible: view.deviceMic && !view.daxIn
                    text: qsTr("Sent over the network to the radio")
                }

                // ---- The radio ----
                Section { text: qsTr("In the radio") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Node {
                        kind: "tap"
                        title: qsTr("MON")
                        on: Engine.monitor
                        detail: (Engine.monitor ? qsTr("on, level %1").arg(Engine.monitorGain) : qsTr("off"))
                                + " · " + qsTr("what you hear on this device")
                    }
                    Arrow {}
                    Node {
                        visible: !view.deviceMic && !view.daxIn
                        kind: "fixed"
                        title: qsTr("Mic level")
                        detail: qsTr("%1 · boost and bias in Radio setup").arg(Engine.radioMicLevel)
                    }
                    Arrow { visible: !view.deviceMic && !view.daxIn }
                    Node {
                        visible: !Engine.cwMode
                        title: qsTr("VOX")
                        on: !!view.phone.voxOn
                        detail: qsTr("level %1 · delay %2").arg(view.phone.voxLevel || 0).arg(view.phone.voxDelay || 0)
                    }
                    Arrow { visible: !Engine.cwMode }
                    Node {
                        visible: !Engine.cwMode
                        title: qsTr("DEXP")
                        on: !!view.phone.dexpOn
                        detail: qsTr("level %1").arg(view.phone.dexpLevel || 0)
                    }
                    Arrow { visible: !Engine.cwMode }
                    Node {
                        title: qsTr("TX EQ")
                        on: Engine.eqTxEnabled
                        detail: view.radioEqDetail()
                    }
                    Arrow {}
                    Node {
                        visible: !Engine.cwMode
                        title: qsTr("PROC")
                        on: Engine.procEnabled
                        detail: view.procDetail()
                    }
                    Arrow { visible: !Engine.cwMode }
                    Node {
                        kind: "fixed"
                        title: qsTr("TX filter")
                        detail: qsTr("%1 – %2 Hz").arg(Engine.txFilterLow).arg(Engine.txFilterHigh)
                    }
                    Arrow { visible: view.amMode }
                    Node {
                        visible: view.amMode
                        kind: "fixed"
                        title: qsTr("AM carrier")
                        detail: String(view.phone.amCarrier || 0)
                    }
                    Arrow {}
                    Node { kind: "end"; title: qsTr("On the air"); detail: Engine.mode }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("MON is not what goes to the air. It comes back from the radio before the radio's own processing, so VOX, DEXP, the TX EQ, PROC and the TX filter are not heard on it. To hear them, listen on another receiver.")
                    color: Theme.warning
                    font.pixelSize: Theme.px(14)
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("The radio does not publish the order of its stages; they are shown in the order of its TX settings.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(12)
                    wrapMode: Text.WordWrap
                }

                // ---- Overlaps ----
                Section { visible: view.overlaps.length > 0; text: qsTr("Overlaps") }
                Repeater {
                    model: view.overlaps
                    delegate: Label {
                        required property string modelData
                        Layout.fillWidth: true
                        text: "\u26A0 " + modelData
                        color: Theme.warning
                        font.pixelSize: Theme.px(14)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
