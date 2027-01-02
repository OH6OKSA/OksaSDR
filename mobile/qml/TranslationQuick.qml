import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Controls › Audio › Live translation (roadmap 585): the quick switch.
ColumnLayout {
    readonly property var t: Engine.translation
    Layout.fillWidth: true
    Label { text: qsTr("Live translation"); color: Theme.textDim }
    TranslationLanguages {}
    Label {
        Layout.fillWidth: true
        text: parent.t.mine.length > 0
              ? qsTr("English text of the received speech, over the waterfall. More languages, sizes and the looks: Setup › Audio.")
              : qsTr("English text of the received speech, over the waterfall. No language is on this device yet.")
        color: Theme.textDim
        font.pixelSize: 12
        wrapMode: Text.Wrap
    }
}
