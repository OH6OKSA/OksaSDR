import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Receive filter and DSP, as on SmartSDR/AetherSDR: the mode's eight
// widths (the active one checked; picking one closes), the radio's DSP
// toggles plus the app's beat cancel (stay open: several are often set
// together), and a level slider for each DSP that is on.
Popup {
    id: chooser
    objectName: "filterChooser"
    modal: true
    dim: false
    readonly property real cellWidth: Math.max(Theme.buttonWidth * 0.8, 60)
    // This device's own noise reduction (381), on a row of its own.
    readonly property var clientNrKeys: ["NR2", "NR4", "RN2", "NNR", "DFNR"]
    function label(hz) {
        if (hz >= 1000) {
            return (hz / 1000).toFixed(1).replace(/\.0$/, "") + "k"
        }
        return String(hz)
    }
    margins: Theme.spacing
    // Above the window's unsafe bottom (Android's navigation bar or a
    // OnePlus taskbar; the home indicator), as the pages keep: a tall
    // panel scrolls instead of going under it.
    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    background: Rectangle {
        color: Theme.surface
        border.color: Theme.surfaceRaised
        radius: Theme.radius
    }
    // Close for the DSP toggles, which keep it open (Larry Averbeck).
    contentItem: PanelContent {
        panel: chooser
        title: Engine.filterPresets.length === 0 ? qsTr("DSP")
               : Engine.rade ? qsTr("%1 filter: RADE uses 750–2250 Hz; widths centre on it").arg(Engine.mode)
                             : qsTr("%1 filter").arg(Engine.mode)
        // The four columns' width less Close's: the RADE line wraps rather
        // than widening the panel.
        titleWidth: chooser.cellWidth * 4 + 12 - Theme.buttonWidth * 1.5 - Theme.spacing / 2
        rowSpacing: Theme.spacing / 2
        GridLayout {
            columns: Math.min(4, Math.max(1, Engine.filterPresets.length))
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: Engine.filterPresets
                delegate: AppButton {
                    required property int modelData
                    text: chooser.label(modelData)
                    checked: Engine.activeFilterPreset === modelData
                    focusPolicy: Qt.NoFocus
                    Layout.preferredWidth: chooser.cellWidth
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: {
                        Engine.setFilterWidth(modelData)
                        chooser.close()
                    }
                }
            }
        }
        Label {
            text: qsTr("DSP")
            Accessible.role: Accessible.Heading
            color: Theme.textDim
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
        }
        // Toggles stay open: several are often set together. The radio's
        // DSP in a grid of four; this device's own noise reduction (381:
        // NR2 / NR4 / RN2 / NNR, DFNR where built) as one row under it,
        // the buttons sharing the grid's width (five on the same row levels
        // as the four agreed on the picture, 2026-12-13).
        component DspButton: AppButton {
            required property string modelData
            // For the render tool's click (dsp_NR).
            objectName: "dsp_" + modelData
            text: modelData
            // Re-read on every DSP change (dspOn is a method).
            checked: Engine.dspKeys.length >= 0 && Engine.dspOn(modelData)
            // BC only works on voice; in CW and data it shows idle, as this
            // device's own noise reduction while another slice heard is in one.
            enabled: modelData === "BC" ? Engine.beatCancelAvailable
                   : chooser.clientNrKeys.indexOf(modelData) >= 0 ? Engine.clientNrAvailable
                   : true
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.setDsp(modelData, !checked)
        }
        GridLayout {
            columns: 4
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: Engine.dspKeys.filter(k => chooser.clientNrKeys.indexOf(k) < 0)
                delegate: DspButton {
                    Layout.preferredWidth: chooser.cellWidth
                }
            }
        }
        RowLayout {
            id: clientNrRow
            readonly property var keys: Engine.dspKeys.filter(k => chooser.clientNrKeys.indexOf(k) >= 0)
            readonly property real buttonWidth: (chooser.cellWidth * 4 + 12 - (keys.length - 1) * 4) / Math.max(1, keys.length)
            // The row's words as large as the narrower buttons hold "DFNR"
            // whole (a 13" iPad's button font elided it to "DF…").
            readonly property int fontPx: Math.min(Theme.buttonFont, Math.floor((buttonWidth - 8) / 2.7))
            visible: keys.length > 0
            spacing: 4
            Repeater {
                model: clientNrRow.keys
                delegate: DspButton {
                    Layout.preferredWidth: clientNrRow.buttonWidth
                    font.pixelSize: clientNrRow.fontPx
                }
            }
        }
        // Levels of the DSP that is on (the desktop's DSP popups): a slider
        // each, sent when released.
        Repeater {
            model: Engine.dspKeys.filter(k => Engine.dspOn(k) && Engine.dspHasLevel(k))
            delegate: RowLayout {
                id: levelRow
                required property string modelData
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                Label {
                    text: levelRow.modelData
                    color: Theme.text
                    font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                    Layout.preferredWidth: chooser.cellWidth * 0.7
                }
                // Sent once the finger lifts (the radio's DSP level), each
                // − / + step on its own.
                FineSlider {
                    id: levelSlider
                    accessibleName: qsTr("%1 level").arg(levelRow.modelData)
                    Layout.fillWidth: true
                    Layout.minimumWidth: chooser.cellWidth * 3
                    // NRS stops at 50 on firmware 4.3.16 and later.
                    from: 0; to: Engine.dspKeys.length >= 0 ? Engine.dspLevelMaximum(levelRow.modelData) : 100
                    stepSize: 1
                    liveDrag: false
                    value: Engine.dspKeys.length >= 0 ? Engine.dspLevel(levelRow.modelData) : 0
                    onMoved: (v) => Engine.setDspLevel(levelRow.modelData, Math.round(v))
                }
                Label {
                    // NR4 reduces in dB, RN2 leaves a % of the original
                    // under it (this device's own, 381).
                    text: Math.round(levelSlider.shown)
                          + (["NR4", "DFNR"].indexOf(levelRow.modelData) >= 0 ? " dB" : levelRow.modelData === "RN2" ? " %" : "")
                    color: Theme.textDim
                    font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: Math.max(chooser.cellWidth * 0.5, implicitWidth)
                }
            }
        }
    }
}
