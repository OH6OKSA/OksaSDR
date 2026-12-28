import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 411 (Ian Gilchrist VK1HF: "Blue to Red ideally"; the user, 2026-12-15:
// "värit käyttäjä räätälöitävissä"): the colours of the CW text's letters
// waiting in the radio's keyer and those it has keyed, the operator's own.
// One row in Setup › Phone/CW; a tap on a colour opens the palette.
ColumnLayout {
    id: cc
    spacing: Theme.spacing / 2
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("CW text colours")
            color: Theme.text
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Repeater {
            model: [{ k: "queued", n: qsTr("Waiting") }, { k: "sent", n: qsTr("Sent") }]
            delegate: AppButton {
                id: swatch
                required property var modelData
                readonly property string shown: modelData.k === "sent" ? Engine.cwxSentColour : Engine.cwxQueuedColour
                objectName: "cwxColour_" + modelData.k
                text: modelData.n
                Accessible.name: qsTr("%1 letters' colour: %2").arg(modelData.n).arg(shown)
                Layout.preferredWidth: Math.max(72, implicitWidth)
                Layout.preferredHeight: 34
                contentItem: Text {
                    text: swatch.text
                    font: swatch.font
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: "#101010"
                }
                background: Rectangle { radius: 4; color: swatch.shown; border.color: Theme.textDim; border.width: 1 }
                focusPolicy: Qt.NoFocus
                onClicked: palettePopup.openFor(modelData.k, modelData.n)
            }
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("The CW text's letters waiting in the radio's keyer, and those it has keyed (Send and Live).")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    Popup {
        id: palettePopup
        property string key: ""
        property string name: ""
        function openFor(k, n) { key = k; name = n; open() }
        function choose(c) {
            if (key === "sent") Engine.cwxSentColour = c
            else Engine.cwxQueuedColour = c
            close()
        }
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2
            Label { text: palettePopup.name; color: Theme.text; font.pixelSize: Theme.px(15); font.bold: true }
            GridLayout {
                columns: 4
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: ["#ff6666", "#ff0063", "#ff99c2", "#ff9933", "#ffbf00", "#ffe499", "#ffff00", "#66ff66",
                            "#2e9d6a", "#00ffff", "#99ffff", "#4d9fff", "#b9a6ff", "#ff00ff", "#ffaaff", "#c0c4ca"]
                    delegate: AppButton {
                        required property string modelData
                        objectName: "cwxSwatch_" + modelData.slice(1)
                        Accessible.name: modelData
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 40
                        background: Rectangle { radius: 4; color: modelData; border.color: Theme.textDim; border.width: 1 }
                        focusPolicy: Qt.NoFocus
                        onClicked: palettePopup.choose(modelData)
                    }
                }
            }
            AppButton {
                text: qsTr("Default")
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus
                onClicked: palettePopup.choose(palettePopup.key === "sent" ? "#ff6666" : "#4d9fff")
            }
        }
    }
}
