import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A spot alert in the middle of the screen (roadmap 132): a call on the watch
// list or a needed DXCC, spotted from where Spotted from allows. Tune goes
// to the spot (the slice's mode by the spot, as a tap on it does), × shows
// the next one (+N more). The main window shows it in a popup of its own
// above the controls drawer, Setup and the dialogs (roadmap 222: as an item
// of the page it lay under an open drawer, on a phone wholly); that popup
// takes no focus, so the page keeps the keyboard (Space PTT on a tablet).
Rectangle {
    id: banner
    objectName: "spotAlertBanner"
    readonly property var a: Engine.spotAlert
    // An alert to show; the host opens and closes by it.
    readonly property bool wanted: !!a.call
    // Out of the radio's range (2 m without a transverter): Tune stays in
    // its place, grey, and the line under the call says why (583).
    readonly property bool canTune: !a.call || (Engine.connected, Engine.bands, Engine.radioReaches(a.mhz || 0))
    implicitWidth: 640
    readonly property bool narrow: width < Theme.px(480)
    implicitHeight: content.implicitHeight + 2 * 8
    // The list of the other alerts (roadmap 172, the user: a small list of
    // what has been spotted lately, to pick the one that interests most):
    // opened with ▼, closed when the last one goes.
    property bool listOpen: false
    // For how long to mute all alerts, instead of the list (roadmap 563 e).
    property bool muteOpen: false
    onWantedChanged: if (!wanted) muteOpen = false
    readonly property var queue: Engine.spotAlertQueue
    // What the open list shows: its rows stay where they are while it is open
    // (a row under a finger never becomes another station's); an alert that
    // comes meanwhile goes last. Opened again it is the newest first. A model
    // that grows, not a new list each time: that would make every row anew,
    // lose the press on one and scroll back to the top.
    property var rows: []
    ListModel { id: shown }   // at: the row's place in rows
    function sameAlert(p, q) { return p.call === q.call && p.mhz === q.mhz }
    function addRows(alerts) {
        for (const q of alerts) {
            rows.push(q)
            shown.append({ at: rows.length - 1 })
        }
    }
    onListOpenChanged: {
        shown.clear()
        rows = []
        if (listOpen) {
            muteOpen = false
            addRows(queue)
        }
    }
    onQueueChanged: {
        if (queue.length === 0) {
            listOpen = false
        } else if (listOpen) {
            addRows(queue.filter(q => !sameAlert(q, a) && !rows.some(r => sameAlert(q, r))).reverse())
        }
    }
    radius: Theme.radius
    color: Theme.surfaceRaised
    border.color: Theme.warning
    border.width: 3
    Accessible.role: Accessible.AlertMessage
    Accessible.name: visible ? qsTr("Spot alert: %1 on %2 MHz, %3").arg(a.call).arg(Number(a.mhz || 0).toFixed(3)).arg([a.place, a.why].filter(Boolean).join(", ")) : ""

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 8
        spacing: Theme.spacing / 2
    // On a phone upright the buttons have a row of their own: beside them
    // the frequency and the reason were cut (roadmap 563 e).
    GridLayout {
        id: row
        Layout.fillWidth: true
        columns: banner.narrow ? 1 : 2
        columnSpacing: Theme.spacing / 2
        rowSpacing: Theme.spacing / 2
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                objectName: "spotAlertText"
                Layout.fillWidth: true
                text: (banner.a.call || "") + "  " + Number(banner.a.mhz || 0).toFixed(3) + " " + (banner.a.mode || "")
                      + (banner.a.country ? "  ·  " + banner.a.country : "")
                color: Theme.text
                font.pixelSize: Theme.px(19)
                font.bold: true
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                // The park or the summit takes the spotter's room: a hunter
                // looks for the park (Ian Gilchrist VK1HF, 563).
                text: [banner.a.place, banner.a.why].filter(Boolean).join(", ") + (banner.a.spotter && !banner.a.place ? qsTr(", spotted by %1").arg(banner.a.spotter) : "")
                      + (banner.a.time ? "  " + banner.a.time + " UTC" : "")
                color: Theme.warning
                font.pixelSize: Theme.px(14)
                elide: Text.ElideRight
            }
            Label {
                objectName: "spotAlertNoTune"
                visible: !banner.canTune
                Layout.fillWidth: true
                text: qsTr("Your radio does not reach %1.").arg(banner.a.band || "")
                color: Theme.textDim
                font.pixelSize: Theme.px(14)
                elide: Text.ElideRight
            }
        }
        RowLayout {
        Layout.fillWidth: banner.narrow
        spacing: Theme.spacing / 2
        AppButton {
            objectName: "spotAlertTune"
            text: qsTr("Tune")
            enabled: banner.canTune
            focusPolicy: Qt.NoFocus
            Layout.fillWidth: banner.narrow
            Layout.preferredWidth: Theme.buttonWidth
            onClicked: Engine.tuneSpotAlert()
        }
        // The other alerts in a list under this one (roadmap 172).
        AppButton {
            objectName: "spotAlertMore"
            visible: banner.queue.length > 0
            text: (banner.listOpen ? "▲ " : "▼ ") + banner.queue.length
            checked: banner.listOpen
            Accessible.name: banner.listOpen ? qsTr("Hide the other alerts") : qsTr("Show the other %1 alerts").arg(banner.queue.length)
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: implicitContentWidth + 20
            onClicked: banner.listOpen = !banner.listOpen
        }
        AppButton {
            objectName: "spotAlertMute"
            checked: banner.muteOpen
            Accessible.name: qsTr("Mute all alerts for a while")
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Theme.touchTarget
            onClicked: {
                banner.listOpen = false
                banner.muteOpen = !banner.muteOpen
            }
            BellOffIcon { anchors.centerIn: parent; colour: parent.checked ? Theme.buttonTextOn : Theme.buttonText }
        }
        AppButton {
            objectName: "spotAlertDismiss"
            text: "×"
            Accessible.name: banner.a.more > 0 ? qsTr("Next alert") : qsTr("Dismiss the alert")
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Theme.touchTarget
            onClicked: Engine.dismissSpotAlert()
            onPressAndHold: Engine.dismissAllSpotAlerts()
        }
        }
    }
    Label {
        visible: banner.muteOpen
        Layout.fillWidth: true
        text: qsTr("Mute all alerts for")
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
    }
    AlertMuteChoices {
        visible: banner.muteOpen
        Layout.fillWidth: true
        onChosen: banner.muteOpen = false
    }
    // The other alerts, newest first: a tap tunes to that one and shows it
    // above; Clear all ends them all.
    ListView {
        id: list
        objectName: "spotAlertList"
        visible: banner.listOpen
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, 5 * 40)
        clip: true
        interactive: contentHeight > height
        model: shown
        delegate: ItemDelegate {
            id: alertRow
            required property int at
            readonly property var modelData: banner.rows[at] || ({})
            readonly property bool canTune: (Engine.connected, Engine.bands, Engine.radioReaches(modelData.mhz || 0))
            enabled: canTune
            objectName: "spotAlertRow" + at
            width: list.width
            height: 40
            padding: 4
            contentItem: RowLayout {
                spacing: Theme.spacing / 2
                Label {
                    text: alertRow.modelData.call || ""
                    color: Theme.text
                    font.pixelSize: Theme.px(16)
                    font.bold: true
                    Layout.preferredWidth: Theme.px(90)
                    elide: Text.ElideRight
                }
                Label {
                    text: Number(alertRow.modelData.mhz || 0).toFixed(3) + " " + (alertRow.modelData.mode || "")
                    color: Theme.text
                    font.pixelSize: Theme.px(15)
                }
                Label {
                    // On a phone the end is cut: what matters stands first.
                    text: alertRow.canTune ? [alertRow.modelData.place || "", alertRow.modelData.country || "", alertRow.modelData.why || ""].filter(Boolean).join("  ")
                                           : qsTr("not reached") + "  " + (alertRow.modelData.country || "")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: alertRow.modelData.time || ""
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                }
                // Says that the row is a button, as Connect › on a radio's card.
                Rectangle {
                    implicitWidth: go.implicitWidth + 20
                    Layout.fillHeight: true
                    radius: Theme.radius
                    opacity: alertRow.canTune ? 1 : 0.4
                    color: alertRow.pressed ? Theme.buttonFaceDown : Theme.buttonFace
                    Label {
                        id: go
                        anchors.centerIn: parent
                        text: qsTr("Tune ›")
                        color: Theme.buttonText
                        font.pixelSize: Theme.px(14)
                    }
                }
            }
            Accessible.name: qsTr("%1 on %2 MHz, %3").arg(alertRow.modelData.call).arg(Number(alertRow.modelData.mhz || 0).toFixed(3)).arg(alertRow.modelData.why || "")
            Accessible.description: qsTr("Tunes to it")
            focusPolicy: Qt.NoFocus
            onClicked: {
                // Read before the list closes, which empties it.
                const picked = alertRow.modelData
                banner.listOpen = false
                Engine.tuneQueuedSpotAlert(picked)
            }
        }
    }
    AppButton {
        objectName: "spotAlertClearAll"
        visible: banner.listOpen
        text: qsTr("Clear all")
        focusPolicy: Qt.NoFocus
        Layout.alignment: Qt.AlignRight
        onClicked: {
            banner.listOpen = false
            Engine.dismissAllSpotAlerts()
        }
    }
    }
}
