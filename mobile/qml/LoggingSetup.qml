import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import AetherMobile

// Setup › Logging (roadmap 95): the logbooks and accounts each logged QSO
// goes to, set once, moved here from the Log tab, which keeps the QSO entry
// and the recent contacts (the user, 2026-11-17: "kertaluonteisia"). The
// same Engine calls and stored values as before.
ColumnLayout {
    id: loggingSetup
    spacing: Theme.spacing / 2
    // The own station as the Log tab shows it (the radio's callsign).
    property var defaults: Engine.qsoDefaults()
    onVisibleChanged: if (visible) defaults = Engine.qsoDefaults()

    // Android's picker answers every copy of this page: only the one that
    // asked takes the file.
    property string picking: ""
    function pick(purpose, dialog) {
        if (Engine.pickDocument(purpose)) {
            picking = purpose
        } else {
            dialog.open()
        }
    }
    function importFrom(url) {
        importResult.text = qsTr("Importing…")
        Engine.importAdif(url)
    }
    // Another shared ADIF file chosen: the question whether a new log starts
    // with it (roadmap 244: one file per activation), on the page shown.
    Connections {
        target: Engine
        function onSharedAdifChosen(url, name) {
            if (loggingSetup.visible) sharedNewLog.askForFile(url, name)
        }
    }
    NewLogDialog { id: sharedNewLog }
    // Android's own picker (roadmap 129: QML's FileDialog there dropped a
    // file from Google Drive, OneDrive and the like) answers here, as the
    // dialogs below do elsewhere.
    Connections {
        target: Engine
        function onDocumentPicked(purpose, url) {
            if (purpose !== loggingSetup.picking) return
            loggingSetup.picking = ""
            if (purpose === "adifImport") {
                loggingSetup.importFrom(url)
            } else if (purpose === "sharedAdif") {
                Engine.setSharedAdif(url)
            }
        }
    }

    // This device's log as a file to share, and where it is (roadmap 131:
    // moved here from the Log tab, whose Logbooks… opens this page).
    AppButton {
        visible: Engine.qsoCount > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        text: qsTr("Share the log (ADIF)")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.shareQsoLog()
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Log file: %1").arg(Engine.qsoLogLocation)
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Logs (roadmap 244): the log in use and those New log… filed
    // away, each to share or to open again ----
    Label {
        visible: Engine.qsoLogFiles.length > 0
        text: qsTr("Logs")
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
        Layout.topMargin: Theme.spacing
    }
    Label {
        objectName: "logsInUse"
        visible: Engine.qsoLogFiles.length > 0
        Layout.fillWidth: true
        text: qsTr("%1 · %n contact(s) · in use", "", Engine.qsoCount)
              .arg(Engine.qsoLogName !== "" ? Engine.qsoLogName : qsTr("This device's log"))
        color: Theme.text
        font.pixelSize: Theme.px(15)
        wrapMode: Text.Wrap
    }
    Repeater {
        model: Engine.qsoLogFiles
        delegate: RowLayout {
            required property var modelData
            required property int index
            Layout.fillWidth: true
            Label {
                objectName: "logsFiled" + index
                Layout.fillWidth: true
                text: qsTr("%1 · %n contact(s)", "", modelData.count || 0).arg(modelData.name)
                color: Theme.text
                font.pixelSize: Theme.px(15)
                wrapMode: Text.Wrap
            }
            AppButton {
                objectName: "logsShare" + index
                text: qsTr("Share")
                Accessible.name: qsTr("Share %1").arg(modelData.name)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.shareLogFile(modelData.file)
            }
            AppButton {
                objectName: "logsOpen" + index
                text: qsTr("Open")
                Accessible.name: qsTr("Open %1").arg(modelData.name)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.openLogFile(modelData.file)
            }
        }
    }
    Label {
        visible: Engine.qsoLogFiles.length > 0
        Layout.fillWidth: true
        text: qsTr("New log… on the Log tab files the log in use away here. Open makes a log the one in use again (the one in use is filed in its place); worked before counts them all, and the files are in the Logs folder beside the log file.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // Contacts from another logbook (or another device's OksaSDR log): an
    // ADIF file; contacts already in the log are skipped.
    AppButton {
        objectName: "importAdif"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        text: qsTr("Import contacts (ADIF)")
        focusPolicy: Qt.NoFocus
        // Android: its own picker, which can give a Drive file (129).
        onClicked: loggingSetup.pick("adifImport", importDialog)
    }
    Label {
        id: importResult
        Layout.fillWidth: true
        visible: text.length > 0
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    FileDialog {
        id: importDialog
        title: qsTr("Import contacts (ADIF)")
        fileMode: FileDialog.OpenFile
        // Android: no filter. Qt turns *.adi into application/octet-stream
        // for the system picker, which then greyed out an ADIF file stored
        // as text (from Drive, say) and left only this app's own log to pick
        // (Kurt DL5EAG). The import tells an ADIF file by its contents.
        nameFilters: Qt.platform.os === "android" ? []
                     : [qsTr("ADIF files (*.adi *.adif *.ADI)"), qsTr("All files (*)")]
        onAccepted: loggingSetup.importFrom(selectedFile)
    }
    Connections {
        target: Engine
        function onAdifImported(r) {
            importResult.text = r.error ? r.error
                : qsTr("Imported %1 contact(s); %2 already in the log.").arg(r.imported).arg(r.duplicates)
        }
    }

    // ---- After logging (roadmap 141, Christoph Steinert DM5HF: a run by
    // keyboard without the mouse) ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        Label {
            text: qsTr("After logging")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "logBackToCallOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("After logging")).arg(text)
            text: qsTr("Keyboard away")
            checked: !Engine.logBackToCall
            focusPolicy: Qt.NoFocus
            onClicked: Engine.logBackToCall = false
        }
        AppButton {
            objectName: "logBackToCallOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("After logging")).arg(text)
            text: qsTr("Back to the call")
            checked: Engine.logBackToCall
            focusPolicy: Qt.NoFocus
            onClicked: Engine.logBackToCall = true
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Back to the call keeps the cursor in the Log tab's call field after Log (or Return), so the next call is typed at once; Space then types there, and Esc or a tap outside the field gives Space back to PTT. Keyboard away (the default) gives it back at once.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Contest (roadmap 334 A, Sebastian Schumann DG5CST) ----
    Label { text: qsTr("Contest"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Contest mode")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "contestOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Contest mode")).arg(text)
            text: qsTr("Off")
            checked: !Engine.contestOn
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.contestOn = false
        }
        AppButton {
            objectName: "contestOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Contest mode")).arg(text)
            text: qsTr("On")
            checked: Engine.contestOn
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.contestOn = true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.contestOn
        AppTextField {
            id: contestNameField
            objectName: "contestName"
            Accessible.name: qsTr("Contest")
            Layout.fillWidth: true
            Layout.horizontalStretchFactor: 3
            Layout.preferredWidth: 3
            placeholderText: qsTr("Contest, e.g. CQ-WW-CW")
            text: Engine.contestName
            font.pixelSize: Theme.px(15)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            onEditingFinished: Engine.contestName = text
        }
        AppTextField {
            objectName: "contestExchange"
            Accessible.name: qsTr("Exchange sent")
            Layout.fillWidth: true
            Layout.horizontalStretchFactor: 2
            Layout.preferredWidth: 2
            placeholderText: qsTr("Sent: {NR} or 14")
            text: Engine.contestExchange
            font.pixelSize: Theme.px(15)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            onEditingFinished: Engine.contestExchange = text
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.contestOn
        Label {
            text: qsTr("Dupes")
            color: Theme.text
            Layout.fillWidth: true
        }
        AppButton {
            objectName: "contestDupeBand"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Dupes")).arg(text)
            text: qsTr("Per band")
            checked: !Engine.contestDupePerMode
            focusPolicy: Qt.NoFocus
            onClicked: Engine.contestDupePerMode = false
        }
        AppButton {
            objectName: "contestDupeBandMode"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Dupes")).arg(text)
            text: qsTr("Per band and mode")
            checked: Engine.contestDupePerMode
            focusPolicy: Qt.NoFocus
            onClicked: Engine.contestDupePerMode = true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.contestOn
        Label {
            text: qsTr("Report in the exchange")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "contestReportNo"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report in the exchange")).arg(text)
            text: qsTr("No")
            checked: !Engine.contestReport
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.contestReport = false
        }
        AppButton {
            objectName: "contestReportYes"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report in the exchange")).arg(text)
            text: qsTr("Yes")
            checked: Engine.contestReport
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.contestReport = true
        }
    }
    AppButton {
        objectName: "contestCabrillo"
        visible: Engine.contestOn
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        text: qsTr("Share the log in use as Cabrillo…")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.shareCabrillo("")
    }
    Label {
        Layout.fillWidth: true
        visible: Engine.contestOn
        text: qsTr("The Log tab's Sent / Rcvd row gets the exchange fields; {NR} sends the serial number, as in the CW memories and macros. Dupes count only in the log in use. Start the contest in a log of its own (New log… on the Log tab); without a report (CWT, Field Day) the RST fields go and Cabrillo leaves them out.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Station and QRZ.com ----
    Label { text: qsTr("Station"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: (loggingSetup.defaults.myCall || qsTr("(radio callsign not set)"))
            color: Theme.text
            font.pixelSize: Theme.px(15)
            Layout.preferredWidth: 120
        }
        AppTextField {
            id: gridField
            Accessible.name: qsTr("My grid")
            Layout.fillWidth: true
            // Sized to what it holds, about 8 characters (roadmap 158)
            Layout.maximumWidth: Math.ceil(8 * font.pixelSize * 0.62) + leftPadding + rightPadding
            placeholderText: qsTr("My grid, e.g. KP22")
            font.pixelSize: Theme.px(15)
            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
            text: Engine.myGrid
            onEditingFinished: Engine.myGrid = text
        }
    }
    // One row where both hints fit beside Save, else the user over the
    // password and Save (a narrow panel cut "password (saved)" short).
    GridLayout {
        id: qrzRow
        Layout.fillWidth: true
        readonly property bool oneRow: (width - qrzSave.implicitWidth - 2 * columnSpacing) / 2
                                       >= Math.max(qrzUserHint.advanceWidth, qrzPassHint.advanceWidth + 40) + 24
        columns: oneRow ? 3 : 2
        TextMetrics { id: qrzUserHint; font: qrzUserField.font; text: qrzUserField.placeholderText }
        TextMetrics { id: qrzPassHint; font: qrzPassField.font; text: qsTr("password (saved)") }
        AppTextField {
            id: qrzUserField
            Accessible.name: qsTr("QRZ.com user")
            Layout.fillWidth: true
            Layout.columnSpan: qrzRow.oneRow ? 1 : 2
            placeholderText: qsTr("QRZ.com user")
            font.pixelSize: Theme.px(15)
            text: Engine.qrzUser
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        PasswordField {
            id: qrzPassField
            Accessible.name: qsTr("QRZ.com password")
            // Qt gives a password field no name, only its placeholder: the
            // service said with it (roadmap 233, issue 17: both keys were
            // "API key (saved)").
            Accessible.description: qsTr("%1, %2").arg(qsTr("QRZ.com password")).arg(placeholderText)
            Layout.fillWidth: true
            placeholderText: Engine.qrzUser.length > 0 ? qsTr("password (saved)") : qsTr("password")
            font.pixelSize: Theme.px(15)
        }
        AppButton {
            id: qrzSave
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: {
                Engine.setQrzAccount(qrzUserField.text, qrzPassField.text)
                qrzPassField.text = ""
            }
        }
    }
    Label {
        objectName: "qrzStatus"
        Layout.fillWidth: true
        visible: Engine.qrzStatus.length > 0
        text: Engine.qrzStatus
        color: Engine.qrzStatusKind === "ok" ? Theme.good
             : Engine.qrzStatusKind === "failed" ? Theme.transmit
             : Engine.qrzStatusKind === "unreachable" ? Theme.warning : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("QRZ.com's full records (name, QTH, grid) need their XML subscription; without it the card shows the country from the prefix. The password stays in this device's secure store.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Wavelog / Cloudlog: each logged QSO to the online logbook ----
    Label { text: qsTr("Wavelog / Cloudlog"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    LongField {
        id: onlineUrlField
        Accessible.name: qsTr("Logbook address")
        objectName: "onlineLogUrl"
        Layout.fillWidth: true
        placeholderText: qsTr("Logbook address, e.g. https://log.example.com")
        font.pixelSize: Theme.px(15)
        text: Engine.onlineLog.url || ""
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        // "Paste" inside it (266).
        rightRoom: urlPaste.width
        PasteHit {
            id: urlPaste
            objectName: "onlineLogUrlPaste"
            anchors.right: parent.right
            anchors.top: parent.top
        }
    }
    // One row where the key's hint fits beside the station ID and Save, else
    // the key over them (a narrow panel cut it to "API key (sa…").
    GridLayout {
        id: onlineKeyRow
        Layout.fillWidth: true
        readonly property bool oneRow: width - onlineStationField.Layout.preferredWidth - onlineSave.implicitWidth - 2 * columnSpacing
                                       >= onlineKeyHint.advanceWidth + 40 + 24 + onlineKeyField.pasteWidth
        columns: oneRow ? 3 : 2
        TextMetrics { id: onlineKeyHint; font: onlineKeyField.font; text: qsTr("API key (read & write)") }
        PasswordField {
            id: onlineKeyField
            pasteButton: true
            objectName: "onlineLogKey"
            Accessible.name: qsTr("API key")
            // Qt gives a password field no name, only its placeholder: the
            // service said with it (roadmap 233, issue 17: both keys were
            // "API key (saved)").
            Accessible.description: qsTr("%1, %2").arg(qsTr("Wavelog / Cloudlog API key")).arg(placeholderText)
            Layout.fillWidth: true
            Layout.columnSpan: onlineKeyRow.oneRow ? 1 : 2
            placeholderText: Engine.onlineLog.hasKey ? qsTr("API key (saved)") : qsTr("API key (read & write)")
            font.pixelSize: Theme.px(15)
        }
        AppTextField {
            id: onlineStationField
            Accessible.name: qsTr("Station ID")
            // Wide enough for its number and, once the logbook has listed its
            // stations, the ▾ that picks one (roadmap 250 b).
            Layout.preferredWidth: 90 + (stationPick.visible ? stationPick.width : 0)
            Layout.fillWidth: !onlineKeyRow.oneRow
            placeholderText: qsTr("Station ID")
            font.pixelSize: Theme.px(15)
            text: Engine.onlineLog.stationId || ""
            inputMethodHints: Qt.ImhDigitsOnly
            rightPadding: stationPick.visible ? stationPick.width : leftPadding
            // ▾ inside the field: the logbook's own stations to pick from
            // (Wavelog / Cloudlog list them for the key), so the number need
            // not be looked up and typed (roadmap 250 b, Ranjith VU2OY: every
            // QSO came back 401 for a station ID that was not his).
            Item {
                id: stationPick
                objectName: "onlineLogStationPick"
                visible: (Engine.onlineLog.stations || []).length > 0
                anchors.right: parent.right
                anchors.top: parent.top
                width: Math.max(32, pickArrow.implicitWidth + 16)   // a finger's width at least
                height: parent.height
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Choose the station")
                Accessible.description: qsTr("The logbook's stations for this API key")
                Accessible.onPressAction: stationChooser.open()
                Label {
                    id: pickArrow
                    anchors.centerIn: parent
                    text: "▾"
                    color: Theme.accent
                    font.pixelSize: Math.round(onlineStationField.font.pixelSize * 1.1)
                    Accessible.ignored: true
                }
                TapHandler { onTapped: stationChooser.open() }
            }
        }
        AppButton {
            id: onlineSave
            objectName: "onlineLogSave"
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: {
                Engine.setOnlineLog(onlineUrlField.text, onlineKeyField.text, onlineStationField.text)
                onlineKeyField.text = ""
            }
        }
    }
    // The logbook's stations (roadmap 250 b): its number, its name there, the
    // call and grid it logs with; the logbook's active one said. A tap saves
    // it as the Station ID and checks it, as Save does.
    Popup {
        id: stationChooser
        objectName: "onlineLogStationChooser"
        parent: Overlay.overlay
        modal: true
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 2 * Theme.spacing : 360, 420)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2
            Label {
                text: qsTr("Station in the logbook")
                Accessible.role: Accessible.Heading
                color: Theme.textDim
                font.pixelSize: Theme.px(14)
            }
            Repeater {
                model: Engine.onlineLog.stations || []
                delegate: AppButton {
                    required property var modelData
                    objectName: "onlineLogStation" + modelData.id
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.touchTarget
                    checked: modelData.id === (Engine.onlineLog.stationId || "")
                    text: [modelData.id, modelData.name,
                           modelData.call && modelData.call !== modelData.name ? modelData.call : "",
                           modelData.grid || "",
                           modelData.active ? qsTr("active") : ""].filter(t => t && t.length > 0).join(" · ")
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        Engine.setOnlineLogStation(modelData.id)
                        stationChooser.close()
                    }
                }
            }
        }
    }
    // Roadmap 307 (Ranjith VU2OY): QSOs that wait stay on this device and go
    // by themselves (every 5 minutes, and when the network changes); Send
    // now sends them at once.
    RowLayout {
    Layout.fillWidth: true
    visible: onlineLogStatus.text.length > 0
    Label {
        id: onlineLogStatus
        objectName: "onlineLogStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: (Engine.onlineLog.status || "")
              + (Engine.onlineLog.pending > 0 && (Engine.onlineLog.status || "").indexOf("wait") < 0
                 ? "  (" + qsTr("%1 waiting").arg(Engine.onlineLog.pending) + ")" : "")
        color: Engine.onlineLog.statusKind === "ok" ? Theme.good
             : Engine.onlineLog.statusKind === "failed" ? Theme.transmit : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    AppButton {
        objectName: "onlineLogSendNow"
        visible: Engine.onlineLog.pending > 0
        text: qsTr("Send now")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.sendWaitingQsos()
    }
    }
    // The logbook read back (Wavelog): its QSOs count as worked before,
    // apart from the app's own log.
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.onlineLog.enabled === true
        Label {
            text: qsTr("Worked before from the logbook")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "onlineLogReadOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Worked before from the logbook")).arg(text)
            text: qsTr("Off")
            checked: Engine.onlineLog.read !== true
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.setOnlineLogRead(false)
        }
        AppButton {
            objectName: "onlineLogReadOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Worked before from the logbook")).arg(text)
            text: qsTr("On")
            checked: Engine.onlineLog.read === true
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.setOnlineLogRead(true)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.onlineLog.enabled === true && Engine.onlineLog.read === true
        Label {
            objectName: "onlineLogReadStatus"
            Layout.fillWidth: true
            text: Engine.onlineLog.readStatus || ""
            color: Engine.onlineLog.readStatusKind === "ok" ? Theme.good
                 : Engine.onlineLog.readStatusKind === "failed" ? Theme.transmit : Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "onlineLogReadNow"
            text: qsTr("Read now")
            enabled: Engine.onlineLog.reading !== true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.onlineLogRead()
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Every QSO you log (and FT8 / FT4 logs) also goes to your Wavelog or Cloudlog logbook. The station ID is the station location's number there (Station Locations). QSOs that cannot be sent wait and go later. Clear the address to stop. The key stays in this device's secure store.")
              + " " + qsTr("Worked before from the logbook reads your Wavelog logbook's QSOs (every station location; at each start only the new ones), so worked before, dupes, New call / DXCC and the FTx colours know them; they stay apart from this app's log. Needs Wavelog 1.8 or newer; Cloudlog cannot send its QSOs.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- QRZ.com Logbook, both ways: each logged QSO there, its QSOs read
    // back as worked before ----
    Label { text: qsTr("QRZ.com Logbook"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        PasswordField {
            id: qrzLogKeyField
            pasteButton: true
            Accessible.name: qsTr("QRZ.com Logbook API key")
            // Qt gives a password field no name, only its placeholder: the
            // service said with it (roadmap 233, issue 17: both keys were
            // "API key (saved)").
            Accessible.description: qsTr("%1, %2").arg(qsTr("QRZ.com Logbook API key")).arg(placeholderText)
            objectName: "qrzLogKey"
            Layout.fillWidth: true
            placeholderText: Engine.qrzLog.hasKey ? qsTr("API key (saved)") : qsTr("Logbook API key")
            font.pixelSize: Theme.px(15)
        }
        AppButton {
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: {
                Engine.setQrzLogKey(qrzLogKeyField.text)
                qrzLogKeyField.text = ""
            }
        }
        AppButton {
            objectName: "qrzLogRemove"
            visible: Engine.qrzLog.hasKey === true
            text: qsTr("Remove")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearQrzLog()
        }
    }
    // Roadmap 307 (Ranjith VU2OY): QSOs that wait stay on this device and go
    // by themselves (every 5 minutes, and when the network changes); Send
    // now sends them at once.
    RowLayout {
    Layout.fillWidth: true
    visible: qrzLogStatus.text.length > 0
    Label {
        id: qrzLogStatus
        objectName: "qrzLogStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: (Engine.qrzLog.status || "")
              + (Engine.qrzLog.pending > 0 && (Engine.qrzLog.status || "").indexOf("wait") < 0
                 ? "  (" + qsTr("%1 waiting").arg(Engine.qrzLog.pending) + ")" : "")
        color: Engine.qrzLog.statusKind === "ok" ? Theme.good
             : Engine.qrzLog.statusKind === "failed" ? Theme.transmit : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    AppButton {
        objectName: "qrzLogSendNow"
        visible: Engine.qrzLog.pending > 0
        text: qsTr("Send now")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.sendWaitingQsos()
    }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.qrzLog.hasKey === true
        Label {
            text: qsTr("Worked before from the logbook")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "qrzLogReadOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Worked before from the logbook")).arg(text)
            text: qsTr("Off")
            checked: Engine.qrzLog.read !== true
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.setQrzLogRead(false)
        }
        AppButton {
            objectName: "qrzLogReadOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Worked before from the logbook")).arg(text)
            text: qsTr("On")
            checked: Engine.qrzLog.read === true
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.setQrzLogRead(true)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.qrzLog.hasKey === true && Engine.qrzLog.read === true
        Label {
            objectName: "qrzLogReadStatus"
            Layout.fillWidth: true
            text: Engine.qrzLog.readStatus || ""
            color: Engine.qrzLog.readStatusKind === "ok" ? Theme.good
                 : Engine.qrzLog.readStatusKind === "failed" ? Theme.transmit : Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "qrzLogReadNow"
            text: qsTr("Read now")
            enabled: Engine.qrzLog.reading !== true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.qrzLogRead()
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("With the logbook's API key (QRZ.com › Logbook › Settings), every QSO you log also goes to your QRZ.com logbook; QSOs that cannot be sent wait and go later. Worked before from the logbook reads its QSOs back (at each start only the new ones), counted once with this app's log and Wavelog's. QRZ.com's Logbook API needs a QRZ subscription. The key stays in this device's secure store.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- LoTW confirmations (roadmap 5, Ranjith VU2OY, GitHub #23) ----
    Label { text: qsTr("LoTW confirmations"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        AppTextField {
            id: lotwUserField
            objectName: "lotwUser"
            Accessible.name: qsTr("LoTW user name")
            Layout.fillWidth: true
            placeholderText: qsTr("LoTW user name (your call)")
            font.pixelSize: Theme.px(15)
            text: Engine.lotw.user || ""
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        AppButton {
            objectName: "lotwRemove"
            visible: (Engine.lotw.user || "").length > 0
            text: qsTr("Remove")
            Accessible.name: qsTr("Remove the LoTW account")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearLotw()
        }
    }
    RowLayout {
        Layout.fillWidth: true
        PasswordField {
            id: lotwPasswordField
            objectName: "lotwPassword"
            Accessible.name: qsTr("LoTW password")
            Accessible.description: qsTr("%1, %2").arg(qsTr("LoTW password")).arg(placeholderText)
            Layout.fillWidth: true
            placeholderText: Engine.lotw.passwordSaved ? qsTr("Password (saved)") : qsTr("LoTW password")
            font.pixelSize: Theme.px(15)
        }
        AppButton {
            objectName: "lotwSave"
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: {
                Engine.setLotw(lotwUserField.text, lotwPasswordField.text)
                lotwPasswordField.text = ""
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: (Engine.lotw.user || "").length > 0
        Label {
            objectName: "lotwStatus"
            Layout.fillWidth: true
            text: Engine.lotw.status || (Engine.lotw.count > 0
                  ? qsTr("LoTW: %1 confirmed QSOs (read %2). Confirmed DXCC: %3.").arg(Engine.lotw.count).arg(Engine.lotw.read || "").arg(Engine.lotw.dxcc)
                  : qsTr("Not read yet."))
            color: Engine.lotw.statusKind === "ok" ? Theme.good : Engine.lotw.statusKind === "failed" ? Theme.transmit : Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "lotwReadNow"
            text: qsTr("Read now")
            enabled: Engine.lotw.reading !== true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.lotwReadNow()
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("New DXCC")
            color: Theme.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "newDxccWorked"
            Accessible.name: qsTr("New DXCC means: %1").arg(text)
            text: qsTr("Not worked")
            checked: !Engine.newDxccConfirmed
            focusPolicy: Qt.NoFocus
            onClicked: Engine.newDxccConfirmed = false
        }
        AppButton {
            objectName: "newDxccConfirmed"
            Accessible.name: qsTr("New DXCC means: %1").arg(text)
            text: qsTr("Not confirmed")
            checked: Engine.newDxccConfirmed
            focusPolicy: Qt.NoFocus
            onClicked: Engine.newDxccConfirmed = true
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Confirmed QSOs (LoTW, or a QSL card) come from LoTW with your account, read once a day, and from the logbooks read above (Wavelog keeps the QSOs LoTW confirmed). With New DXCC Not confirmed, the FTx tab's New DXCC and its colour show a DXCC you have not confirmed yet, the way DXCC counts. Confirmed DXCC: %1, counted by the entity LoTW gives each confirmation (LoTW's own total can be higher: it adds credits from QSL cards).").arg(Engine.lotw.dxcc || 0)
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- A shared ADIF file (iCloud Drive, Google Drive, OneDrive...), both
    // ways, for loggers without a cloud API ----
    Label { text: qsTr("Shared ADIF file"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "sharedAdifName"
            Layout.fillWidth: true
            text: Engine.sharedAdif.set === true ? Engine.sharedAdif.name : qsTr("No file chosen")
            color: Engine.sharedAdif.set === true ? Theme.text : Theme.textDim
            font.pixelSize: Theme.px(15)
            elide: Text.ElideMiddle
        }
        AppButton {
            objectName: "sharedAdifPick"
            text: Engine.sharedAdif.set === true ? qsTr("Change") : qsTr("Choose…")
            focusPolicy: Qt.NoFocus
            onClicked: loggingSetup.pick("sharedAdif", sharedDialog)
        }
        AppButton {
            objectName: "sharedAdifRemove"
            visible: Engine.sharedAdif.set === true
            text: qsTr("Remove")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearSharedAdif()
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: Engine.sharedAdif.set === true
        Label {
            objectName: "sharedAdifStatus"
            Layout.fillWidth: true
            text: (Engine.sharedAdif.status || "")
                  + (Engine.sharedAdif.pending > 0 && (Engine.sharedAdif.status || "").indexOf("wait") < 0
                     ? "  (" + qsTr("%1 waiting").arg(Engine.sharedAdif.pending) + ")" : "")
            color: Engine.sharedAdif.statusKind === "ok" ? Theme.good
                 : Engine.sharedAdif.statusKind === "failed" ? Theme.transmit : Theme.textDim
            font.pixelSize: Theme.px(13)
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "sharedAdifReadNow"
            text: qsTr("Read now")
            enabled: Engine.sharedAdif.reading !== true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.sharedAdifRead()
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("For a logging program without a cloud connection (Log4OM, N1MM, DXKeeper, MacLoggerDX…): put an ADIF file in iCloud Drive, Google Drive, OneDrive, Dropbox or Nextcloud (export one from the program, or share this app's log there) and choose it here. Its QSOs count as worked before, read at each start and with Read now, and every QSO you log is added to its end for the program to import. A contact you edit or delete in the Log tab is changed or deleted there too; the rest of the file stays as it is.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    FileDialog {
        id: sharedDialog
        title: qsTr("Shared ADIF file")
        fileMode: FileDialog.OpenFile
        // Android without a filter, as the import (Kurt DL5EAG).
        nameFilters: Qt.platform.os === "android" ? []
                     : [qsTr("ADIF files (*.adi *.adif *.ADI)"), qsTr("All files (*)")]
        onAccepted: Engine.setSharedAdif(selectedFile)
    }

    // ---- Logger32 on the operator's PC: each logged QSO over TCP (Juho
    // Kontio) ----
    Label { text: qsTr("Logger32"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    // One row where the hint fits beside Save, else Save under the field.
    GridLayout {
        id: logger32Row
        Layout.fillWidth: true
        columns: width - logger32Save.implicitWidth - columnSpacing >= logger32Hint.advanceWidth + 24 ? 2 : 1
        TextMetrics { id: logger32Hint; font: logger32Field.font; text: logger32Field.placeholderText }
        AppTextField {
            id: logger32Field
            Accessible.name: qsTr("Logger32 PC address")
            objectName: "logger32Host"
            Layout.fillWidth: true
            // Sized to what it holds, about 21 characters (roadmap 158)
            Layout.maximumWidth: Math.ceil(21 * font.pixelSize * 0.62) + leftPadding + rightPadding
            placeholderText: qsTr("PC address, e.g. 192.168.1.10:52001")
            font.pixelSize: Theme.px(15)
            text: Engine.logger32.host || ""
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        AppButton {
            id: logger32Save
            Layout.alignment: Qt.AlignRight
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setLogger32(logger32Field.text)
        }
    }
    // Roadmap 307 (Ranjith VU2OY): QSOs that wait stay on this device and go
    // by themselves (every 5 minutes, and when the network changes); Send
    // now sends them at once.
    RowLayout {
    Layout.fillWidth: true
    visible: logger32Status.text.length > 0
    Label {
        id: logger32Status
        objectName: "logger32Status"
        Layout.fillWidth: true
        visible: text.length > 0
        text: (Engine.logger32.status || "")
              + (Engine.logger32.pending > 0 && (Engine.logger32.status || "").indexOf("wait") < 0
                 ? "  (" + qsTr("%1 waiting").arg(Engine.logger32.pending) + ")" : "")
        color: Engine.logger32.statusKind === "ok" ? Theme.good
             : Engine.logger32.statusKind === "failed" ? Theme.transmit : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    AppButton {
        objectName: "logger32SendNow"
        visible: Engine.logger32.pending > 0
        text: qsTr("Send now")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.sendWaitingQsos()
    }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Every QSO you log (and FT8 / FT4 logs) also goes to Logger32 on your PC, over its TCP port (52001 unless you give another after a colon). Away from home this needs your VPN to reach the PC, and Windows' firewall must let the port in. QSOs that cannot be sent wait and go later. Clear the address to stop.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- A logging program on the network, as WSJT-X sends to it
    // (roadmap 89: RUMlogNG, Christoph Steinert DM5HF) ----
    Label { text: qsTr("Logging program (WSJT-X UDP)"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(14); Layout.topMargin: Theme.spacing }
    GridLayout {
        id: loggerUdpRow
        Layout.fillWidth: true
        columns: width - loggerUdpSave.implicitWidth - columnSpacing >= loggerUdpHint.advanceWidth + 24 ? 2 : 1
        TextMetrics { id: loggerUdpHint; font: loggerUdpField.font; text: loggerUdpField.placeholderText }
        AppTextField {
            id: loggerUdpField
            Accessible.name: qsTr("Logging program's computer address")
            objectName: "loggerUdpHost"
            Layout.fillWidth: true
            // Sized to what it holds, about 21 characters (roadmap 158)
            Layout.maximumWidth: Math.ceil(21 * font.pixelSize * 0.62) + leftPadding + rightPadding
            placeholderText: qsTr("Computer address, e.g. 192.168.1.10:2237")
            font.pixelSize: Theme.px(15)
            text: Engine.loggerUdp.host || ""
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        AppButton {
            id: loggerUdpSave
            objectName: "loggerUdpSave"
            Layout.alignment: Qt.AlignRight
            text: qsTr("Save")
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setLoggerUdp(loggerUdpField.text)
        }
    }
    Label {
        objectName: "loggerUdpStatus"
        Layout.fillWidth: true
        visible: text.length > 0
        text: Engine.loggerUdp.status || ""
        color: Engine.loggerUdp.statusKind === "ok" ? Theme.good
             : Engine.loggerUdp.statusKind === "failed" ? Theme.transmit : Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("For a logging program that takes QSOs from WSJT-X (RUMlogNG, MacLoggerDX, Log4OM, N1MM+, GridTracker…): every QSO you log goes to it as WSJT-X sends one, over UDP to its WSJT-X port (2237 unless you give another after a colon; on the same Mac, 127.0.0.1). In RUMlogNG: Preferences › UDP › WSJT-X, the same Data port, Save QSOs to logbook on, Switch PTT off. Nothing answers over UDP, so a QSO that does not arrive is not sent again. Clear the address to stop.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
}
