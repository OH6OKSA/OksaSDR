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
    // Roadmap 418 (Ian Gilchrist VK1HF): the filters grouped by where they
    // run: the radio, the radio with SmartSDR+, this device.
    // The SmartSDR+ ones (FlexRadio's v4.0.1 notes; measured on the user's
    // FLEX-6600M without it, 2026-12-16: anft=1 refused 50004001, lms_nr=1
    // and lms_anf=1 answered 0 and stayed off).
    readonly property var plusKeys: ["NRL", "ANFL", "ANFT", "NRS", "RNN", "NRF"]
    readonly property var deviceKeys: ["BC"].concat(clientNrKeys)
    readonly property var shownPlusKeys: Engine.dspKeys.filter(k => plusKeys.indexOf(k) >= 0)
    // The filter whose help line shows (a press and hold on it).
    property string helpKey: ""
    onClosed: helpKey = ""
    function help(key) {
        switch (key) {
        case "NR": return qsTr("the radio's noise reduction for steady hiss")
        case "NB": return qsTr("the radio's noise blanker: cuts short pulses, such as ignition or an electric fence, on this slice")
        case "ANF": return qsTr("the radio's automatic notch: takes away a steady carrier or tone")
        case "APF": return qsTr("the radio's audio peaking filter: a narrow peak at the CW pitch")
        case "NRL": return qsTr("the radio's leaky LMS noise reduction: keeps voice and CW, lowers random noise (SmartSDR+)")
        case "ANFL": return qsTr("the radio's LMS notch: follows a steady tone and takes it away (SmartSDR+)")
        case "ANFT": return qsTr("the radio's FFT notch: finds several steady tones and takes them away (SmartSDR+)")
        case "NRS": return qsTr("the radio's spectral subtraction noise reduction (SmartSDR+)")
        case "RNN": return qsTr("the radio's neural network noise reduction for voice (SmartSDR+)")
        case "NRF": return qsTr("the radio's spectral noise filter (SmartSDR+)")
        case "WNB": return qsTr("the panadapter's wideband noise blanker: cuts pulses for every slice on it")
        case "BC": return qsTr("beat cancel on this device: takes away steady carriers from voice")
        case "NR2": return qsTr("spectral noise reduction on this device (WDSP)")
        case "NR4": return qsTr("noise reduction on this device (libspecbleach); its level is the dB it takes off")
        case "RN2": return qsTr("RNNoise on this device, a neural network for speech")
        case "NNR": return qsTr("neural noise reduction on this device (WDSP)")
        case "DFNR": return qsTr("DeepFilterNet3 on this device, a neural network for speech")
        }
        return ""
    }
    // Roadmap 382: Auto (the desktop's Adaptive RX filter) on USB and LSB,
    // in the title row beside Close (the user's A on the pictures,
    // 2026-12-14); a hold opens its settings.
    readonly property bool autoShown: (Engine.mode === "USB" || Engine.mode === "LSB") && !Engine.rade
                                      && Engine.filterPresets.length > 0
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
        RealPaint {}
    }
    // Close for the DSP toggles, which keep it open (Larry Averbeck).
    contentItem: PanelContent {
        panel: chooser
        title: Engine.filterPresets.length === 0 ? qsTr("DSP")
               : Engine.rade ? qsTr("%1 filter: RADE %2 uses %3 Hz; widths centre on it").arg(Engine.mode)
                                 .arg(Engine.radeVersion).arg(Engine.radeVersion === "V2" ? "1000–2000" : "750–2250")
                             : qsTr("%1 filter").arg(Engine.mode)
        // The four columns' width less Close's: the RADE line wraps rather
        // than widening the panel.
        titleWidth: chooser.cellWidth * 4 + 12 - Theme.buttonWidth * 1.5 - Theme.spacing / 2
                    - (chooser.autoShown ? autoButton.width + Theme.spacing / 2 : 0)
        extras: AppButton {
            id: autoButton
            objectName: "filterAuto"
            visible: chooser.autoShown
            text: qsTr("Auto")
            checked: Engine.adaptiveFilter
            focusPolicy: Qt.NoFocus
            // As wide as its word, so the title keeps its one line.
            leftPadding: 10
            rightPadding: 10
            Layout.preferredWidth: implicitWidth
            Layout.preferredHeight: Theme.touchTarget
            Accessible.name: Engine.adaptiveFilter ? qsTr("Auto filter, on") : qsTr("Auto filter, off")
            Accessible.description: qsTr("Hold for its settings")
            onClicked: Engine.adaptiveFilter = !Engine.adaptiveFilter
            onPressAndHold: autoSettings.open()
        }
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
        // A group's heading, as the old DSP heading (roadmap 418).
        component GroupHeading: Label {
            Accessible.role: Accessible.Heading
            color: Theme.textDim
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
        }
        // Toggles stay open: several are often set together. A grid of four
        // per group; a press and hold shows what the filter does.
        component DspButton: AppButton {
            required property string modelData
            // For the render tool's click (dsp_NR).
            objectName: "dsp_" + modelData
            text: modelData
            // Re-read on every DSP change (dspOn is a method).
            checked: Engine.dspKeys.length >= 0 && Engine.dspOn(modelData)
            // BC only works on voice; in CW and data it shows idle, as this
            // device's own noise reduction while another slice heard is in one;
            // the SmartSDR+ filters dim without the licence (416).
            enabled: modelData === "BC" ? Engine.beatCancelAvailable
                   : chooser.clientNrKeys.indexOf(modelData) >= 0 ? Engine.clientNrAvailable
                   : Engine.dspKeys.length >= 0 && Engine.dspLicensed(modelData)
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            Accessible.description: chooser.help(modelData)
            onClicked: Engine.setDsp(modelData, !checked)
            onPressAndHold: chooser.helpKey = modelData
        }
        RowLayout {
            Layout.fillWidth: true
            GroupHeading { text: qsTr("Radio") }
            Item { Layout.fillWidth: true }
            Label {
                text: qsTr("Hold a filter for what it does")
                color: Theme.textDim
                font.pixelSize: Math.round(Theme.buttonFont * 0.7)
            }
        }
        GridLayout {
            columns: 4
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: Engine.dspKeys.filter(k => chooser.plusKeys.indexOf(k) < 0 && chooser.deviceKeys.indexOf(k) < 0)
                delegate: DspButton {
                    Layout.preferredWidth: chooser.cellWidth
                }
            }
        }
        // NRL, ANFL, ANFT and the 8000 series' and the Aurora's NRS, RNN,
        // NRF: dimmed with the reason when the radio's licence is off (416).
        GroupHeading {
            visible: chooser.shownPlusKeys.length > 0
            text: Engine.dspKeys.length >= 0 && Engine.dspLicensed("NRS") ? qsTr("Radio, SmartSDR+")
                                                                          : qsTr("Radio, SmartSDR+: not licensed on this radio")
        }
        GridLayout {
            visible: chooser.shownPlusKeys.length > 0
            columns: 4
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: chooser.shownPlusKeys
                delegate: DspButton {
                    Layout.preferredWidth: chooser.cellWidth
                }
            }
        }
        GroupHeading { text: qsTr("This device") }
        // This device's own: one row while each button keeps three quarters
        // of a cell (the five agreed on the picture, 2026-12-13, and BC),
        // else the grid of four.
        GridLayout {
            id: deviceGrid
            readonly property var keys: Engine.dspKeys.filter(k => chooser.deviceKeys.indexOf(k) >= 0)
            readonly property real rowWidth: chooser.cellWidth * 4 + 12
            readonly property bool oneRow: (rowWidth - (keys.length - 1) * 4) / Math.max(1, keys.length) >= chooser.cellWidth * 0.75
            readonly property real buttonWidth: oneRow ? (rowWidth - (keys.length - 1) * 4) / Math.max(1, keys.length) : chooser.cellWidth
            // The words as large as the narrower buttons hold "DFNR" whole.
            readonly property int fontPx: Math.min(Theme.buttonFont, Math.floor((buttonWidth - 8) / 2.7))
            columns: oneRow ? Math.max(1, keys.length) : 4
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: deviceGrid.keys
                delegate: DspButton {
                    Layout.preferredWidth: deviceGrid.buttonWidth
                    font.pixelSize: deviceGrid.fontPx
                }
            }
        }
        // What the held filter does (roadmap 418), until another is held or
        // the window closes.
        Label {
            visible: chooser.helpKey !== ""
            text: chooser.helpKey + ": " + chooser.help(chooser.helpKey)
            color: Theme.text
            wrapMode: Text.WordWrap
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
            Layout.preferredWidth: chooser.cellWidth * 4 + 12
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
    // Auto's settings (a hold on Auto): the desktop's bounds and behaviour,
    // the same choices; kept for the next session.
    Popup {
        id: autoSettings
        objectName: "filterAutoSettings"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        dim: false
        padding: Theme.spacing
        width: Math.min(440, Theme.windowWidth - 2 * Theme.spacing)
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        component Choice: RowLayout {
            id: ch
            property string key
            property string title
            property var values: []
            property var labels: []
            Layout.fillWidth: true
            spacing: 4
            Label {
                text: ch.title
                color: Theme.textDim
                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                wrapMode: Text.Wrap
                Layout.preferredWidth: chooser.cellWidth * 1.3
            }
            Repeater {
                model: ch.values.length
                delegate: AppButton {
                    required property int index
                    objectName: "filterAuto_" + ch.key + "_" + ch.values[index]
                    text: ch.labels[index]
                    Accessible.name: qsTr("%1: %2").arg(ch.title).arg(text)
                    checked: (Engine.adaptiveFilterSettings[ch.key] ?? -1) === ch.values[index]
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: Theme.touchTarget
                    leftPadding: 2
                    rightPadding: 2
                    onClicked: Engine.setAdaptiveFilterSetting(ch.key, ch.values[index])
                }
            }
        }
        contentItem: PanelContent {
            title: qsTr("Auto filter")
            panel: autoSettings
            Label {
                Layout.fillWidth: true
                text: qsTr("Fits the receive filter to the station you listen to, as wide as its signal and no wider, within these bounds. The width you chose is used when no fit is sure; picking a width by hand turns Auto off.")
                color: Theme.textDim
                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                wrapMode: Text.Wrap
            }
            Choice { key: "minLowCut"; title: qsTr("Lowest low cut"); values: [0, 50, 100, 200]; labels: ["0", "50", "100", "200"] }
            Choice { key: "maxHighCut"; title: qsTr("Highest high cut"); values: [3000, 3500, 4000, 6000]; labels: ["3k", "3.5k", "4k", "6k"] }
            Choice { key: "minSnr"; title: qsTr("Fits signals"); values: [0, 1, 2]; labels: [qsTr("Weak"), qsTr("Normal"), qsTr("Strong")] }
            Choice { key: "response"; title: qsTr("Response"); values: [0, 1, 2]; labels: [qsTr("Fast"), qsTr("Normal"), qsTr("Slow")] }
            Choice { key: "splatter"; title: qsTr("Splatter"); values: [0, 1, 2]; labels: [qsTr("Tight"), qsTr("Normal"), qsTr("Wide")] }
        }
    }
}
