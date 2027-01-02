import QtQuick
import QtQuick.Layouts
import AetherMobile

// Off and the languages on this device, the one in use lit: Controls › Audio
// and Setup › Audio (roadmap 585). One still being downloaded is dimmed.
Item {
    id: row
    readonly property var t: Engine.translation
    property int fontPx: Theme.buttonFont
    property bool inSetup: false
    readonly property int columns: Math.max(3, Math.floor(width / 150))
    readonly property real cell: Math.max(40, Math.floor((width - (columns - 1) * grid.spacing) / columns))
    Layout.fillWidth: true
    // The width comes from the page alone: asked for by the buttons too, the
    // page would be laid out again and again.
    implicitWidth: 150
    implicitHeight: grid.implicitHeight
    Grid {
        id: grid
        columns: row.columns
        spacing: 6
        Repeater {
            model: [{ code: "", name: qsTr("Off"), busy: false }].concat(row.t.mine)
            delegate: AppButton {
                required property var modelData
                objectName: "translate_" + (modelData.code || "off")
                width: row.cell
                text: modelData.name
                Accessible.name: qsTr("Live translation: %1").arg(modelData.name)
                checked: row.t.language === modelData.code
                enabled: !modelData.busy
                fitText: true
                font.pixelSize: row.fontPx
                focusPolicy: Qt.NoFocus
                onClicked: row.t.language = modelData.code
            }
        }
        // None on the device yet: the way to them, in the row's free room.
        AppButton {
            // In Setup the list is just below.
            visible: row.t.mine.length === 0 && !row.inSetup
            objectName: "translateGet"
            width: 2 * row.cell + grid.spacing
            text: qsTr("Choose a language…")
            fitText: true
            font.pixelSize: row.fontPx
            focusPolicy: Qt.NoFocus
            onClicked: Engine.openSetup(3)
        }
    }
}
