import QtQuick
import QtQuick.Controls
import AetherMobile

// The frequency for an own layout's block (roadmap 113): its type as large
// as the block lets it, a tap opens frequency entry. The mode and the step
// are blocks of their own (ModeBlock, StepSizeBlock), to put where the
// hand is.
Item {
    id: fb

    property var formatMhz
    signal tapped()

    TextMetrics {
        id: digits
        font.pixelSize: 100
        font.family: "monospace"
        text: "00.000.000"
    }
    // Classic's type and line height (268): a block the size Classic gives
    // the frequency shows it as Classic does, and scales from there.
    property real refFont: 0
    property real refHeight: 0
    // The line about 1.28 times the type.
    function fontFor(w, h) {
        if (refFont > 0 && refHeight > 0) {
            const tenDigits = digits.advanceWidth / 100 * refFont
            const sc = Math.min((w + 1) / tenDigits, (h + 1) / refHeight)
            // Within 4 % of Classic's size: Classic's type exactly (a rounded
            // half pixel made it a size larger).
            return Math.min(120, refFont * (Math.abs(sc - 1) < 0.04 ? 1 : sc))
        }
        return Math.min(h * 0.78, 120, (w - 8) / (digits.advanceWidth / 100))
    }
    function fits(w, h) { return fontFor(w, h) >= 22 }
    readonly property real fs: Math.max(14, fontFor(width, height))

    // A radio's display in the real look (roadmap 566): the window over the
    // digits, which stay for a tap and a screen reader.
    readonly property bool window: Theme.rim || Theme.lcd || Theme.warm
    Loader {
        anchors.fill: parent
        anchors.margins: -2
        active: fb.window
        source: "RealFrequency.qml"
        readonly property Item of: fb
    }
    Label {
        objectName: "blockFrequency"
        opacity: fb.window ? 0 : 1
        anchors.left: parent.left
        anchors.leftMargin: fb.refFont > 0 ? 0 : 4
        anchors.verticalCenter: parent.verticalCenter
        text: fb.formatMhz ? fb.formatMhz(Engine.frequencyMhz) : ""
        color: Theme.text
        font.pixelSize: Math.round(fb.fs)
        font.family: "monospace"
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Frequency %1 kHz").arg((Engine.frequencyMhz * 1000).toFixed(3))
        Accessible.description: qsTr("Opens frequency entry")
        Accessible.onPressAction: fb.tapped()
        TapHandler { onTapped: fb.tapped() }
    }
}
