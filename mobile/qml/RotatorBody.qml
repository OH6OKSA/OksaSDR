import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The rotator's controls (roadmap 184): which rotator, the compass, the
// heading, the last spot's station, a typed heading, Rotate to and STOP. In
// the panel (RotatorPanel) and in an own layout's large block (RotatorBlock).
ColumnLayout {
    id: body
    readonly property var r: Engine.rotator
    readonly property var station: Engine.rotatorStation
    readonly property bool turning: !!r.moving || r.target >= 0
    readonly property bool ready: r.link === "on" && !!r.known && !r.fault && !r.blocked
    property real picked: -1
    // The compass beside the rest, not over it.
    property bool side: false
    property real dialSize: side ? 210 : Math.min(230, width - 24)
    function deg(v) { return (Math.round(v) % 360) + "°" }
    function pick(v) { picked = ((Math.round(v) % 360) + 360) % 360 }
    function turn(v) { if (Engine.turnRotator(v)) picked = -1 }
    spacing: Theme.spacing / 2
    // Two or more: which one.
    Flow {
        visible: Engine.rotators.length > 1
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Engine.rotators
            delegate: AppButton {
                required property int index
                required property var modelData
                objectName: "rotatorChoose" + index
                text: modelData.name
                checked: Engine.rotatorNow === index
                leftPadding: 12
                rightPadding: 12
                focusPolicy: Qt.NoFocus
                onClicked: Engine.chooseRotator(index)
            }
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: body.side ? 2 : 1
        columnSpacing: 14
        rowSpacing: 8
        RotatorCompass {
            id: compass
            objectName: "rotatorCompass"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: body.dialSize
            Layout.preferredHeight: Layout.preferredWidth
            known: !!body.r.known
            heading: body.r.heading || 0
            target: body.r.target === undefined ? -1 : body.r.target
            picked: body.picked
            moving: !!body.r.moving
            MouseArea {
                anchors.fill: parent
                function to(m) {
                    const dx = m.x - width / 2, dy = m.y - height / 2
                    // The middle has no direction.
                    if (dx * dx + dy * dy < 200) return
                    body.pick(Math.round(Math.atan2(dx, -dy) * 180 / Math.PI / 5) * 5)
                }
                onPressed: (m) => to(m)
                onPositionChanged: (m) => to(m)
                preventStealing: true
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Label {
                objectName: "rotatorNow"
                Layout.fillWidth: true
                horizontalAlignment: body.side ? Text.AlignLeft : Text.AlignHCenter
                text: !body.r.known ? (body.r.link === "connecting" ? qsTr("Connecting…") : qsTr("Heading not known"))
                      : body.r.target >= 0 ? qsTr("%1, turning to %2").arg(body.deg(body.r.heading)).arg(body.deg(body.r.target))
                      : body.r.moving ? qsTr("%1, turning").arg(body.deg(body.r.heading)) : body.deg(body.r.heading)
                color: body.turning ? Theme.warning : Theme.text
                font.pixelSize: Theme.px(body.turning || !body.r.known ? 18 : 26)
                font.bold: true
            }
            Label {
                objectName: "rotatorNote"
                Layout.fillWidth: true
                visible: text.length > 0
                horizontalAlignment: body.side ? Text.AlignLeft : Text.AlignHCenter
                text: body.r.fault ? qsTr("Fault: %1").arg(body.r.fault)
                      : body.r.link === "lost" ? qsTr("The rotator does not answer.")
                      : body.r.note || body.r.blocked || ""
                textFormat: Text.PlainText
                color: body.r.fault || body.r.link === "lost" || body.r.noteBad ? Theme.transmitTag : Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            // The station of the last spot.
            RowLayout {
                visible: !!body.station.call
                Layout.fillWidth: true
                spacing: 6
                AppButton {
                    objectName: "rotatorShort"
                    text: qsTr("%1  %2°").arg(body.station.call || "").arg(body.station.short === undefined ? "" : body.station.short)
                    Accessible.name: qsTr("Rotate to %1, short path %2 degrees").arg(body.station.call || "").arg(body.station.short || 0)
                    enabled: body.ready
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: body.turn(body.station.short)
                }
                AppButton {
                    objectName: "rotatorLong"
                    text: qsTr("Long path  %1°").arg(body.station.long === undefined ? "" : body.station.long)
                    Accessible.name: qsTr("Rotate to %1, long path %2 degrees").arg(body.station.call || "").arg(body.station.long || 0)
                    enabled: body.ready
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: body.turn(body.station.long)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                AppTextField {
                    id: typed
                    objectName: "rotatorTyped"
                    Layout.preferredWidth: 86
                    placeholderText: qsTr("0–360")
                    Accessible.name: qsTr("Heading in degrees")
                    horizontalAlignment: Text.AlignHCenter
                    inputMethodHints: Qt.ImhDigitsOnly
                    maximumLength: 3
                    validator: IntValidator { bottom: 0; top: 360 }
                    text: body.picked >= 0 ? String(body.picked) : ""
                    onTextEdited: body.picked = acceptableInput && text.length > 0 ? Number(text) % 360 : -1
                }
                AppButton {
                    objectName: "rotatorTurn"
                    text: body.picked >= 0 ? qsTr("Rotate to %1").arg(body.deg(body.picked)) : qsTr("Rotate")
                    enabled: body.ready && body.picked >= 0
                    checked: enabled
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    onClicked: body.turn(body.picked)
                }
            }
            AppButton {
                id: stopButton
                objectName: "rotatorStop"
                // Always there, also when nothing seems to turn.
                text: qsTr("STOP")
                visible: body.r.canStop !== false
                font.bold: true
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                background: Rectangle { radius: Theme.radius; color: stopButton.down ? "#7a1018" : body.turning ? "#c62828" : "#7a2024" }
                onPressed: Engine.stopRotator()
            }
            Label {
                visible: body.r.canStop === false
                Layout.fillWidth: true
                text: qsTr("Green Heron's server has no stop: stop it at the controller.")
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.Wrap
            }
        }
    }
}
