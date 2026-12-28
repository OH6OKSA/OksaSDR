import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// An audio frequency typed in hertz (roadmap 464, Ian Gilchrist VK1HF):
// Olivia's centre or PSK's carrier, as the frequency entry types a
// frequency. Whole hertz between from and to; quick values; Return applies,
// Esc closes. The same frame as OffsetEditor.
Popup {
    id: editor
    // Named on its item: Accessible on a Popup itself is refused.
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => editor.title)
    objectName: "hzEditor"
    property string title: ""
    property int from: 200
    property int to: 2800
    property var quick: [1000, 1500, 2000]
    signal applied(int hz)
    function ask(heading, hz) {
        title = heading
        field.text = hz > 0 ? String(Math.round(hz)) : ""
        error.text = ""
        open()
        field.forceActiveFocus()
        field.selectAll()
    }
    function apply(text) {
        const t = String(text).trim().replace(/\s*hz$/i, "")
        if (!/^\d+$/.test(t)) {
            error.text = qsTr("Type whole hertz, e.g. 1500.")
            return
        }
        const hz = parseInt(t, 10)
        if (hz < from || hz > to) {
            error.text = qsTr("From %1 to %2 Hz.").arg(from).arg(to)
            return
        }
        applied(hz)
        close()
    }
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(400, parent ? parent.width - 24 : 360)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }
    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            Layout.fillWidth: true
            text: editor.title
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(18)
            font.bold: true
        }
        RowLayout {
            Layout.fillWidth: true
            AppTextField {
                id: field
                objectName: "hzField"
                Accessible.name: qsTr("Hertz")
                // Sized to what it holds, four digits (roadmap 158).
                Layout.preferredWidth: Math.ceil(6 * font.pixelSize * 0.62) + leftPadding + rightPadding
                placeholderText: "1500"
                font.pixelSize: Theme.px(20)
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText
                // Android: Return, as its Done hides the keyboard before Enter arrives (roadmap 142).
                EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                onAccepted: editor.apply(text)
            }
            Label { text: qsTr("Hz"); color: Theme.textDim; font.pixelSize: Theme.px(16) }
            Item { Layout.fillWidth: true }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: editor.quick
                delegate: AppButton {
                    required property int modelData
                    objectName: "hzQuick" + modelData
                    text: String(modelData)
                    Accessible.name: qsTr("%1 Hz").arg(modelData)
                    focusPolicy: Qt.NoFocus
                    width: Math.max(Theme.buttonWidth * 0.8, 56)
                    height: Theme.touchTarget
                    onClicked: editor.apply(String(modelData))
                }
            }
        }
        Label {
            id: error
            objectName: "hzError"
            visible: text.length > 0
            Layout.fillWidth: true
            color: Theme.warning
            font.pixelSize: Theme.px(13)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            AppButton { objectName: "hzCancel"; text: qsTr("Cancel"); focusPolicy: Qt.NoFocus; Layout.fillWidth: true; onClicked: editor.close() }
            AppButton {
                objectName: "hzDone"
                text: qsTr("Done")
                checked: true
                primary: true
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                onClicked: editor.apply(field.text)
            }
        }
    }
}
