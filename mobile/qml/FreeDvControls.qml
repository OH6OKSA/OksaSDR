import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// FreeDV in the app: RADE digital voice (the slice in DIGU / DIGL, decoded
// speech to the speaker, PTT through the RADE encoder), FreeDV Reporter
// (qso.freedv.org) reporting this station, and the stations it lists; a tap
// on one tunes there, as the desktop's FreeDV Reporter window.
ColumnLayout {
    id: fdv
    spacing: Theme.spacing / 2

    // The list is fetched only while a FreeDV tab shows; the drawer's and
    // the pinned panel's report apart, each once.
    property bool reportedShown: false
    function reportShown(shown) {
        if (shown !== reportedShown) {
            reportedShown = shown
            Engine.freedvViewer(shown)
        }
    }
    onVisibleChanged: reportShown(visible)
    Component.onCompleted: reportShown(visible)
    Component.onDestruction: reportShown(false)

    // ---- RADE digital voice ----
    Label {
        text: qsTr("RADE digital voice")
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
    }
    Label {
        visible: !Engine.radeAvailable
        Layout.fillWidth: true
        text: qsTr("RADE is not in this build.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        visible: Engine.radeAvailable
        Layout.fillWidth: true
        AppButton {
            objectName: "radeButton"
            text: qsTr("RADE")
            checked: Engine.rade
            enabled: Engine.connectionState === "connected"
            Layout.preferredWidth: 80
            focusPolicy: Qt.NoFocus
            onClicked: Engine.rade = !Engine.rade
        }
        // Roadmap 251 (Wolfgang DJ3CW, Scott W5SLS): RADE's version in its
        // own button, a tap for the other: V2 (FreeDV 3.0) or V1 (FreeDV
        // 2.4 and other apps); they do not hear each other.
        AppButton {
            objectName: "radeVersion"
            text: Engine.radeVersion
            Accessible.name: qsTr("RADE version: %1").arg(Engine.radeVersion)
            Layout.preferredWidth: implicitWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.radeVersion = Engine.radeVersion === "V2" ? "V1" : "V2"
        }
        Label {
            Layout.fillWidth: true
            text: {
                const r = Engine.radeStatus
                if (!r.active)
                    return Engine.radeVersion === "V2"
                        ? qsTr("RADE V2 (FreeDV 3.0): PTT as usual, DIGU on all bands. Tap for V1 (FreeDV 2.4).")
                        : qsTr("RADE V1 (FreeDV 2.4, other apps): PTT as usual, DIGU / DIGL by band. Tap for V2.")
                let line = r.synced ? qsTr("Synced, SNR %1 dB").arg(r.snr) : qsTr("Listening for RADE %1…").arg(r.version)
                // V2 hears only +/-31 Hz off: which way to tune.
                if (!r.synced && r.mistune > 0)
                    line = qsTr("RADE V2 heard above: tune up ▲")
                else if (!r.synced && r.mistune < 0)
                    line = qsTr("RADE V2 heard below: tune down ▼")
                if (r.callsign)
                    line += " · " + qsTr("last: %1").arg(r.callsign)
                return line
            }
            color: Engine.radeStatus.synced ? Theme.good : Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
        }
    }

    // ---- FreeDV Reporter: this station on qso.freedv.org (off by default) ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        Label {
            text: qsTr("Report to FreeDV Reporter")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "freedvReporterOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to FreeDV Reporter")).arg(text)
            text: qsTr("Off")
            checked: !Engine.freedvReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.freedvReporter = false
        }
        AppButton {
            objectName: "freedvReporterOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to FreeDV Reporter")).arg(text)
            text: qsTr("On")
            checked: Engine.freedvReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.freedvReporter = true
        }
    }
    Label {
        objectName: "freedvStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: Engine.freedvStatus
        color: Engine.freedvLive ? Theme.good : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    TextField {
        Accessible.name: qsTr("FreeDV Reporter message")
        objectName: "freedvMessage"
        visible: Engine.freedvReporter
        Layout.fillWidth: true
        placeholderText: qsTr("Message shown there (optional)")
        text: Engine.freedvMessage
        maximumLength: 80
        font.pixelSize: Theme.px(14)
        onEditingFinished: Engine.freedvMessage = text
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("While RADE is on, your callsign, grid, frequency, when you transmit and the stations you hear (callsign and SNR) go to qso.freedv.org, as FreeDV does.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Stations on FreeDV Reporter: transmitting now first, then the
    // most recently on the air ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        spacing: 4
        Label {
            text: qsTr("Stations (%1)").arg(Engine.freedvStations.length)
            Accessible.role: Accessible.Heading
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
        }
        AppButton {
            Accessible.name: qsTr("%1: %2").arg(qsTr("Stations")).arg(text)
            text: qsTr("This band")
            checked: !Engine.freedvAllBands
            focusPolicy: Qt.NoFocus
            onClicked: Engine.freedvAllBands = false
        }
        AppButton {
            Accessible.name: qsTr("%1: %2").arg(qsTr("Stations")).arg(text)
            text: qsTr("All bands")
            checked: Engine.freedvAllBands
            focusPolicy: Qt.NoFocus
            onClicked: Engine.freedvAllBands = true
        }
    }
    Label {
        visible: Engine.freedvStations.length === 0
        Layout.fillWidth: true
        text: Engine.freedvAllBands ? qsTr("No stations on FreeDV Reporter right now.")
                                    : qsTr("No stations on this band right now; All bands shows the rest.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Repeater {
        model: Engine.freedvStations
        delegate: Rectangle {
            id: station
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: rows.implicitHeight + 12
            radius: Theme.radius
            // Transmitting now in red; this station outlined.
            color: modelData.tx ? Qt.alpha(Theme.transmit, 0.25) : Qt.alpha(Theme.text, 0.06)
            border.color: modelData.you ? Theme.accent : "transparent"
            border.width: modelData.you ? 1 : 0
            // One button for VoiceOver and TalkBack (a TapHandler gives the
            // row no role or action): the row's lines in one name, with
            // "transmitting" for what only the red says, and a double tap
            // tuning as a tap does.
            Accessible.role: Accessible.Button
            Accessible.name: [modelData.callsign + (modelData.you ? qsTr(", you") : ""),
                              qsTr("%1 MHz").arg(modelData.mhz.toFixed(3)),
                              modelData.tx ? qsTr("transmitting")
                                  : modelData.txAgoMin !== undefined
                                    ? (modelData.txAgoMin < 1 ? qsTr("TX just now") : qsTr("TX %1 min ago").arg(modelData.txAgoMin))
                                  : (modelData.rxOnly ? qsTr("receive only") : ""),
                              modelData.grid || "",
                              modelData.km !== undefined ? Theme.distance(modelData.km) : "",
                              modelData.mode || "",
                              modelData.heard ? qsTr("hears %1 (%2 dB)").arg(modelData.heard).arg(modelData.snr) : "",
                              modelData.message || ""]
                             .filter(s => s && s.length > 0).join(", ")
            Accessible.description: qsTr("Tunes there")
            Accessible.onPressAction: if (Engine.connectionState === "connected") Engine.freedvTune(station.modelData.mhz, station.modelData.mode || "")
            ColumnLayout {
                id: rows
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        Accessible.ignored: true
                        text: station.modelData.callsign + (station.modelData.you ? " " + qsTr("(you)") : "")
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        font.bold: true
                    }
                    Label {
                        Accessible.ignored: true
                        Layout.fillWidth: true
                        text: [station.modelData.grid,
                               station.modelData.km !== undefined ? Theme.distance(station.modelData.km) : ""]
                              .filter(s => s && s.length > 0).join(" · ")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        elide: Text.ElideRight
                    }
                    Label {
                        Accessible.ignored: true
                        text: station.modelData.mhz.toFixed(3)
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        font.family: "monospace"
                    }
                }
                Label {
                    Accessible.ignored: true
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: [station.modelData.tx ? qsTr("TX now")
                               : station.modelData.txAgoMin !== undefined
                                 ? (station.modelData.txAgoMin < 1 ? qsTr("TX just now") : qsTr("TX %1 min ago").arg(station.modelData.txAgoMin))
                               : (station.modelData.rxOnly ? qsTr("receive only") : ""),
                           station.modelData.mode || "",
                           station.modelData.heard ? qsTr("hears %1 (%2 dB)").arg(station.modelData.heard).arg(station.modelData.snr) : "",
                           station.modelData.message || ""]
                          .filter(s => s.length > 0).join(" · ")
                    color: station.modelData.tx ? Theme.transmit : Theme.textDim
                    font.pixelSize: Theme.px(12)
                    wrapMode: Text.WordWrap
                }
            }
            // A tap tunes there (RADE on for a RADE station).
            TapHandler {
                enabled: Engine.connectionState === "connected"
                onTapped: Engine.freedvTune(station.modelData.mhz, station.modelData.mode || "")
            }
        }
    }
}
