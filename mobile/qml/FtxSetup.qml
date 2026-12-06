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
}
