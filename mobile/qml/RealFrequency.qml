import QtQuick
import AetherMobile

// FrequencyBlock's window on a radio's face in the real look: the frequency
// in segments, and on the Maestro one for each slice while A and B are open.
Rectangle {
    id: rf
    readonly property var of: parent ? parent.of : null
    readonly property var pair: {
        if (Theme.face !== "maestro") return []
        const out = []
        for (const l of ["A", "B"]) for (const s of Engine.slices) if (s.letter === l) out.push(s)
        return out.length === 2 ? out : []
    }
    function mhz(f) { return of && of.formatMhz ? of.formatMhz(f) : "" }
    radius: 6
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.lcd ? "#ffb23e" : "#0a0d11" }
        GradientStop { position: 1; color: Theme.lcd ? "#f0982a" : "#12171d" }
    }
    RealLight { pic: "well"; pad: 3; edge: 36 }
    Column {
        id: two
        anchors.centerIn: parent
        visible: rf.pair.length === 2
        spacing: 2
        Repeater {
            model: rf.pair
            delegate: Row {
                id: line
                required property var modelData
                spacing: 12
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: line.modelData.letter
                    color: line.modelData.tx ? "#ff5a5a" : "#cfd8e0"
                    font.bold: true
                    font.pixelSize: Math.max(8, seg.digitH * 0.72)
                }
                SegmentText {
                    id: seg
                    height: Math.max(1, (rf.height - 10) / 2)
                    width: implicitWidth + 6
                    digitH: Math.max(4, Math.min(height * 0.76, (rf.width - 60) / 6.1))
                    text: rf.mhz(line.modelData.frequency)
                    ink: line.modelData.active ? "#9fdcff" : "#6f93a8"
                    ghost: 0.05
                }
            }
        }
    }
    SegmentText {
        visible: !two.visible
        anchors.verticalCenter: parent.verticalCenter
        x: (parent.width - width) / 2
        height: parent.height
        width: implicitWidth + 8
        digitH: Math.max(4, Math.min(parent.height * 0.66, (parent.width - 24) / 6.1))
        text: rf.mhz(Engine.frequencyMhz)
        ink: Theme.lcd ? "#1a1206" : Theme.warm ? "#ffd9a0" : "#9fdcff"
        ghost: Theme.lcd ? 0.07 : 0.05
    }
}
