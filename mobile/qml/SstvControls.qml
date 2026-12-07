import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 327: SSTV on the Digi tab (Mode › SSTV), after RTTY and PSK: the
// picture as it comes (or one from the gallery), its mode, line and the
// tuning error, the mode to take (Auto or one), the pictures kept, and the
// pictures to send from eight slots, as the voice keyer's.
ColumnLayout {
    id: sstvView
    spacing: Theme.spacing / 2
    readonly property var s: Engine.sstv
    // A kept picture shown instead of the live one ("" the live one).
    property string viewing: ""
    property string viewingFile: ""

    // What is happening, and Decode on / off (the Digi tab's own switch).
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "sstvStatus"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: !Engine.rttyDecoderEnabled ? qsTr("Decoding is off.")
                  : !sstvView.s.active ? qsTr("SSTV is received in USB, LSB, DIGU, DIGL or FM, with FT8 / FT4 and RADE off.")
                  : sstvView.s.receiving
                  ? qsTr("%1 · line %2 / %3 · %4 Hz%5").arg(sstvView.s.modeName).arg(sstvView.s.line || 0).arg(sstvView.s.lines || 0)
                        .arg((sstvView.s.offsetHz > 0 ? "+" : "") + (sstvView.s.offsetHz || 0))
                        .arg(sstvView.s.vis ? "" : qsTr(" · joined late"))
                  : qsTr("Listening for SSTV (%1).").arg(sstvView.s.lock ? sstvView.s.lock : qsTr("any mode"))
            color: sstvView.s.receiving ? Theme.accent : Theme.textDim
            font.pixelSize: Theme.smallFont
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "sstvModeLock"
            text: sstvView.s.lock ? sstvView.s.lock : qsTr("Auto")
            Accessible.name: qsTr("%1: %2").arg(qsTr("SSTV mode")).arg(text)
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 10
            rightPadding: 10
            onClicked: lockChooser.open()
        }
        AppButton {
            objectName: "sstvDecode"
            text: Engine.rttyDecoderEnabled ? qsTr("Decode on") : qsTr("Decode off")
            checked: Engine.rttyDecoderEnabled
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.rttyDecoderEnabled = !Engine.rttyDecoderEnabled
        }
    }

    // The picture: the one coming in, or a kept one; its own shape, the
    // panel's width.
    Rectangle {
        id: frame
        objectName: "sstvPicture"
        Layout.fillWidth: true
        readonly property real aspect: (sstvView.s.height || 256) / (sstvView.s.width || 320)
        Layout.preferredHeight: Math.round(width * aspect)
        color: "black"
        radius: 2
        Image {
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            cache: false
            smooth: true
            source: sstvView.viewing.length > 0 ? sstvView.viewing : "image://sstv/live/" + (sstvView.s.version || 0)
        }
        // The line being drawn.
        Rectangle {
            visible: sstvView.viewing.length === 0 && !!sstvView.s.receiving && (sstvView.s.lines || 0) > 0
            x: 0
            width: parent.width
            height: 2
            y: Math.min(parent.height - 2, parent.height * (sstvView.s.line || 0) / Math.max(1, sstvView.s.lines || 1))
            color: Theme.accent
        }
        Label {
            visible: sstvView.viewing.length === 0 && !sstvView.s.receiving && !sstvView.s.lastFile
            anchors.centerIn: parent
            text: qsTr("No picture yet")
            color: Theme.textDim
        }
    }
    // A kept picture: share, delete, or back to the live one; else Stop
    // ends the picture coming in where it is.
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: sstvView.viewing.length > 0 ? sstvView.viewingInfo : qsTr("Kept: %1").arg(Engine.sstvGallery.length)
            color: Theme.textDim
            font.pixelSize: Theme.smallFont
            elide: Text.ElideRight
        }
        AppButton {
            visible: sstvView.viewing.length === 0 && !!sstvView.s.receiving
            objectName: "sstvStop"
            text: qsTr("Stop")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.sstvStop()
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvShare"
            text: qsTr("Share")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.shareSstvPicture(sstvView.viewingFile)
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvDelete"
            text: qsTr("Delete")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: {
                if (Engine.deleteSstvPicture(sstvView.viewingFile)) {
                    sstvView.viewing = ""
                    sstvView.viewingFile = ""
                }
            }
        }
        AppButton {
            visible: sstvView.viewing.length > 0
            objectName: "sstvLive"
            text: qsTr("Live")
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: {
                sstvView.viewing = ""
                sstvView.viewingFile = ""
            }
        }
    }
    property string viewingInfo: ""
    // The pictures kept, newest first: a tap shows one above.
    ListView {
        id: gallery
        objectName: "sstvGallery"
        visible: Engine.sstvGallery.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: 60
        orientation: ListView.Horizontal
        spacing: 4
        clip: true
        model: Engine.sstvGallery
        delegate: Rectangle {
            required property var modelData
            width: Math.round(height * 4 / 3)
            height: gallery.height
            color: "black"
            border.width: sstvView.viewingFile === modelData.file ? 2 : 0
            border.color: Theme.accent
            Image {
                anchors.fill: parent
                anchors.margins: 2
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.height: 120
                source: modelData.url
            }
            TapHandler {
                onTapped: {
                    sstvView.viewing = modelData.url
                    sstvView.viewingFile = modelData.file
                    sstvView.viewingInfo = "%1 · %2 · %3 MHz%4".arg(modelData.mode).arg(modelData.utc).arg(modelData.mhz)
                                           .arg(modelData.partial ? qsTr(" · partial") : "")
                }
            }
        }
    }

    // Sending (step 2 of 327): eight pictures in slots, as the voice keyer's
    // (a press sends, hold to load or name), the mode and the text put on
    // the picture.
    Label {
        Layout.topMargin: Theme.spacing / 2
        text: qsTr("Send")
        color: Theme.textDim
        font.pixelSize: Theme.smallFont
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 4
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: 8
            delegate: AppButton {
                required property int index
                objectName: "sstvSlot" + (index + 1)
                text: "F" + (index + 1)
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: Theme.touchTarget
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            objectName: "sstvTxMode"
            text: qsTr("Martin M1")
            Accessible.name: qsTr("%1: %2").arg(qsTr("Send in")).arg(text)
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
        }
        TextField {
            objectName: "sstvTxText"
            Accessible.name: qsTr("Text on the picture")
            Layout.fillWidth: true
            placeholderText: qsTr("Text on the picture, e.g. {CALL}")
            font.pixelSize: Theme.px(15)
        }
    }

    ChooserPopup {
        id: lockChooser
        objectName: "sstvLockChooser"
        title: qsTr("SSTV mode")
        options: [qsTr("Auto")].concat(Engine.sstvModes.map(m => m.id))
        current: sstvView.s.lock ? sstvView.s.lock : qsTr("Auto")
        onPicked: (name) => Engine.setSstvLock(name === qsTr("Auto") ? "" : name)
    }
}
