import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The station buttons of one radio in its editor (roadmap 413): each with
// where it goes, ✎ to change it, and one more to add. The whole address is
// seen only in the button's own dialog, as it can hold a key.
ColumnLayout {
    id: list
    property string radio
    readonly property var buttons: {
        const all = Engine.stationButtons[radio] || []
        return all.filter(b => !b.steps).concat(all.filter(b => b.steps))
    }
    function nameOf(id) {
        const b = buttons.find(x => x.id === id)
        return b ? b.name : ""
    }
    function whatItDoes(b) {
        let t = b.steps ? b.steps.map(nameOf).filter(n => n.length > 0).join(qsTr(", %1 s, ").arg(b.pause || 0)) : b.host || ""
        if (b.steps && b.wait) t += qsTr(", wait for the radio")
        return b.ask ? t + "  ·  " + qsTr("asks first") : t
    }
    spacing: 6

    Label {
        text: qsTr("Station buttons")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
    }
    Repeater {
        model: list.buttons
        delegate: RowLayout {
            id: line
            required property int index
            required property var modelData
            Layout.fillWidth: true
            spacing: Theme.spacing
            Label {
                text: line.modelData.name
                color: Theme.text
                font.pixelSize: Theme.px(16)
                elide: Text.ElideRight
                Layout.maximumWidth: list.width * 0.5
            }
            Label {
                text: list.whatItDoes(line.modelData)
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            AppButton {
                objectName: "stationEdit" + line.index
                text: "✎"
                font.pixelSize: Theme.px(18)
                Accessible.name: qsTr("Edit %1").arg(line.modelData.name)
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget * 0.8
                focusPolicy: Qt.NoFocus
                onClicked: dialog.edit(line.modelData)
            }
        }
    }
    AppButton {
        objectName: "stationAdd"
        text: qsTr("+ Add a button")
        leftPadding: 12
        rightPadding: 12
        Layout.preferredHeight: Theme.touchTarget
        focusPolicy: Qt.NoFocus
        onClicked: dialog.edit(null)
    }
    StationButtonDialog {
        id: dialog
        radio: list.radio
        others: list.buttons.filter(b => !b.steps)
    }
}
