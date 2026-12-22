import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// TX audio chain (Ian Gilchrist VK1HF, PR #29, 2026-12-21; restyled to the
// app's look, roadmap 473, agreed on pictures 2026-12-21): the whole way from the
// microphone to the air on one screen, so one can see what is on and where.
// This device's stages in the order they run (lit while on, grey while off
// or passed by), the link to the radio, the radio's own stages with their
// settings, and where the monitor (MON) is taken: before the radio's TX EQ
// (measured, roadmap 450), so a second receiver hears the EQ and MON does
// not; the rest of the radio's stages are not claimed either way. The order of the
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
    // As wide as two columns need, as tall as the chain (no empty room
    // under it), at most the window less a margin.
    width: parent ? Math.min(parent.width * 0.95, Theme.px(980)) : 800
    height: parent ? Math.min(parent.height * 0.92, contentItem.implicitHeight + topPadding + bottomPadding) : 600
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
            if (Number(bands[i]) !== 0) set.push(labels[i] + " " + (bands[i] > 0 ? "+" : "") + String(bands[i]).replace("-", "\u2212"))
        }
        return set.length === 0 ? qsTr("flat") : set.join(" · ")
    }
    function procDetail() {
        if (Engine.procLevelMax === 2) return ["NOR", "DX", "DX+"][Engine.procLevel] || ""
        return qsTr("level %1").arg(Engine.procLevel)
    }

    // Roadmap 473 (restyled from Ian's first pass, the user 2026-12-21:
    // "tee näkymä meidän näköiseksi"): two pairs that do the same job, each
    // marked on both of its stages (as the eSSB heading warns of them).
    readonly property bool radioEqShapes: Engine.eqTxEnabled
        && (Engine.eqTxBands || []).some(function(b) { return Number(b) !== 0 })
    readonly property bool doubleComp: essbActs && !!chain.compOn && Engine.procEnabled
    readonly property bool doubleEq: essbActs && !!chain.eqOn && radioEqShapes
    readonly property bool doubleLowCut: essbActs && !!chain.eqOn && (chain.lowCut || 0) > 0
    function stageDouble(k) {
        return k === "comp" ? (doubleComp ? qsTr("×2 with PROC") : "")
             : k === "eq" ? (doubleEq ? qsTr("×2 with TX EQ") : doubleLowCut ? qsTr("low cut ×2") : "")
             : ""
    }

    // Wide enough: this device and the radio side by side, the chain going
    // down the left column and on down the right; narrower, one under the
    // other.
    readonly property bool twoColumns: width >= Theme.px(560)

    // One stage on the rail. kind: "stage" (lit while on), "fixed" (always
    // there), "tap" (where MON is taken), "end" (the air). first / last end
    // the rail at the column's top or bottom.
    component Stop: Item {
        id: stop
        property string title: ""
        property string detail: ""
        property bool on: true
        property string kind: "stage"
        property string badge: ""
        property color tint: Theme.accent
        property bool first: false
        property bool last: false
        readonly property color dotColor: kind === "tap" ? Theme.warning : kind === "end" ? Theme.transmit : tint
        readonly property bool lit: kind !== "stage" || on
        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.px(34), texts.implicitHeight + 8)
        Accessible.role: Accessible.StaticText
        Accessible.name: title + (kind === "stage" ? (on ? qsTr(", on") : qsTr(", off")) : "")
                         + (detail.length ? ", " + detail : "") + (badge.length ? ", " + badge : "")
        // The rail through the dot, broken at the column's ends.
        Rectangle {
            x: Theme.px(11) - 1
            y: stop.first ? parent.height / 2 : 0
            width: 2
            height: stop.first && stop.last ? 0 : stop.first || stop.last ? parent.height / 2 : parent.height
            color: Qt.rgba(stop.tint.r, stop.tint.g, stop.tint.b, 0.55)
        }
        // MON leaves the rail: a dashed stub to the side.
        Row {
            visible: stop.kind === "tap"
            x: Theme.px(11) + Theme.px(7)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            Repeater { model: 2; Rectangle { width: 4; height: 2; color: Theme.warning } }
        }
        Rectangle {
            id: dot
            x: Theme.px(11) - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.px(stop.kind === "end" ? 16 : 13)
            height: width
            radius: width / 2
            color: stop.lit ? stop.dotColor : Theme.surface
            border.width: 2
            border.color: stop.lit ? stop.dotColor : Theme.textDim
        }
        ColumnLayout {
            id: texts
            anchors.left: parent.left
            anchors.leftMargin: Theme.px(stop.kind === "tap" ? 38 : 28)
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Label {
                    text: stop.title
                    color: stop.kind === "end" ? Theme.transmitText : stop.kind === "tap" ? Theme.warning
                         : stop.lit ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.px(15)
                    font.bold: stop.kind === "stage" ? stop.on : stop.kind !== "fixed"
                }
                Label {
                    visible: stop.kind === "stage" && !stop.on
                    text: qsTr("off")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(12)
                }
                Item { Layout.fillWidth: true }
                // Two stages doing one job: on both of them.
                Rectangle {
                    visible: stop.badge.length > 0
                    color: Theme.warning
                    radius: 3
                    implicitWidth: badgeText.implicitWidth + 10
                    implicitHeight: badgeText.implicitHeight + 2
                    Label {
                        id: badgeText
                        anchors.centerIn: parent
                        text: stop.badge
                        color: "#10161c"
                        font.bold: true
                        font.pixelSize: Theme.px(11)
                    }
                }
            }
            Label {
                visible: stop.detail.length > 0
                Layout.fillWidth: true
                text: stop.detail
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.WordWrap
                opacity: stop.lit ? 1 : 0.7
            }
        }
    }

    // A side of the chain, as the meter chooser's sections: a framed box
    // with its tag, this device blue, the radio amber.
    component Side: Rectangle {
        id: side
        property string tag: ""
        property string title: ""
        property color tint: Theme.accent
        default property alias stops: rail.data
        color: Theme.background
        border.color: Qt.darker(tint, 1.4)
        radius: Theme.radius
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        implicitHeight: sideColumn.implicitHeight + 12
        ColumnLayout {
            id: sideColumn
            x: 6
            y: 6
            width: parent.width - 12
            spacing: 2
            RowLayout {
                spacing: 6
                Rectangle {
                    color: side.tint
                    radius: 3
                    implicitWidth: tagText.implicitWidth + 10
                    implicitHeight: tagText.implicitHeight + 2
                    Label {
                        id: tagText
                        anchors.centerIn: parent
                        text: side.tag
                        color: "#10161c"
                        font.bold: true
                        font.pixelSize: Math.round(Theme.buttonFont * 0.8)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: side.title
                    color: Theme.text
                    font.bold: true
                    font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                    wrapMode: Text.WordWrap
                }
            }
            ColumnLayout {
                id: rail
                Layout.fillWidth: true
                spacing: 0
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2
        // The title row as every popup's: what it is, Close at the right.
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("TX audio chain")
                    Accessible.role: Accessible.Heading
                    color: Theme.text
                    font.pixelSize: Theme.px(18)
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("From the microphone to the air, in order. Filled: on; hollow: off.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(12)
                    wrapMode: Text.WordWrap
                }
            }
            AppButton { objectName: "txChainClose"; text: qsTr("Close"); onClicked: view.close() }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: body.implicitHeight
            implicitHeight: body.implicitHeight
            clip: true
            contentWidth: width
            contentHeight: body.implicitHeight
            ScrollBar.vertical: AppScrollBar {}

            ColumnLayout {
                id: body
                width: parent.width
                spacing: Theme.spacing / 2

                GridLayout {
                    Layout.fillWidth: true
                    columns: view.twoColumns ? 2 : 1
                    columnSpacing: Theme.spacing
                    rowSpacing: Theme.spacing / 2

                    // ---- This device ----
                    Side {
                        tag: qsTr("THIS DEVICE")
                        title: view.daxIn ? qsTr("DAX: a program's audio")
                               : view.deviceMic ? qsTr("Microphone and eSSB")
                               : qsTr("Not used: the microphone is on the radio")
                        tint: Theme.accent
                        Stop {
                            first: true
                            last: !view.deviceMic || view.daxIn
                            kind: "fixed"
                            tint: Theme.accent
                            title: view.daxIn ? qsTr("DAX") : qsTr("Microphone")
                            detail: view.daxIn ? qsTr("eSSB and this device's microphone not used")
                                    : view.deviceMic ? qsTr("this device") : qsTr("the radio's socket")
                        }
                        Repeater {
                            model: view.deviceMic && !view.daxIn ? (view.chain.order || []) : []
                            delegate: Stop {
                                required property string modelData
                                tint: Theme.accent
                                title: view.stageNames[modelData] || modelData
                                detail: view.stageDetail(modelData)
                                on: view.essbActs && !!view.chain[view.stageOnKeys[modelData]]
                                badge: view.stageDouble(modelData)
                            }
                        }
                        Stop {
                            visible: view.deviceMic && !view.daxIn
                            kind: "fixed"
                            tint: Theme.accent
                            title: qsTr("Mic level")
                            detail: view.db(Engine.micGainDb)
                        }
                        Stop {
                            visible: view.deviceMic && !view.daxIn
                            kind: "fixed"
                            tint: Theme.accent
                            title: qsTr("Limiter")
                            detail: qsTr("always on, stops clipping")
                        }
                        Stop {
                            visible: view.deviceMic && !view.daxIn
                            last: true
                            kind: "fixed"
                            tint: Theme.accent
                            title: qsTr("To the radio")
                            detail: qsTr("over the network")
                        }
                    }

                    // ---- In the radio ----
                    Side {
                        tag: qsTr("IN THE RADIO")
                        title: qsTr("In the order of its TX settings")
                        tint: Theme.warning
                        Stop {
                            first: true
                            kind: "tap"
                            tint: Theme.warning
                            title: qsTr("MON")
                            detail: (Engine.monitor ? qsTr("on, level %1").arg(Engine.monitorGain) : qsTr("off"))
                                    + " · " + qsTr("what you hear on this device, taken before the TX EQ")
                        }
                        Stop {
                            visible: !view.deviceMic && !view.daxIn
                            kind: "fixed"
                            tint: Theme.warning
                            title: qsTr("Mic level")
                            detail: qsTr("%1 · boost and bias in Radio Setup").arg(Engine.radioMicLevel)
                        }
                        Stop {
                            visible: !Engine.cwMode
                            tint: Theme.warning
                            title: qsTr("VOX")
                            on: !!view.phone.voxOn
                            detail: qsTr("level %1 · delay %2").arg(view.phone.voxLevel || 0).arg(view.phone.voxDelay || 0)
                        }
                        Stop {
                            visible: !Engine.cwMode
                            tint: Theme.warning
                            title: qsTr("DEXP")
                            // 477: the radio's DEXP acts on its own
                            // microphone inputs only (measured on the FLEX).
                            on: !!view.phone.dexpOn && !view.deviceMic
                            detail: view.deviceMic
                                    ? qsTr("not with this device's microphone · level %1").arg(view.phone.dexpLevel || 0)
                                    : qsTr("level %1").arg(view.phone.dexpLevel || 0)
                        }
                        Stop {
                            tint: Theme.warning
                            title: qsTr("TX EQ")
                            on: Engine.eqTxEnabled
                            detail: view.radioEqDetail()
                            badge: view.doubleEq ? qsTr("×2 with EQ") : ""
                        }
                        Stop {
                            visible: !Engine.cwMode
                            tint: Theme.warning
                            title: qsTr("PROC")
                            on: Engine.procEnabled
                            detail: view.procDetail()
                            badge: view.doubleComp ? qsTr("×2 with Comp") : ""
                        }
                        Stop {
                            kind: "fixed"
                            tint: Theme.warning
                            title: qsTr("TX filter")
                            detail: qsTr("%1 – %2 Hz").arg(Engine.txFilterLow).arg(Engine.txFilterHigh)
                            badge: view.doubleLowCut ? qsTr("low cut ×2") : ""
                        }
                        Stop {
                            visible: view.amMode
                            kind: "fixed"
                            tint: Theme.warning
                            title: qsTr("AM carrier")
                            detail: String(view.phone.amCarrier || 0)
                        }
                        Stop {
                            last: true
                            kind: "end"
                            tint: Theme.warning
                            title: qsTr("On the air")
                            detail: Engine.mode
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("A second receiver hears the radio's TX EQ; MON does not. The radio does not publish the order of its stages inside it.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(12)
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
