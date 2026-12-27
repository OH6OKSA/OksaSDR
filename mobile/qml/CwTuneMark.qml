import QtQuick
import QtQuick.Controls
import AetherMobile

// The CW tuning indicator (roadmap 238; Setup › App, off by default): seven
// boxes from 40 Hz below the signal to 40 Hz above it, the middle one on the
// CW pitch, and the offset under them. Green within 20 Hz, orange further
// out (or the operator's own colours); empty boxes while no steady signal is
// heard. A look only: it never tunes.
Item {
    id: mark
    // The place's own condition (the calls pad may hold it).
    property bool place: true
    property real unit: 11
    property real textPx: 12
    // Over the display: a plate under it, so that it reads on any trace.
    property bool plate: false
    // The offset at the boxes' right instead of under them: a low row.
    property bool oneLine: false
    readonly property var now: Engine.cwTuneNow
    readonly property bool wanted: !!now.shown
    readonly property bool signal: !!now.signal
    readonly property int hz: now.hz || 0
    readonly property int box: Math.max(-3, Math.min(3, Math.round(hz / 13.4)))
    readonly property bool good: signal && Math.abs(hz) <= 20
    readonly property color tone: good ? (Engine.uiColours.cwTuned || Theme.good)
                                       : (Engine.uiColours.cwOff || Theme.warning)
    readonly property string said: signal ? (hz > 0 ? "+" : hz < 0 ? "−" : "") + Math.abs(hz) + " Hz" : "– Hz"
    visible: wanted && place
    implicitWidth: 7 * unit + 6 * 2 + (oneLine ? unit / 2 + offsetWidth.advanceWidth : 0)
    implicitHeight: oneLine ? Math.max(unit, label.implicitHeight) : unit + 2 + label.implicitHeight
    // The widest offset, so that the row does not move with the reading.
    TextMetrics { id: offsetWidth; font: label.font; text: "+150 Hz" }
    Accessible.role: Accessible.Indicator
    Accessible.name: signal ? good ? qsTr("CW signal tuned, %1").arg(said) : qsTr("CW signal off by %1").arg(said)
                            : qsTr("No CW signal")
    Rectangle {
        visible: mark.plate
        anchors.fill: parent
        anchors.margins: -5
        radius: 6
        color: Qt.alpha(Theme.surface, 0.88)
    }
    Row {
        id: boxes
        x: mark.oneLine ? 0 : (mark.width - width) / 2
        y: mark.oneLine ? (mark.height - height) / 2 : 0
        spacing: 2
        Repeater {
            model: 7
            Rectangle {
                required property int index
                readonly property bool lit: mark.signal && mark.box + 3 === index
                objectName: "cwTuneBox" + index
                width: mark.unit
                height: mark.unit
                radius: 2
                color: lit ? mark.tone : "transparent"
                border.width: 1
                border.color: lit ? mark.tone : index === 3 ? Theme.text : Qt.alpha(Theme.textDim, 0.7)
            }
        }
    }
    Label {
        id: label
        objectName: "cwTuneHz"
        x: mark.oneLine ? boxes.width + mark.unit / 2 : boxes.x + (boxes.width - width) / 2
        y: mark.oneLine ? (mark.height - height) / 2 : boxes.height + 2
        text: mark.said
        color: mark.signal ? mark.tone : Theme.textDim
        font.pixelSize: mark.textPx
        Accessible.ignored: true
    }
}
