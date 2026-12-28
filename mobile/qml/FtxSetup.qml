import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Setup › FTx (roadmap 131): FT8 / FT4 settings changed seldom, moved here
// from the FTx tab: the presence limit, Answer CQ's calls to a station and
// PSK Reporter. The same Engine calls and values.
ColumnLayout {
    id: ftxSetup
    spacing: Theme.spacing / 2
    // The presence limit's steps (minutes).
    readonly property var presenceSteps: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 30, 45, 60]
    function presenceStep(dir) {
        const now = Engine.digiPresenceMin
        if (dir > 0) {
            for (let i = 0; i < presenceSteps.length; ++i) {
                if (presenceSteps[i] > now) {
                    return presenceSteps[i]
                }
            }
            return now
        }
        for (let j = presenceSteps.length - 1; j >= 0; --j) {
            if (presenceSteps[j] < now) {
                return presenceSteps[j]
            }
        }
        return now
    }
    // The presence limit: Answer CQ and Keep CQ start no new QSO after
    // this long without a touch on the app.
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "digiPresence"
            text: qsTr("Auto stops after %1 min untouched").arg(Engine.digiPresenceMin)
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "digiPresenceDown"
            text: "−"
            Accessible.name: qsTr("Shorter presence limit")
            // The value said with it: it changed silently (roadmap 233, issue 17).
            Accessible.description: qsTr("now %1 min").arg(Engine.digiPresenceMin)
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiPresenceMin > 1
            onClicked: Engine.digiPresenceMin = ftxSetup.presenceStep(-1)
        }
        AppButton {
            objectName: "digiPresenceUp"
            text: "+"
            Accessible.name: qsTr("Longer presence limit")
            Accessible.description: qsTr("now %1 min").arg(Engine.digiPresenceMin)
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiPresenceMin < 60
            onClicked: Engine.digiPresenceMin = ftxSetup.presenceStep(1)
        }
    }
    // Answer CQ's calls to one station before it moves on to another
    // (roadmap 102, Kurt DL5EAG): 2-20, one at a time.
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "digiAnswerCalls"
            text: qsTr("Answer CQ calls each station %1 times").arg(Engine.digiAnswerCalls)
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "digiAnswerCallsDown"
            text: "−"
            Accessible.name: qsTr("Fewer calls to each station")
            Accessible.description: qsTr("now %1").arg(Engine.digiAnswerCalls)
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiAnswerCalls > 2
            autoRepeat: true
            onClicked: Engine.digiAnswerCalls = Engine.digiAnswerCalls - 1
        }
        AppButton {
            objectName: "digiAnswerCallsUp"
            text: "+"
            Accessible.name: qsTr("More calls to each station")
            Accessible.description: qsTr("now %1").arg(Engine.digiAnswerCalls)
            Layout.preferredWidth: Theme.touchTarget
            focusPolicy: Qt.NoFocus
            enabled: Engine.digiAnswerCalls < 20
            autoRepeat: true
            onClicked: Engine.digiAnswerCalls = Engine.digiAnswerCalls + 1
        }
    }
    // Roadmap 336 (Dean Landis II N7VBN): a CQ answered with the grid (WSJT-X's
    // Tx1) or with the report at once (its Skip Tx1).
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Answer a CQ with")
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "digiSkipTx1Off"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Answer a CQ with")).arg(text)
            text: qsTr("Grid")
            checked: !Engine.digiSkipTx1
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 72
            onClicked: Engine.digiSkipTx1 = false
        }
        AppButton {
            objectName: "digiSkipTx1On"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Answer a CQ with")).arg(text)
            text: qsTr("Report")
            checked: Engine.digiSkipTx1
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 72
            onClicked: Engine.digiSkipTx1 = true
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Report skips the grid message (WSJT-X's Skip Tx1): the first answer is \"CALL MYCALL -14\". Only with a standard call of your own (a nonstandard one goes out in full first), and not in Hound mode.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // PSK Reporter: the stations decoded here, reported (off by default).
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Report to PSK Reporter")
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "pskReporterOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to PSK Reporter")).arg(text)
            text: qsTr("Off")
            checked: !Engine.pskReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.pskReporter = false
        }
        AppButton {
            objectName: "pskReporterOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Report to PSK Reporter")).arg(text)
            text: qsTr("On")
            checked: Engine.pskReporter
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.pskReporter = true
        }
    }
    // Roadmap 507 (Vesa OH6HPS): the antenna PSK Reporter shows with the
    // station; the rig is the radio's model.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Antenna"); color: Theme.textDim; font.pixelSize: Theme.px(14) }
        LongField {
            objectName: "pskAntenna"
            Accessible.name: qsTr("Antenna for PSK Reporter")
            Layout.fillWidth: true
            placeholderText: qsTr("e.g. 160 m loop, 3-el yagi")
            text: Engine.pskReporterAntenna
            font.pixelSize: Theme.px(14)
            onEditingFinished: if (text !== Engine.pskReporterAntenna) Engine.pskReporterAntenna = text
        }
    }
    Label {
        Layout.fillWidth: true
        text: Engine.pskReporterRig.length > 0
              ? qsTr("PSK Reporter shows with your station the radio's model as the rig (%1) and this antenna.").arg(Engine.pskReporterRig)
              : qsTr("PSK Reporter shows with your station the radio's model as the rig and this antenna.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        visible: Engine.pskReporter && Engine.pskReporterStatus.length > 0
        text: Engine.pskReporterStatus
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // Roadmap 281 (Alexander DL5VZ, QO-100): FTx never moves TX by itself.
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        Label {
            text: qsTr("Keep TX on the TX slice")
            color: Theme.textDim
            font.pixelSize: Theme.px(14)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        AppButton {
            objectName: "ftxKeepTxOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Keep TX on the TX slice")).arg(text)
            text: qsTr("Off")
            checked: !Engine.ftxKeepTx
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.ftxKeepTx = false
        }
        AppButton {
            objectName: "ftxKeepTxOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Keep TX on the TX slice")).arg(text)
            text: qsTr("On")
            checked: Engine.ftxKeepTx
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.ftxKeepTx = true
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("For a station that receives on one slice and transmits on another (QO-100, a transverter): an answer to a station heard on another slice is sent from the TX slice, and the Digi tab's bands leave TX where it is. The TX tag shows a lock.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }

    // ---- Decode colours of one's own (roadmap 389, Eddie K3CU: each colour
    // chosen, and colouring on / off; the user's picture, "389 ok") ----
    Label { text: qsTr("Decode colours"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16); Layout.topMargin: Theme.spacing }
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Colours"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "decodeColoursOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Decode colours")).arg(text)
            text: qsTr("Off")
            checked: !Engine.decodeColoursOn
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.decodeColoursOn = false
        }
        AppButton {
            objectName: "decodeColoursOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Decode colours")).arg(text)
            text: qsTr("On")
            checked: Engine.decodeColoursOn
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: 64
            onClicked: Engine.decodeColoursOn = true
        }
    }
    // WSJT-X's order of priority (DecodeHighlightingModel), with the kinds
    // WSJT-X has not (new mode, confirmed, worked before) before its last,
    // CQ. A decode takes the colour of the first kind it is that has one;
    // the defaults are WSJT-X's (Engine.decodeColourDefaults).
    Label {
        visible: Engine.decodeColoursOn
        Layout.fillWidth: true
        text: qsTr("As in WSJT-X, a decode takes the colour of the first kind it is, from the top; a kind with none gives way to the next, so every CQ is at least green. The defaults are WSJT-X's own.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    Repeater {
        model: [{ k: "mycall", n: qsTr("My call") },
                { k: "continent", n: qsTr("New continent") },
                { k: "continentBand", n: qsTr("New continent on this band") },
                { k: "cqzone", n: qsTr("New CQ zone") },
                { k: "cqzoneBand", n: qsTr("New CQ zone on this band") },
                { k: "dxcc", n: qsTr("New DXCC") },
                { k: "dxccBand", n: qsTr("New DXCC on this band") },
                { k: "newcall", n: qsTr("New call") },
                { k: "newcallBand", n: qsTr("New call on this band") },
                { k: "newmode", n: qsTr("New mode (worked on this band in another mode)") },
                { k: "confirmed", n: qsTr("Worked before and confirmed (LoTW or a card)") },
                { k: "b4", n: qsTr("Worked before (this band and mode)") },
                { k: "cq", n: qsTr("CQ") },
                { k: "tx", n: qsTr("My TX") }]
        delegate: RowLayout {
            id: colourRow
            required property var modelData
            readonly property string own: Engine.decodeColours[modelData.k] || ""
            readonly property string shown: own === "none" ? "" : (own || Engine.decodeColourDefaults[modelData.k] || "")
            visible: Engine.decodeColoursOn
            Layout.fillWidth: true
            Label { text: colourRow.modelData.n; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
            AppButton {
                objectName: "decodeColour_" + colourRow.modelData.k
                Layout.preferredWidth: 72
                Layout.preferredHeight: 34
                text: colourRow.shown === "" ? qsTr("none") : ""
                Accessible.name: qsTr("%1 colour: %2").arg(colourRow.modelData.n).arg(colourRow.shown === "" ? qsTr("none") : colourRow.shown)
                background: Rectangle {
                    radius: 4
                    color: colourRow.shown === "" ? "transparent" : colourRow.shown
                    border.color: Theme.textDim
                    border.width: 1
                }
                focusPolicy: Qt.NoFocus
                onClicked: colourPalette.openFor(colourRow.modelData.k, colourRow.modelData.n)
            }
        }
    }
    RowLayout {
        visible: Engine.decodeColoursOn
        Layout.fillWidth: true
        Label {
            text: qsTr("Tap a colour to choose another.")
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        AppButton {
            objectName: "decodeColoursDefault"
            text: qsTr("Default")
            enabled: Object.keys(Engine.decodeColours).length > 0
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Math.max(76, implicitWidth)
            onClicked: Engine.resetDecodeColours()
        }
    }
    Popup {
        id: colourPalette
        property string key: ""
        property string name: ""
        function openFor(k, n) { key = k; name = n; open() }
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing / 2
            Label { text: colourPalette.name; color: Theme.text; font.pixelSize: Theme.px(15); font.bold: true; Layout.maximumWidth: 4 * 52 + 3 * 6; wrapMode: Text.Wrap }
            GridLayout {
                columns: 4
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: ["#ff6666", "#ff0063", "#ff99c2", "#ff9933", "#ffbf00", "#ffe499", "#ffff00", "#66ff66",
                            "#2e9d6a", "#00ffff", "#99ffff", "#4d9fff", "#b9a6ff", "#ff00ff", "#ffaaff", "#c0c4ca"]
                    delegate: AppButton {
                        required property string modelData
                        objectName: "decodeSwatch_" + modelData.slice(1)
                        Accessible.name: modelData
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 40
                        background: Rectangle { radius: 4; color: modelData; border.color: Theme.textDim; border.width: 1 }
                        focusPolicy: Qt.NoFocus
                        onClicked: { Engine.setDecodeColour(colourPalette.key, modelData); colourPalette.close() }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton { text: qsTr("None"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: { Engine.setDecodeColour(colourPalette.key, "none"); colourPalette.close() } }
                AppButton { text: qsTr("Default"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: { Engine.setDecodeColour(colourPalette.key, ""); colourPalette.close() } }
            }
        }
    }
}
