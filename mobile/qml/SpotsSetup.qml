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
    // What the last import of pota.app's Hunted Parks read (roadmap 305).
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
        LongField {
            id: dxHost
            Accessible.name: qsTr("DX cluster server")
            Layout.fillWidth: true
            placeholderText: qsTr("Cluster server")
            text: Engine.dxCluster.host || ""
            font.pixelSize: Theme.px(14)
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
            onEditingFinished: if (text !== Engine.dxCluster.host) Engine.setDxCluster("host", text)
        }
        AppTextField {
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
        AppTextField {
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
            Accessible.name: qsTr("Forget pota.app's Hunted Parks")
            visible: Engine.huntedParksStatus.indexOf("pota.app") >= 0
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: { Engine.forgetHunterLog(); spotsSetup.huntedImportResult = "" }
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
    // ---- What the spots' colours tell (roadmap 555, issue 33): their
    // source, or what this station's log needs ----
    Label { text: qsTr("Colours on the display"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Spot colours"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Repeater {
            model: [{ log: false, label: qsTr("By source") }, { log: true, label: qsTr("By my log") }]
            delegate: AppButton {
                required property var modelData
                objectName: "spotColours_" + (modelData.log ? "log" : "source")
                Accessible.name: qsTr("%1: %2").arg(qsTr("Spot colours")).arg(text)
                text: modelData.label
                checked: !!Engine.spotDxcc.on === modelData.log
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setSpotDxccOn(modelData.log)
            }
        }
    }
    Label {
        objectName: "spotDxccWait"
        Layout.fillWidth: true
        visible: text.length > 0
        text: Engine.spotDxcc.wait || ""
        color: Theme.text
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    // Each row with a sample of the tag, drawn as on the display in the
    // user's colours (issue 39), so that the marks need no guessing.
    component SampleRow: RowLayout {
        id: sampleRow
        property string label: ""
        property var spots: []
        spacing: Theme.spacing
        Layout.fillWidth: true
        // One width for all: that of the park rows' two samples.
        Item {
            Layout.preferredWidth: 90
            Layout.preferredHeight: 34
            Row {
                // The ring and the dot reach a little over the tag's corner,
                // and the page cuts at its edge.
                x: 2
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                Repeater {
                    model: sampleRow.spots
                    delegate: SpotTag { required property var modelData; spot: modelData; solid: true; pointer: false; height: 20 }
                }
            }
        }
        Label { text: sampleRow.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
    }
    component ColourButton: AppButton {
        property string key: ""
        property string label: ""
        readonly property string shown: Engine.spotDxcc[key] || ""
        objectName: "spotDxccColour_" + key
        Layout.preferredWidth: 72
        Layout.preferredHeight: 34
        text: ""
        Accessible.name: qsTr("%1 colour: %2").arg(label).arg(shown)
        background: Rectangle { radius: 4; color: shown; border.color: Theme.textDim; border.width: 1 }
        focusPolicy: Qt.NoFocus
        onClicked: needPalette.openFor(key, label)
    }
    ColumnLayout {
        id: sampleRows
        readonly property var c: Engine.spotDxcc
        // A park's spot in its program's colour; more: what it has besides.
        function park(program, more) {
            return Object.assign({ call: program, plainColor: program === "POTA" ? c.pota : c.wwff }, more)
        }
        function parks(more) { return [park("POTA", more), park("WWFF", more)] }
        visible: !!Engine.spotDxcc.on
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: [{ k: "dxcc", n: qsTr("New DXCC"), spot: { need: 2, needColor: sampleRows.c.dxcc } },
                    { k: "dxccBand", n: qsTr("New DXCC on this band"), spot: { need: 1, needColor: sampleRows.c.dxccBand } },
                    { k: "dxccMode", n: qsTr("New DXCC on this band and mode"), spot: { need: 3, needColor: sampleRows.c.dxccMode } },
                    { k: "other", n: qsTr("Other spots"), spot: { plainColor: sampleRows.c.other } }]
            delegate: RowLayout {
                id: needRow
                required property var modelData
                Layout.fillWidth: true
                SampleRow { label: needRow.modelData.n; spots: [Object.assign({ call: "CALL" }, needRow.modelData.spot)] }
                ColourButton { key: needRow.modelData.k; label: needRow.modelData.n }
            }
        }
        // The ring and the dot share one colour, so one button as high as both.
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                id: markRows
                Layout.fillWidth: true
                spacing: sampleRows.spacing
                Repeater {
                    model: [{ n: qsTr("Worked on this band"), mark: 1 }, { n: qsTr("Confirmed on this band"), mark: 2 }]
                    delegate: SampleRow {
                        required property var modelData
                        label: modelData.n
                        spots: [{ call: "CALL", plainColor: sampleRows.c.other, faint: true, mark: modelData.mark, markColor: sampleRows.c.worked }]
                    }
                }
            }
            ColourButton { key: "worked"; label: qsTr("Worked and confirmed"); Layout.preferredHeight: markRows.implicitHeight }
        }
        Repeater {
            model: [{ k: "pota", n: qsTr("POTA spots") }, { k: "wwff", n: qsTr("WWFF spots") }]
            delegate: RowLayout {
                id: parkRow
                required property var modelData
                Layout.fillWidth: true
                Label { text: parkRow.modelData.n; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
                ColourButton { key: parkRow.modelData.k; label: parkRow.modelData.n }
            }
        }
        SampleRow { label: qsTr("Park not hunted yet"); spots: sampleRows.parks({ newPark: true }) }
        SampleRow { label: qsTr("Park hunted"); spots: sampleRows.parks({}) }
        SampleRow {
            label: qsTr("New DXCC, park not hunted yet")
            spots: [sampleRows.park("POTA", { need: 2, needColor: sampleRows.c.dxcc, newPark: true, parkOutline: true, parkColor: sampleRows.c.pota }),
                    sampleRows.park("WWFF", { need: 2, needColor: sampleRows.c.dxcc, newPark: true, parkOutline: true, parkColor: sampleRows.c.wwff })]
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Hold a spot on the display, or rest the mouse on it, to read what it is.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("By source: the colour tells where a spot came from.") + "\n"
              + qsTr("By my log: a DXCC you need is filled in a colour of its own. New DXCC in Setup › Logging decides what you need: not worked, or not confirmed. The mode is CW, phone or digital. A ring marks a station you have worked on this band, a dot one confirmed, in any mode. POTA and WWFF spots have their own colours. Another spot keeps its source's colour when the app cannot tell its DXCC.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // The chooser of Setup › FTx's decode colours, with four blues more for
    // the fills (not for Other spots and the parks, whose colour is text on the
    // dark tag too, nor for the small marks: there they are hardly seen).
    Popup {
        id: needPalette
        property string key: ""
        property string name: ""
        function openFor(k, n) { key = k; name = n; open() }
        function choose(c) { Engine.setSpotDxccColour(key, c); close() }
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2
            Label { text: needPalette.name; color: Theme.text; font.pixelSize: Theme.px(15); font.bold: true; Layout.maximumWidth: 4 * 52 + 3 * 6; wrapMode: Text.Wrap }
            GridLayout {
                columns: 4
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: (needPalette.key.startsWith("dxcc") ? ["#030f6d", "#0000fe", "#1e5bd6", "#005f9e"] : []).concat([
                            "#ff6666", "#ff0063", "#ff99c2", "#ff9933", "#ffbf00", "#ffe499", "#ffff00", "#66ff66",
                            "#2e9d6a", "#00ffff", "#99ffff", "#4d9fff", "#b9a6ff", "#ff00ff", "#ffaaff", "#c0c4ca"])
                    delegate: AppButton {
                        required property string modelData
                        objectName: "spotDxccSwatch_" + modelData.slice(1)
                        Accessible.name: modelData
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 40
                        background: Rectangle { radius: 4; color: modelData; border.color: Theme.textDim; border.width: 1 }
                        focusPolicy: Qt.NoFocus
                        onClicked: needPalette.choose(modelData)
                    }
                }
            }
            AppButton { objectName: "spotDxccColourDefault"; text: qsTr("Default"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: needPalette.choose("") }
        }
    }
    // ---- The LoTW mark (issue 50): only here is ARRL's list fetched ----
    ColumnLayout {
        id: lotwRows
        readonly property var l: Engine.spotLotw
        visible: !!Engine.spotDxcc.on
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        spacing: Theme.spacing / 2
        Label { text: qsTr("LoTW mark"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        RowLayout {
            Layout.fillWidth: true
            Repeater {
                model: [{ on: false, label: qsTr("Off") }, { on: true, label: qsTr("Needed DXCC") }]
                delegate: AppButton {
                    required property var modelData
                    objectName: "spotLotwMark_" + (modelData.on ? "needed" : "off")
                    Accessible.name: qsTr("%1: %2").arg(qsTr("LoTW mark")).arg(text)
                    text: modelData.label
                    checked: !!lotwRows.l.on === modelData.on
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.setSpotLotwOn(modelData.on)
                }
            }
        }
        ColumnLayout {
            visible: !!lotwRows.l.on
            Layout.fillWidth: true
            spacing: Theme.spacing / 2
            // The words over the buttons: beside them a phone has no room.
            Label { text: qsTr("No upload for"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.WordWrap }
            RowLayout {
                Layout.fillWidth: true
                Layout.maximumWidth: 480
                Repeater {
                    model: [{ days: 90, label: qsTr("90 days") }, { days: 180, label: qsTr("180 days") },
                            { days: 365, label: qsTr("1 year") }, { days: 730, label: qsTr("2 years") }]
                    delegate: AppButton {
                        required property var modelData
                        objectName: "spotLotwDays_" + modelData.days
                        Accessible.name: qsTr("%1: %2").arg(qsTr("No upload for")).arg(text)
                        text: modelData.label
                        fitText: true
                        checked: lotwRows.l.days === modelData.days
                        focusPolicy: Qt.NoFocus
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        onClicked: Engine.setSpotLotwDays(modelData.days)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                SampleRow {
                    label: qsTr("No recent LoTW upload")
                    spots: [{ call: "CALL", need: 2, needColor: sampleRows.c.dxcc, lotwMark: true, lotwColor: sampleRows.c.lotw }]
                }
                ColourButton { key: "lotw"; label: qsTr("No recent LoTW upload") }
            }
            Label {
                objectName: "spotLotwStatus"
                Layout.fillWidth: true
                visible: text.length > 0
                text: lotwRows.l.status || ""
                color: Theme.text
                font.pixelSize: Theme.px(13)
                wrapMode: Text.WordWrap
            }
            AppButton {
                objectName: "spotLotwUpdate"
                text: qsTr("Update now")
                enabled: !!lotwRows.l.canUpdate
                focusPolicy: Qt.NoFocus
                onClicked: Engine.spotLotwUpdateNow()
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("A mark in the top right corner of a needed DXCC spot shows that the station has no recent LoTW upload.\nWhile this is on, the app downloads ARRL's list about once a week (about 2.3 MB, also over mobile data).")
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
        }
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
              // Roadmap 472: the credit PSK Reporter's live feed asks for.
              + " " + qsTr("Data from PSK Reporter by Philip Gladstone; live spots from mqtt.pskreporter.info by Tom Fanning M0LTE.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // 2D waterfall or the 3D stacked trace.

    // The alerts are in Setup › Alert since build 275 (roadmap 563).
    AppButton {
        objectName: "openAlertSetup"
        text: qsTr("Spot alerts: Setup › Alert")
        focusPolicy: Qt.NoFocus
        Layout.topMargin: Theme.spacing
        Layout.preferredWidth: implicitContentWidth + 24
        onClicked: Engine.openSetup(14)
    }

    // Roadmap 252 (Sebastian Schumann DG5CST): a tap on a CW, RTTY or PSK
    // spot tunes and sets the call worked; Answer (the default, as since
    // build 224) also sends the answer. Roadmap 330 (Kent Winrich K9EZ):
    // FT8 / FT4 spots follow the same choice.
    Label { text: qsTr("A tap on a spot"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Every mode"); color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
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
        text: qsTr("Tune: the tap tunes to the station and makes its call the one worked ({HIS}, the Log tab's Call). Answer: once on the station it also sends your answer: CW memory M2, in RTTY and PSK the Answer macro. In FT8 and FT4 Answer calls the station (when its signal is heard), and Tune leaves its CQ row for you to tap. The transmit lock (SB) keeps it to Tune. A spot of your own call is only tuned to: the tap sends nothing, and the call worked stays.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
}
