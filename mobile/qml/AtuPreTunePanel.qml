import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// ATU band pre-tune (roadmap 296; upstream's Tools › Pre-tune ATU Bands) on
// the TX tab, the user's choice from pictures (the display stays in view to
// see the frequency is clear). Each chosen band is stepped in IARU R1
// segments of the band plan; at every point the radio sends the tune
// carrier and its ATU finds a match, kept in its memories, so later the
// tuner has the match at once. Ask at each point waits for Tune; Automatic
// runs through. Stop, PTT and a lost connection end it; the frequency goes
// back.
ColumnLayout {
    id: preTune
    spacing: Theme.spacing / 2
    readonly property var run: Engine.preTune
    readonly property bool running: !!run.running
    property bool askFirst: true
    property var chosen: ({})
    property string refusal: ""
    readonly property var bands: Engine.atuPreTuneBands()
    readonly property int pointCount: {
        let n = 0
        for (const b of bands) if (chosen[b.name]) n += b.points.length
        return n
    }
    readonly property string tunePowerText: Engine.rfPowerIsPercent ? qsTr("%1 %").arg(Engine.tunePower) : qsTr("%1 W").arg(Engine.tunePower)
    // The band the slice is on, chosen when the panel opens with none
    // chosen (the tab is made at start, before the radio's frequency).
    function chooseCurrentBand() {
        for (const name in chosen) if (chosen[name]) return
        const f = Engine.frequencyMhz
        for (const b of bands) {
            if (b.points.length > 0 && f >= b.points[0] - 0.2 && f <= b.points[b.points.length - 1] + 0.2) {
                const c = {}
                c[b.name] = true
                chosen = c
                return
            }
        }
    }
    onVisibleChanged: if (visible) chooseCurrentBand()

    Label {
        visible: !preTune.running
        Layout.fillWidth: true
        text: qsTr("Steps the chosen bands and lets the tuner find a match at every point, kept in its memories: later it has the match at once. It transmits at the tune power (%1) at each point.").arg(preTune.tunePowerText)
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // Ask at each point: each point waits for Tune (the operator checks the
    // frequency is clear); Automatic runs through.
    RowLayout {
        visible: !preTune.running
        Layout.fillWidth: true
        AppButton {
            objectName: "preTuneAsk"
            text: qsTr("Ask at each point")
            checked: preTune.askFirst
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: preTune.askFirst = true
        }
        AppButton {
            objectName: "preTuneAutomatic"
            text: qsTr("Automatic")
            checked: !preTune.askFirst
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: preTune.askFirst = false
        }
    }
    Flow {
        visible: !preTune.running
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: preTune.bands
            delegate: AppButton {
                required property var modelData
                objectName: "preTuneBand_" + modelData.name
                text: qsTr("%1  %2").arg(modelData.name).arg(modelData.points.length)
                checked: !!preTune.chosen[modelData.name]
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("%1, %2 points").arg(modelData.name).arg(modelData.points.length)
                onClicked: {
                    const c = Object.assign({}, preTune.chosen)
                    c[modelData.name] = !c[modelData.name]
                    preTune.chosen = c
                }
            }
        }
    }
    Label {
        visible: !preTune.running
        Layout.fillWidth: true
        text: qsTr("%1 points, about %2 min.").arg(preTune.pointCount).arg(Math.max(1, Math.round(preTune.pointCount * 15 / 60)))
              + (Engine.hasTunerMemories && !Engine.atuMemories ? " " + qsTr("MEM is off: turn it on first, or the tuner keeps nothing.") : "")
              + (!preTune.askFirst && !Engine.rfPowerIsPercent && Engine.tunePower > 20 ? " " + qsTr("Automatic at %1: lower the tune power if an amplifier or tuner minds it.").arg(preTune.tunePowerText) : "")
        color: (Engine.hasTunerMemories && !Engine.atuMemories) || (!preTune.askFirst && !Engine.rfPowerIsPercent && Engine.tunePower > 20) ? Theme.warning : Theme.textDim
        font.pixelSize: Theme.px(14)
        wrapMode: Text.Wrap
    }
    AppButton {
        visible: !preTune.running
        objectName: "preTuneStart"
        text: qsTr("Start")
        primary: true
        enabled: preTune.pointCount > 0
        Layout.fillWidth: true
        focusPolicy: Qt.NoFocus
        onClicked: {
            const list = []
            for (const b of preTune.bands) if (preTune.chosen[b.name]) list.push(b.name)
            preTune.refusal = Engine.preTuneStart(list, preTune.askFirst)
        }
    }
    Label {
        objectName: "preTuneRefusal"
        visible: !preTune.running && preTune.refusal.length > 0
        Layout.fillWidth: true
        text: preTune.refusal
        color: Theme.warning
        font.pixelSize: Theme.px(14)
        wrapMode: Text.Wrap
    }

    // The run.
    Label {
        objectName: "preTunePoint"
        visible: preTune.running
        Layout.fillWidth: true
        text: qsTr("%1 · point %2 of %3 · %4 MHz").arg(preTune.run.band || "").arg(preTune.run.index || 0)
              .arg(preTune.run.total || 0).arg(Number(preTune.run.mhz || 0).toFixed(4))
        color: Theme.text
        font.pixelSize: Theme.px(17)
        font.bold: true
        wrapMode: Text.Wrap
    }
    Label {
        objectName: "preTuneState"
        visible: preTune.running || (preTune.run.last || "").length > 0
        Layout.fillWidth: true
        text: (preTune.running ? (preTune.run.tuning ? qsTr("Tuning…")
                                 : preTune.run.waiting ? qsTr("Check the frequency is clear, then Tune.")
                                 : qsTr("Moving to the frequency…")) + " " : "")
              + (preTune.run.last || "")
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
        wrapMode: Text.Wrap
    }
    RowLayout {
        visible: preTune.running
        Layout.fillWidth: true
        AppButton {
            objectName: "preTuneTune"
            visible: preTune.run.ask
            enabled: !!preTune.run.waiting
            text: qsTr("Tune")
            primary: true
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.preTuneTune()
        }
        AppButton {
            objectName: "preTuneSkip"
            text: qsTr("Skip")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.preTuneSkip()
        }
        AppButton {
            objectName: "preTuneStop"
            text: qsTr("Stop")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.preTuneStop()
        }
    }
}
