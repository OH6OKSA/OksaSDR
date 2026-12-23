import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Roadmap 468 (Ian Gilchrist VK1HF): JS8 on the Digi tab. JS8Call's Normal
// mode (15 s periods on UTC, 8-FSK at 6.25 Hz over ~50 Hz), through
// JS8Call-improved's modem: the band's JS8 frequencies, the calls heard (a
// tap sends to that call), the band activity (each station's frames in one
// row by its audio frequency; a tap on a row with a call sends to it), where
// it transmits and to whom, and the text with Send, HB and CQ.
ColumnLayout {
    id: js8
    spacing: Theme.spacing / 2
    property bool inPanel: false

    Flow {
        objectName: "js8Bands"
        visible: !js8.inPanel
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Engine.textFrequencies("JS8", Engine.bandPlan)
            delegate: AppButton {
                required property var modelData
                objectName: "js8Band_" + modelData.band
                text: modelData.band
                Accessible.name: qsTr("JS8 on %1, %2 MHz").arg(modelData.band).arg(modelData.mhz.toFixed(3))
                checked: Math.abs(Engine.frequencyMhz - modelData.mhz) < 0.0005 && Engine.textModeActive
                width: Math.max(56, Theme.buttonWidth * 0.8)
                height: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.textTune(modelData.mhz)
            }
        }
    }
    Label {
        objectName: "js8Status"
        Layout.fillWidth: true
        text: Engine.textTransmitting ? qsTr("Transmitting JS8 at %1 Hz…").arg(Engine.js8TxHz)
              : Engine.js8Waiting ? qsTr("JS8: sending from the next period (%1 Hz)…").arg(Engine.js8TxHz)
              : Engine.textModeActive ? qsTr("JS8 Normal: listening in DIGU, 15 s periods; sends at %1 Hz.").arg(Engine.js8TxHz)
              : qsTr("JS8 runs in DIGU: tap a band above.")
        color: Engine.textTransmitting ? Theme.transmit : Engine.textModeActive ? Theme.accent : Theme.textDim
        font.pixelSize: Theme.smallFont
        wrapMode: Text.WordWrap
    }
    // The calls heard, newest first: a tap sends to that call.
    Flow {
        objectName: "js8Heard"
        Layout.fillWidth: true
        spacing: 4
        visible: Engine.js8Heard.length > 0
        Repeater {
            model: Engine.js8Heard.slice(0, 12)
            delegate: AppButton {
                required property var modelData
                text: modelData.call + "  " + (modelData.snr >= 0 ? "+" : "") + modelData.snr
                Accessible.name: qsTr("Send to %1, heard %2 dB, %3 min ago").arg(modelData.call).arg(modelData.snr).arg(modelData.age)
                checked: Engine.js8To === modelData.call
                height: Theme.touchTarget * 0.8
                font.pixelSize: Theme.px(13)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.js8To = modelData.call
            }
        }
    }
    // The band activity: time, audio Hz, SNR, the text so far.
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(Theme.touchTarget * 4, Math.min(Theme.windowHeight * 0.32, js8List.contentHeight + 8))
        color: Theme.surface
        radius: Theme.radius
        ListView {
            id: js8List
            objectName: "js8Activity"
            anchors.fill: parent
            anchors.margins: 4
            clip: true
            model: Engine.js8Lines
            onCountChanged: positionViewAtEnd()
            delegate: Text {
                required property var modelData
                width: js8List.width
                wrapMode: Text.Wrap
                font.family: "monospace"
                font.pixelSize: Theme.px(13)
                color: modelData.tx ? Theme.transmit : modelData.text.indexOf(Engine.digi.myCall + " ") >= 0 ? Theme.warning : Theme.text
                text: "%1 %2 %3  %4%5".arg(modelData.utc).arg(String(modelData.freq).padStart(4, " "))
                                      .arg(modelData.tx ? " TX" : ((modelData.snr >= 0 ? "+" : "") + modelData.snr).padStart(3, " "))
                                      .arg(modelData.text).arg(modelData.open ? " …" : "")
                TapHandler {
                    onTapped: if (modelData.from && !modelData.tx) Engine.js8To = modelData.from
                }
            }
            Label {
                anchors.centerIn: parent
                visible: js8List.count === 0
                text: qsTr("JS8 heard here: each station's text in one row.")
                color: Theme.textDim
                font.pixelSize: Theme.smallFont
            }
        }
    }
    // To whom (a call or everyone) and where it transmits.
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Label { text: qsTr("To"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
        AppButton {
            objectName: "js8ToAll"
            text: "@ALLCALL"
            checked: Engine.js8To === "@ALLCALL"
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.js8To = "@ALLCALL"
        }
        Label {
            objectName: "js8ToCall"
            visible: Engine.js8To !== "@ALLCALL"
            text: Engine.js8To
            color: Theme.warning
            font.pixelSize: Theme.px(16)
            font.bold: true
        }
        Item { Layout.fillWidth: true }
        Label { text: qsTr("TX Hz"); color: Theme.textDim; font.pixelSize: Theme.smallFont }
        AppButton { text: "−"; focusPolicy: Qt.NoFocus; Layout.preferredWidth: Theme.touchTarget; Layout.preferredHeight: Theme.touchTarget; onClicked: Engine.js8TxHz = Engine.js8TxHz - 50 }
        Label { objectName: "js8TxHz"; text: Engine.js8TxHz; color: Theme.text; font.pixelSize: Theme.px(15); horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: Theme.px(44) }
        AppButton { text: "+"; focusPolicy: Qt.NoFocus; Layout.preferredWidth: Theme.touchTarget; Layout.preferredHeight: Theme.touchTarget; onClicked: Engine.js8TxHz = Engine.js8TxHz + 50 }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        TextField {
            id: js8Text
            objectName: "js8Text"
            Accessible.name: qsTr("JS8 text to send")
            Layout.fillWidth: true
            placeholderText: Engine.js8To === "@ALLCALL" ? qsTr("Text to everyone") : qsTr("Text to %1").arg(Engine.js8To)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            font.pixelSize: Theme.px(16)
            EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
            onAccepted: js8Send.clicked()
            Keys.onEscapePressed: Engine.stopTextTx()
        }
        AppButton {
            id: js8Send
            objectName: "js8Send"
            text: qsTr("Send")
            enabled: Engine.textModeActive && js8Text.text.trim().length > 0 && !Engine.textTransmitting && !Engine.js8Waiting
            focusPolicy: Qt.NoFocus
            Layout.preferredHeight: Theme.touchTarget
            onClicked: if (Engine.sendText(js8Text.text)) js8Text.text = ""
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        AppButton {
            objectName: "js8Cq"
            text: qsTr("CQ")
            Accessible.name: qsTr("JS8 CQ to everyone")
            enabled: Engine.textModeActive && !Engine.textTransmitting && !Engine.js8Waiting
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.js8Cq()
        }
        AppButton {
            objectName: "js8Hb"
            text: qsTr("HB")
            Accessible.name: qsTr("JS8 heartbeat")
            enabled: Engine.textModeActive && !Engine.textTransmitting && !Engine.js8Waiting
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.js8Heartbeat()
        }
        AppButton {
            objectName: "js8Stop"
            text: qsTr("Stop")
            enabled: Engine.textTransmitting || Engine.js8Waiting
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.stopTextTx()
        }
        AppButton {
            objectName: "js8Clear"
            text: qsTr("Clear")
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.touchTarget
            onClicked: Engine.js8ClearActivity()
        }
    }
}
