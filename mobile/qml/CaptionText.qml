import QtQuick
import AetherMobile
import "TranslationColours.js" as TranslationColours

// The lines of the live translation (roadmap 585), the newest at the bottom:
// finished sentences, under them the words of the one still being spoken, and
// a note when there is something to tell. As many rows as asked, whole ones:
// what is older goes over the upper edge. Where there is room for one row only
// (the smallest phone on its side), it has the end of the latest sentence.
Item {
    id: ct
    readonly property var t: Engine.translation
    // The most rows of text, a wrapped sentence being several.
    property int rows: 3
    property real px: 16
    readonly property bool oneRow: rows < 2
    readonly property real rowHeight: Math.round(px * 1.25)
    readonly property real smallRow: Math.round(px * 1.06)
    // The height of the rows shown.
    readonly property real wanted: {
        column.implicitHeight   // asked again when a line comes, wraps or goes
        const all = noteText.visible ? [noteText] : []
        for (let i = lines.count - 1; i >= 0; --i) {
            const l = lines.itemAt(i)
            if (!l) continue
            all.push(l.englishText)
            if (l.originalText.visible) all.push(l.originalText)
        }
        let left = rows
        let h = 0
        for (const x of all) {
            if (left <= 0) break
            const n = Math.min(left, x.lineCount)
            h += n * x.lineHeight
            left -= n
        }
        return h
    }
    // What a screen reader says: the latest line, or the note.
    readonly property string latest: {
        const l = t ? t.lines : []
        return t && t.note.length > 0 ? t.note : l.length > 0 ? l[l.length - 1].english : ""
    }
    clip: true

    component Row: Text {
        width: column.width
        wrapMode: ct.oneRow ? Text.NoWrap : Text.Wrap
        elide: ct.oneRow ? Text.ElideLeft : Text.ElideNone
        textFormat: Text.PlainText
        lineHeightMode: Text.FixedHeight
        lineHeight: ct.rowHeight
        font.pixelSize: ct.px
    }
    Column {
        id: column
        width: ct.width
        anchors.bottom: parent.bottom
        Repeater {
            id: lines
            model: ct.t ? ct.t.lines.length : 0
            delegate: Column {
                id: one
                required property int index
                readonly property var line: ct.t.lines[index] || ({ original: "", english: "", done: true })
                readonly property alias englishText: english
                readonly property alias originalText: original
                Row {
                    id: original
                    visible: ct.t.originals && one.line.original.length > 0
                    text: one.line.original
                    font.pixelSize: Math.round(ct.px * 0.84)
                    lineHeight: ct.smallRow
                    color: TranslationColours.of(Engine.uiColours, "captionOriginal")
                }
                Row {
                    id: english
                    text: one.line.english
                    font.italic: !one.line.done
                    color: TranslationColours.of(Engine.uiColours, one.line.done ? "captionEnglish" : "captionNow")
                }
            }
        }
        Row {
            id: noteText
            visible: text.length > 0
            text: ct.t ? ct.t.note : ""
            elide: ct.oneRow ? Text.ElideRight : Text.ElideNone
            color: Theme.dark.textDim
        }
    }
}
