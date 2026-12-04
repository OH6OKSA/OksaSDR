import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import AetherMobile

// Setup › Spots (roadmap 131): where this device reads spots from and puts
// them on the radio, the DX cluster and the park programs, moved here from
// the View tab (the Spots tab keeps what the display shows since build
// 203). Every program on the
// radio shows the spots this device sends.
ColumnLayout {
    id: spotsSetup
    spacing: Theme.spacing / 2
    // What the last paste of pota.app's Hunter Log read (roadmap 274), or
    // the last import of its Hunted Parks (roadmap 305).
    property string hunterPasteResult: ""
    property string huntedImportResult: ""
    // Roadmap 305: Android's own picker answers here (as in LoggingSetup).
    property bool pickingHunted: false
    Connections {
        target: Engine
        function onDocumentPicked(purpose, url) {
            if (purpose !== "huntedParks" || !spotsSetup.pickingHunted) return
            spotsSetup.pickingHunted = false
            spotsSetup.huntedImportResult = Engine.importHuntedParks(url)
        }
    }
    FileDialog {
        id: huntedParksDialog
        title: qsTr("pota.app's My Hunted Parks (CSV)")
        fileMode: FileDialog.OpenFile
        nameFilters: Qt.platform.os === "android" ? []
                     : [qsTr("CSV files (*.csv *.CSV)"), qsTr("All files (*)")]
        onAccepted: spotsSetup.huntedImportResult = Engine.importHuntedParks(selectedFile)
    }
    Label { text: qsTr("DX cluster"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16) }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            objectName: "dxClusterToggle"
            readonly property string state: Engine.dxCluster.state || "off"
            text: state === "off" ? qsTr("DX cluster") : state === "connected" ? qsTr("DX cluster ✓") : qsTr("Connecting…")
            checked: state !== "off"
            enabled: Engine.connectionState === "connected"
            Layout.preferredWidth: 140
            onClicked: state === "off" ? Engine.connectDxCluster() : Engine.disconnectDxCluster()
        }
        Label {
            Layout.fillWidth: true
            text: (Engine.dxCluster.host || "") + ":" + (Engine.dxCluster.port || "")
            color: Theme.textDim
            font.pixelSize: Theme.px(13)
            elide: Text.ElideRight
        }
    }
    // Whether the cluster is on, as the logbook's and PSK Reporter's lines.
    Label {
        objectName: "dxClusterStatus"
        Layout.fillWidth: true
        visible: Engine.connectionState === "connected" || Engine.dxClusterStatusKind === "failed"
        text: Engine.dxClusterStatus
        color: Engine.dxClusterStatusKind === "ok" ? Theme.good
             : Engine.dxClusterStatusKind === "failed" ? Theme.transmit : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            id: dxHost
            Accessible.name: qsTr("DX cluster server")
            Layout.fillWidth: true
            placeholderText: qsTr("Cluster server")
            text: Engine.dxCluster.host || ""
            font.pixelSize: Theme.px(14)
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
            onEditingFinished: if (text !== Engine.dxCluster.host) Engine.setDxCluster("host", text)
        }
        TextField {
            Accessible.name: qsTr("DX cluster port")
            Layout.preferredWidth: 72
            placeholderText: qsTr("Port")
            text: Engine.dxCluster.port || ""
            font.pixelSize: Theme.px(14)
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1; top: 65535 }
            onEditingFinished: Engine.setDxCluster("port", Number(text))
        }
    }
    RowLayout {
        Layout.fillWidth: true
        TextField {
            objectName: "dxClusterCallsign"
            Accessible.name: qsTr("DX cluster callsign")
            Layout.fillWidth: true
            // Sized to what it holds, about 16 characters (roadmap 158)
            Layout.maximumWidth: Math.ceil(16 * font.pixelSize * 0.62) + leftPadding + rightPadding
            placeholderText: qsTr("Callsign (the radio's if empty)")
            text: Engine.dxCluster.callsignFromRadio ? "" : (Engine.dxCluster.callsign || "")
            font.pixelSize: Theme.px(14)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            onEditingFinished: Engine.setDxCluster("callsign", text)
        }
        AppButton {
            // "Auto connects with the radio" (the hint below).
            Accessible.name: qsTr("%1: %2").arg(qsTr("DX cluster")).arg(qsTr("Auto connect"))
            text: qsTr("Auto")
            checked: !!Engine.dxCluster.autoConnect
            leftPadding: 10
            rightPadding: 10
            onClicked: Engine.setDxCluster("autoConnect", !checked)
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Logs in as %1. Spots go to the radio, so every program on it shows them; tap one on the display to tune to it. Auto connects with the radio.")
              .arg(Engine.dxCluster.callsign || qsTr("(no callsign)"))
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // POTA and WWFF activators' spots, read every minute (roadmap 109).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Park spots"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        Repeater {
            model: ["POTA", "WWFF"]
            delegate: AppButton {
                required property string modelData
                objectName: "parkSpots" + modelData
                Accessible.name: qsTr("%1: %2").arg(qsTr("Park spots")).arg(text)
                text: modelData
                checked: modelData === "POTA" ? !!Engine.parkSpots.pota : !!Engine.parkSpots.wwff
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setParkSpots(modelData, !checked)
            }
        }
    }
    Label {
        objectName: "parkSpotsStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: Engine.parkSpots.status || ""
        color: Engine.parkSpots.ok ? Theme.textDim : Theme.transmit
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Activators from pota.app and wwff.co, read every minute, go to the radio like the cluster's spots. Tap one to tune to it; the Log tab then offers their call with their park.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // The parks hunted (roadmap 274): a park spot of one not hunted shows
    // filled on the display, and Spot alerts can call it out. Roadmap 305
    // (Tyler K0OTC, 12,470 parks; the user: the CSV in place of copy and
    // paste): pota.app's My Stats downloads My Hunted Parks as a CSV, read
    // whole here.
    Label {
        objectName: "huntedParksStatus"
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        text: Engine.huntedParksStatus
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            objectName: "huntedParksImport"
            text: qsTr("Import Hunted Parks (CSV)")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: {
                spotsSetup.pickingHunted = Engine.pickDocument("huntedParks")
                if (!spotsSetup.pickingHunted) huntedParksDialog.open()
            }
        }
        AppButton {
            objectName: "hunterLogForget"
            text: qsTr("Forget")
            Accessible.name: qsTr("Forget pota.app's Hunted Parks and Hunter Log")
            visible: Engine.huntedParksStatus.indexOf("pota.app") >= 0
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.forgetHunterLog(); spotsSetup.hunterPasteResult = ""; spotsSetup.huntedImportResult = "" }
        }
    }
    Label {
        objectName: "huntedImportResult"
        Layout.fillWidth: true
        visible: text.length > 0
        text: spotsSetup.huntedImportResult
        color: Theme.text
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("The parks you have hunted: those in your log and logbooks (Their park), and pota.app's: there open My Stats, download My Hunted Parks (CSV) and tap Import Hunted Parks here; import it again after a new download. A park spot of a park not among them shows filled on the display.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // Roadmap 297: park numbers for Wavelog. The CSV holds parks only;
    // Wavelog's ADIF Import › POTA needs each QSO (the call, time, band and
    // mode), which only the Hunter Log's table has, copied and pasted.
    Label {
        text: qsTr("Park numbers for Wavelog")
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
        Layout.topMargin: Theme.spacing / 2
    }
    RowLayout {
        Layout.fillWidth: true
        AppButton {
            objectName: "hunterLogPaste"
            text: qsTr("Paste Hunter Log")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: spotsSetup.hunterPasteResult = Engine.pasteHunterLog()
        }
        AppButton {
            objectName: "hunterLogShareAdif"
            visible: Engine.huntedParksStatus.indexOf("Hunter Log") >= 0
            text: qsTr("Share ADIF")
            Accessible.name: qsTr("Share the Hunter Log as ADIF for Wavelog")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.shareHunterLogAdif()
        }
    }
    Label {
        objectName: "hunterLogResult"
        Layout.fillWidth: true
        visible: text.length > 0
        text: spotsSetup.hunterPasteResult
        color: Theme.text
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("On pota.app open My Hunter Log, select the table from its first row to its last, Copy, then tap Paste Hunter Log (each page of it once). Share ADIF makes a file of it: in Wavelog's ADIF Import › POTA it adds each park to the QSO it matches there.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // ---- RBN and PSK Reporter, Heard me (roadmap 136) ----
    Label { text: qsTr("RBN and PSK Reporter"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing }
    Repeater {
        model: [{ key: "rbn", label: qsTr("RBN skimmer spots") },
                { key: "psk", label: qsTr("PSK Reporter spots") },
                { key: "heardMe", label: qsTr("Heard me") }]
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: parent.modelData.label
                color: Theme.text
                font.pixelSize: Theme.px(15)
                wrapMode: Text.WordWrap
            }
            AppButton {
                objectName: "spotFeed_" + parent.modelData.key
                Accessible.name: qsTr("%1: %2").arg(parent.modelData.label).arg(text)
                text: checked ? qsTr("On") : qsTr("Off")
                checked: !!Engine.spotFeeds[parent.modelData.key]
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setSpotFeed(parent.modelData.key, !checked)
            }
        }
    }
    Label {
        objectName: "spotFeedsStatus"
        Layout.fillWidth: true
        readonly property var f: Engine.spotFeeds
        visible: text.length > 0
        text: [f.rbn ? (f.clusterOn ? qsTr("RBN: through the DX cluster, %1 skimmer spots so far.").arg(f.rbnSpots)
                                     : qsTr("RBN: comes through the DX cluster, which is off.")) : "",
               (f.psk || f.heardMe) ? (f.pskState === "connected" ? qsTr("PSK Reporter: live, %1 reports so far.").arg(f.pskReports)
                                       : f.pskState === "off" ? qsTr("PSK Reporter: starts with the radio.")
                                       : qsTr("PSK Reporter: connecting…") + (f.pskError ? " (" + f.pskError + ")" : "")) : ""]
              .filter(t => t.length > 0).join(" ")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("RBN: the Reverse Beacon Network's CW, RTTY and PSK skimmers, through your DX cluster (DX Spider; as RBN asks), from skimmers near you (Spots › From: your country, else your continent). PSK Reporter: digital stations heard by receivers in your country, live. Heard me: who hears your CQ, by band, from both. All go to the radio like the cluster's spots.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // 2D waterfall or the 3D stacked trace.

    // ---- Alerts (roadmap 132): a call you hunt, or a DXCC you need ----
    Label { text: qsTr("Spot alerts"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing }
    readonly property var al: Engine.spotAlertSettings
    Label { text: qsTr("Watch list"); color: Theme.textDim; font.pixelSize: Theme.px(14) }
    TextField {
        objectName: "spotWatch"
        Accessible.name: qsTr("Watch list")
        Layout.fillWidth: true
        placeholderText: qsTr("Calls: VK9XY, 3Y0* (* for any)")
        text: al.watch || ""
        font.pixelSize: Theme.px(14)
        inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
        onEditingFinished: if (text !== (al.watch || "")) Engine.setSpotAlertSetting("watch", text)
    }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Needed DXCC"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Repeater {
            model: [{ key: "off", label: qsTr("Off") }, { key: "band", label: qsTr("On the band") }, { key: "any", label: qsTr("New") }]
            delegate: AppButton {
                required property var modelData
                objectName: "spotDxcc_" + modelData.key
                Accessible.name: qsTr("%1: %2").arg(qsTr("Needed DXCC")).arg(text)
                text: modelData.label
                checked: (al.dxcc || "off") === modelData.key
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setSpotAlertSetting("dxcc", modelData.key)
            }
        }
    }
    Label {
        objectName: "spotDxccHint"
        Layout.fillWidth: true
        text: qsTr("On the band: a country not yet in your log on the spot's band (all-time new ones too). New: only a country not in your log on any band. By this device's log: worked, not confirmed.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // Roadmap 274: an activator in a park not hunted yet.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("New park"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        AppButton {
            objectName: "spotAlertNewPark"
            Accessible.name: qsTr("%1: %2").arg(qsTr("New park")).arg(text)
            text: al.newPark ? qsTr("On") : qsTr("Off")
            checked: !!al.newPark
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setSpotAlertSetting("newPark", !al.newPark)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Sound"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true }
        AppButton {
            objectName: "spotAlertSound"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Sound")).arg(text)
            text: al.sound ? qsTr("On") : qsTr("Off")
            checked: !!al.sound
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setSpotAlertSetting("sound", !al.sound)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Notify while the app is in the background"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        AppButton {
            objectName: "spotAlertNotify"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Notify while the app is in the background")).arg(text)
            text: al.notify ? qsTr("On") : qsTr("Off")
            checked: !!al.notify
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setSpotAlertSetting("notify", !al.notify)
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("A spot of a call on the watch list, of a DXCC not in your log (on its band, or not at all), or with New park on of an activator in a park you have not hunted, pops up in the middle of the screen with Tune, plays the sound, and with the app in the background comes as a notification. Each call alerts once per band in 30 minutes. Only spots from where the Spots tab's From allows (anywhere, %1, %2) alert.")
              .arg(al.ownContinent || qsTr("your continent")).arg(al.ownPrefix || qsTr("your country"))
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // Roadmap 252 (Sebastian Schumann DG5CST): a tap on a CW, RTTY or PSK
    // spot tunes and sets the call worked; Answer (the default, as since
    // build 224) also sends the answer.
    Label { text: qsTr("A tap on a spot"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("CW, RTTY and PSK"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Repeater {
            model: [{ answers: false, label: qsTr("Tune") }, { answers: true, label: qsTr("Answer") }]
            delegate: AppButton {
                required property var modelData
                objectName: "spotTap_" + (modelData.answers ? "answer" : "tune")
                Accessible.name: qsTr("%1: %2").arg(qsTr("A tap on a spot")).arg(text)
                text: modelData.label
                checked: Engine.spotTapAnswers === modelData.answers
                focusPolicy: Qt.NoFocus
                onClicked: Engine.spotTapAnswers = modelData.answers
            }
        }
    }
    Label {
        objectName: "spotTapHint"
        Layout.fillWidth: true
        text: qsTr("Tune: the tap tunes to the station and makes its call the one worked ({HIS}, the Log tab's Call). Answer: once on the station it also sends your answer: CW memory M2, in RTTY and PSK the Answer macro. The transmit lock (SB) keeps it to Tune. An FT8 or FT4 spot calls the station either way.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
}
