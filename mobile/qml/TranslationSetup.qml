import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile
import "TranslationColours.js" as TranslationColours

// Setup › Audio › Live translation (roadmap 585): on and off, how the text
// looks, and the languages with their sizes, downloaded only when asked.
ColumnLayout {
    id: ts
    readonly property var t: Engine.translation
    spacing: Theme.spacing / 2
    Layout.fillWidth: true
    // The languages' order stays as it was when the page opened: a row that
    // moved under the finger at a tap on Download would get the next tap.
    property var codes: t.order()
    onVisibleChanged: if (visible) codes = t.order()

    component Head: Label {
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
        Layout.topMargin: Theme.spacing / 2
    }
    component Note: Label {
        Layout.fillWidth: true
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // A label and its few values as buttons.
    component Pick: RowLayout {
        id: pick
        property string label
        property var options: []
        property var current
        signal chosen(var value)
        Layout.fillWidth: true
        spacing: 6
        Label { text: pick.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        Repeater {
            model: pick.options
            delegate: AppButton {
                required property var modelData
                objectName: pick.objectName + "_" + modelData.value
                text: modelData.label
                Accessible.name: qsTr("%1: %2").arg(pick.label).arg(text)
                checked: pick.current === modelData.value
                focusPolicy: Qt.NoFocus
                Layout.preferredWidth: 64
                onClicked: pick.chosen(modelData.value)
            }
        }
    }

    Head { text: qsTr("Live translation") }
    Note {
        text: qsTr("Writes what a station says in another language as English text over the waterfall. It works on this device, nothing is sent anywhere. For receiving only. Clear signals come out best; what is too unsure is left out.")
    }
    TranslationLanguages { inSetup: true }
    // Only in a trial build; the file is not in the others.
    Loader {
        active: ts.t.trial
        visible: active
        source: active ? "TranslationTrial.qml" : ""
        Layout.fillWidth: true
    }
    Pick {
        objectName: "translateOriginals"
        label: qsTr("Show the original words too")
        options: [{ label: qsTr("Off"), value: false }, { label: qsTr("On"), value: true }]
        current: ts.t.originals
        onChosen: (v) => ts.t.originals = v
    }
    Pick {
        objectName: "translateGrowing"
        label: qsTr("Show words while they are spoken")
        options: [{ label: qsTr("Off"), value: false }, { label: qsTr("On"), value: true }]
        current: ts.t.growing
        onChosen: (v) => ts.t.growing = v
    }
    Pick {
        objectName: "translateLines"
        label: qsTr("Lines")
        options: [{ label: "2", value: 2 }, { label: "3", value: 3 }, { label: "5", value: 5 }]
        current: ts.t.rows
        onChosen: (v) => ts.t.rows = v
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Label { text: qsTr("Text colours"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        Repeater {
            model: [{ k: "captionEnglish", n: qsTr("English") }, { k: "captionNow", n: qsTr("Spoken now") }, { k: "captionOriginal", n: qsTr("Original") }]
            delegate: AppButton {
                id: tint
                required property var modelData
                readonly property string shown: TranslationColours.of(Engine.uiColours, modelData.k)
                objectName: "colour_" + modelData.k
                text: modelData.n
                Accessible.name: qsTr("%1 colour: %2").arg(modelData.n).arg(shown)
                Accessible.description: qsTr("Opens the colours")
                Layout.preferredWidth: Math.max(72, name.implicitWidth + 12)
                focusPolicy: Qt.NoFocus
                onClicked: chooser.openFor(modelData.k, modelData.n)
                contentItem: Item {
                    Text {
                        id: name
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: Math.round((parent.height - height - 13) / 2)
                        text: tint.text
                        font.pixelSize: Theme.px(12)
                        color: Theme.buttonText
                    }
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: name.y + name.height + 3
                        width: 28
                        height: 10
                        radius: 3
                        color: tint.shown
                        border.color: Theme.textDim
                        border.width: Theme.light ? 1 : 0
                    }
                }
            }
        }
    }
    ColourPalette { id: chooser }

    Head { text: qsTr("Languages") }
    Note { text: qsTr("The size is what the download takes. One or two languages are enough for most.") }
    Repeater {
        model: ts.codes
        delegate: RowLayout {
            id: one
            required property string modelData
            readonly property var i: (ts.t.revision, ts.t.info(modelData))
            function mb(bytes) { return Math.max(1, Math.round(bytes / 1e6)) }
            Layout.fillWidth: true
            spacing: Theme.spacing
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Label { text: one.i.name; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; elide: Text.ElideRight }
                Label {
                    objectName: "translateState_" + one.modelData
                    Layout.fillWidth: true
                    text: one.i.busy ? qsTr("Downloading, %1 of %2 MB").arg(Math.round(one.i.progress * one.i.total / 1e6)).arg(one.mb(one.i.total))
                          : one.i.error.length > 0 ? one.i.error
                          : one.i.have ? qsTr("On this device, %1 MB").arg(one.mb(one.i.used))
                          : one.i.shares.length > 0 ? qsTr("%1 MB (shares a part with %2)").arg(one.mb(one.i.missing)).arg(one.i.shares)
                          : qsTr("%1 MB").arg(one.mb(one.i.missing))
                    color: one.i.error.length > 0 && !one.i.busy ? Theme.warning : Theme.textDim
                    font.pixelSize: Theme.px(13)
                    wrapMode: Text.Wrap
                }
                Rectangle {
                    visible: one.i.busy
                    Layout.fillWidth: true
                    implicitHeight: 3
                    radius: 1.5
                    color: Theme.surfaceRaised
                    Rectangle { width: parent.width * one.i.progress; height: 3; radius: 1.5; color: Theme.accent }
                }
            }
            AppButton {
                objectName: (one.i.busy ? "translateCancel_" : one.i.have ? "translateRemove_" : "translateDownload_") + one.modelData
                text: one.i.busy ? qsTr("Cancel") : one.i.have ? qsTr("Remove") : qsTr("Download")
                Accessible.name: qsTr("%1: %2").arg(one.i.name).arg(text)
                focusPolicy: Qt.NoFocus
                Layout.preferredWidth: Math.max(96, implicitContentWidth + 20)
                onClicked: one.i.busy ? ts.t.cancel(one.modelData) : one.i.have ? ts.t.remove(one.modelData) : ts.t.download(one.modelData)
            }
        }
    }
    Note { text: qsTr("Made with open models: TinyASR (Apache 2.0) and Silero VAD (MIT) hear the speech, Mozilla's Firefox translation models (MPL 2.0) translate it. All of them run on this device.") }
}
