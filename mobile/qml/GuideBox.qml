import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// What the parts of something mean, in one box: each row shows the part as it
// looks on the page (its colour, sign or word) and says beside it what it
// does (roadmap 589, the user 2026-12-28: "joku pop-up-laatikko ... joka
// selvittää, että mitä nuo eri värit ja asetukset tekevät").
// rows: [{ m: the sign or word on the mark, c: its colour ("" a plain
// button's), t: what it means }] or [{ h: a heading }].
Popup {
    id: guide
    property string title: ""
    property var rows: []
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    dim: false
    padding: Theme.spacing
    width: Math.min(Theme.px(420), Theme.windowWidth - 2 * Theme.spacing)
    height: Math.min(implicitHeight, Theme.windowHeight - 2 * Theme.spacing - 40)
    background: Rectangle { color: Theme.surface; border.color: Theme.accent; border.width: 1; radius: Theme.radius; RealPaint {} }
    contentItem: PanelContent {
        title: guide.title
        panel: guide
        Repeater {
            model: guide.rows
            RowLayout {
                id: row
                required property var modelData
                Layout.fillWidth: true
                Layout.topMargin: modelData.h ? 4 : 0
                spacing: 10
                Label {
                    visible: !!row.modelData.h
                    Layout.fillWidth: true
                    text: row.modelData.h || ""
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    Accessible.role: Accessible.Heading
                }
                Rectangle {
                    visible: !row.modelData.h
                    Layout.preferredWidth: Theme.px(92)
                    Layout.preferredHeight: Theme.px(30)
                    Layout.alignment: Qt.AlignTop
                    radius: Theme.radius
                    color: row.modelData.c ? Qt.alpha(row.modelData.c, 0.3) : row.modelData.none ? "transparent" : Theme.buttonFace
                    border.width: row.modelData.c || row.modelData.none ? 1 : 0
                    border.color: row.modelData.c || Qt.alpha(Theme.textDim, 0.5)
                    Text {
                        anchors.fill: parent
                        anchors.margins: 4
                        text: row.modelData.m || ""
                        color: Theme.text
                        font.pixelSize: Theme.px(14)
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 9
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Label {
                    visible: !row.modelData.h
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    text: row.modelData.t || ""
                    color: Theme.text
                    font.pixelSize: Theme.px(14)
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
