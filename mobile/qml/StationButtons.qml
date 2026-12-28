import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A radio's own station buttons under its card on the start page (roadmap
// 413 b and c, Ian Gilchrist VK1HF): what a remote station needs before it
// can be used, letting this device in and switching the radio on, done here
// and not in a web browser. Nothing shows for a radio without any. A line
// under them tells how the last press went. Made in the radio's ✎.
ColumnLayout {
    id: station
    // "address:HOST" or "smartlink:SERIAL" (Engine.stationButtons).
    property string radio
    property string radioName
    readonly property var buttons: Engine.stationButtons[radio] || []
    readonly property var status: Engine.stationStatus.radio === radio ? Engine.stationStatus : null
    readonly property bool busy: status !== null && (status.state === "busy" || status.state === "wait")
    // One press or one chain at a time in the whole app.
    readonly property bool anyBusy: Engine.stationStatus.state === "busy" || Engine.stationStatus.state === "wait"
    visible: buttons.length > 0
    spacing: 4

    // The line comes under the buttons, and those may stand at the page's
    // lower edge: the list is scrolled so far that the line and Stop show.
    function reveal() {
        let list = station.parent
        while (list && !(list instanceof Flickable)) list = list.parent
        if (!list || list.moving || !line.visible) return
        const hidden = line.mapToItem(list.contentItem, 0, line.height + 8).y - list.contentY - list.height
        if (hidden > 0) list.contentY = Math.max(0, Math.min(list.contentHeight - list.height, list.contentY + hidden))
    }
    // After the page has given the line its place.
    Timer { id: revealTimer; interval: 60; onTriggered: station.reveal() }

    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: station.buttons
            delegate: AppButton {
                required property int index
                required property var modelData
                objectName: "stationButton" + index
                text: modelData.name
                Accessible.name: qsTr("%1, %2").arg(modelData.name).arg(station.radioName)
                leftPadding: 12
                rightPadding: 12
                height: Theme.touchTarget
                checked: station.busy && station.status.button === modelData.id
                enabled: !station.anyBusy || checked
                focusPolicy: Qt.NoFocus
                onClicked: {
                    if (station.anyBusy) return
                    if (modelData.ask) ask.open(modelData)
                    else Engine.pressStationButton(station.radio, modelData.id)
                }
            }
        }
    }
    RowLayout {
        id: line
        visible: station.status !== null && (station.status.text || "").length > 0
        onVisibleChanged: if (visible) revealTimer.restart()
        onHeightChanged: if (visible) revealTimer.restart()
        Layout.fillWidth: true
        Layout.leftMargin: 4
        spacing: 8
        Rectangle {
            implicitWidth: 10
            implicitHeight: 10
            radius: 5
            color: !station.status ? "transparent"
                 : station.status.state === "ok" ? Theme.good
                 : station.status.state === "fail" ? Theme.transmit
                 : station.status.state === "off" ? Theme.textDim : Theme.warning
        }
        Label {
            objectName: "stationStatus"
            text: station.status ? station.status.text : ""
            // A station's own answer is shown as it came.
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: Theme.px(14)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        AppButton {
            objectName: "stationStop"
            visible: station.busy
            text: qsTr("Stop")
            leftPadding: 12
            rightPadding: 12
            Layout.preferredHeight: Theme.touchTarget * 0.8
            focusPolicy: Qt.NoFocus
            onClicked: Engine.stopStation()
        }
    }
    // Made only when a button that asks first is pressed.
    Loader {
        id: ask
        visible: false
        active: false
        property var button: ({})
        function open(b) {
            button = b
            active = true
            item.open()
        }
        sourceComponent: AppDialog {
            objectName: "stationAsk"
            parent: Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(parent ? parent.width - 2 * Theme.spacing : 400, 420)
            modal: true
            title: qsTr("%1?").arg(ask.button.name || "")
            standardButtons: Dialog.Yes | Dialog.No
            contentItem: Label {
                text: qsTr("Send it to the station of %1?").arg(station.radioName)
                wrapMode: Text.Wrap
                color: Theme.text
            }
            onAccepted: Engine.pressStationButton(station.radio, ask.button.id)
        }
    }
}
