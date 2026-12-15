import QtQuick
import QtQuick.Controls
import AetherMobile

// A voice keyer slot's or a CW memory's button (roadmap 415, Ian Gilchrist
// VK1HF: "you lose a bit of screen real-estate to say M1 etc..that would be
// better if those macros could have longer text..maybe wrap around..'cq
// 80'"; the user's yes 2026-12-15 on the decision page's pictures): a
// named slot shows its name alone, up to two lines, with its key name (F1,
// M1) small in the top left corner, as keyboard keys and MIDI still call it;
// a slot without a name keeps its one line ("F6", "F1  3.2 s").
AppButton {
    id: mb
    // F1 / M1: the slot's key name.
    property string corner: ""
    // The slot's name or the memory's text; empty: the plain line shows.
    property string name: ""
    // The one line of a slot without a name.
    property string plain: ""
    readonly property bool named: name.length > 0
    text: named ? name : plain
    Accessible.name: named ? corner + " " + name : plain

    contentItem: Item {
        implicitWidth: label.implicitWidth
        implicitHeight: label.implicitHeight
        Text {
            id: label
            anchors.fill: parent
            text: mb.named ? mb.name : mb.plain
            font: mb.font
            wrapMode: mb.named ? Text.WordWrap : Text.NoWrap
            maximumLineCount: mb.named ? 2 : 1
            lineHeight: mb.named ? 0.9 : 1.0
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: mb.checked ? mb.textOn : mb.muted ? Theme.buttonTextMuted : Theme.buttonText
            opacity: mb.enabled ? 1.0 : 0.4
            Accessible.ignored: true
        }
        // The key name in the corner, above the padding's edge.
        Text {
            visible: mb.named && mb.corner.length > 0
            x: -mb.leftPadding + 4
            y: -mb.topPadding + 2
            text: mb.corner
            font.pixelSize: Math.max(9, Math.round(mb.font.pixelSize * 0.62))
            font.bold: true
            color: mb.checked ? mb.textOn : Theme.buttonTextDim
            opacity: mb.enabled ? 1.0 : 0.4
            Accessible.ignored: true
        }
    }
}
