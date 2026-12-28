import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// AGC from the info panel: the mode (off/slow/med/fast; picking one keeps
// the popup open), the AGC threshold (AGC-T) with Auto, Follow and the noise
// floor line, and the panadapter's RF gain, each slider with − / + for the
// last step.
Popup {
    id: chooser
    objectName: "agcChooser"
    modal: true
    dim: false
    margins: Theme.spacing
    // Above the window's unsafe bottom (Android's navigation bar or a
    // OnePlus taskbar; the home indicator), as the pages keep: a tall
    // panel scrolls instead of going under it.
    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    // From the window, not the parent: in the wrapped phone header the info
    // panel is in pieces a few labels wide (beta 45 squeezed the AGC modes
    // and sliders into one). The panadapter's RF gain sets its own.
    width: Math.min(420, Theme.windowWidth - 2 * Theme.spacing)
    // One label width for both slider rows, wide enough for a negative RF
    // gain ("RF gain  -10 dB" ran into the − button at 90).
    readonly property real labelWidth: Math.max(90, Math.ceil(widestLabel.width) + 4)
    TextMetrics {
        id: widestLabel
        text: qsTr("RF gain  %1 dB").arg(Math.min(Engine.rfGainLow, -10))
        font.pixelSize: 14
    }
    background: Rectangle {
        color: Theme.surface
        border.color: Theme.surfaceRaised
        radius: Theme.radius
        RealPaint {}
    }
    contentItem: PanelContent {
        title: qsTr("AGC")
        panel: chooser
        rowSpacing: Theme.spacing / 2
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: Engine.agcModes
                delegate: AppButton {
                    required property string modelData
                    text: modelData
                    checked: Engine.agcMode === modelData
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: Engine.agcMode = modelData
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("AGC-T  %1").arg(Math.round(agcT.shown))
                color: Theme.textDim
                font.pixelSize: 14
                Layout.preferredWidth: chooser.labelWidth
            }
            FineSlider {
                id: agcT
                accessibleName: qsTr("AGC threshold")
                Layout.fillWidth: true
                enabled: Engine.connectionState === "connected" && Engine.agcMode !== "off"
                from: 0; to: 100; stepSize: 1
                value: Engine.agcThreshold
                onMoved: (v) => Engine.agcThreshold = Math.round(v)
            }
        }
        // Auto AGC-T (roadmap 32 and 48): the radio's own where its Early
        // Access licence has it, else the app's measurement of the knee,
        // kept for this band and mode group.
        RowLayout {
            Layout.fillWidth: true
            visible: Engine.connectionState === "connected"
            AppButton {
                objectName: "agcAuto"
                text: Engine.agcAuto.measuring ? qsTr("Stop") : qsTr("Auto")
                checked: !!Engine.agcAuto.radioOn || !!Engine.agcAuto.measuring
                warn: !!Engine.agcAuto.radioPending
                // FM has no AGC (roadmap 48).
                enabled: !Engine.agcAuto.noAgc
                focusPolicy: Qt.NoFocus
                // Measuring, the button says Stop: so must its name.
                Accessible.name: Engine.agcAuto.measuring ? qsTr("Stop, AGC-T measuring")
                                 : Engine.agcAuto.radioAvailable ? qsTr("Auto AGC-T, the radio's") : qsTr("Auto AGC-T, measure")
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                Layout.preferredHeight: Theme.touchTarget
                onClicked: Engine.agcAutoPress()
            }
            Label {
                objectName: "agcAutoNote"
                Layout.fillWidth: true
                text: Engine.agcAuto.note || ""
                color: Theme.textDim
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
        // Auto: follow the noise (roadmap 48): AGC-T kept on the noise as
        // it rises and falls, from Auto's measurement of each band and mode;
        // not with the radio's own Auto, which follows by itself.
        RowLayout {
            Layout.fillWidth: true
            visible: Engine.connectionState === "connected" && !Engine.agcAuto.radioAvailable
            AppButton {
                objectName: "agcFollow"
                text: qsTr("Follow")
                checked: !!Engine.agcAuto.follow
                enabled: !Engine.agcAuto.noAgc
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Follow the noise")
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                Layout.preferredHeight: Theme.touchTarget
                onClicked: Engine.setAgcFollow(!checked)
            }
            Label {
                objectName: "agcFollowNote"
                Layout.fillWidth: true
                text: Engine.agcAuto.follow
                      ? (Engine.agcAuto.followNote || qsTr("Follows the noise."))
                      : qsTr("Follow the noise: AGC-T moves as the noise rises and falls, from Auto's measurement.")
                color: Theme.textDim
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
        // The noise floor line (roadmap 48) by Auto and Follow, which work
        // from that noise: in View alone it went unfound (the user, build
        // 169: "pitäisi olla samassa valikossa missä rf gain, auto jne").
        RowLayout {
            Layout.fillWidth: true
            visible: Engine.connectionState === "connected"
            AppButton {
                objectName: "agcNoiseLine"
                text: qsTr("Noise line")
                checked: Engine.noiseFloorLine
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Noise floor line")
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                Layout.preferredHeight: Theme.touchTarget
                onClicked: Engine.noiseFloorLine = !Engine.noiseFloorLine
            }
            Label {
                objectName: "agcNoiseLineNote"
                Layout.fillWidth: true
                text: Engine.noiseFloorLine
                      ? qsTr("The noise floor on the display: a dashed line with its dBm.")
                      : qsTr("Show the noise floor on the display as a dashed line with its dBm (also in View).")
                color: Theme.textDim
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
        // RF gain (preamp / attenuator) of the panadapter, in the radio's steps.
        RowLayout {
            Layout.fillWidth: true
            visible: Engine.connectionState === "connected"
            Label {
                text: qsTr("RF gain  %1 dB").arg(Math.round(rfGain.shown))
                color: Theme.textDim
                font.pixelSize: 14
                Layout.preferredWidth: chooser.labelWidth
            }
            FineSlider {
                id: rfGain
                accessibleName: qsTr("RF gain")
                valueText: qsTr("%1 dB").arg(Math.round(rfGain.shown))
                Layout.fillWidth: true
                from: Engine.rfGainLow
                to: Engine.rfGainHigh
                stepSize: Engine.rfGainStep
                value: Engine.rfGain
                onMoved: (v) => Engine.rfGain = Math.round(v)
            }
        }
    }
}
