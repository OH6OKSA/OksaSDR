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
    // Chosen outside the sector the controller permits: said, not barred, as
    // the controller decides.
    readonly property bool outside: picked >= 0 && compass.limited && ((picked - compass.from) % 360 + 360) % 360 > compass.sector
    // Favourite headings (Sergio Landoni LU7YS): this rotator's own, each a
    // name and a heading. A tap chooses it, as a tap on the compass; Rotate
    // to turns. naming: the one being named, {at, az, name}, at -1 for a new one.
    readonly property var favourites: (Engine.rotators[Engine.rotatorNow] || {}).favourites || []
    property var naming: null
    function keep(list) { Engine.setRotatorFavourites(Engine.rotatorNow, list); naming = null }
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
                onClicked: { body.naming = null; Engine.chooseRotator(index) }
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
            from: body.r.from || 0
            to: body.r.to || 0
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
                      : body.outside ? qsTr("Outside the sector your controller permits, %1 to %2.").arg(body.deg(compass.from)).arg(body.deg(compass.to))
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
            Flow {
                visible: body.favourites.length > 0 && !body.naming
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: body.favourites
                    delegate: AppButton {
                        required property int index
                        required property var modelData
                        objectName: "rotatorFavourite" + index
                        text: qsTr("%1  %2°").arg(modelData.name).arg(modelData.az)
                        Accessible.name: qsTr("Choose %1, %2 degrees").arg(modelData.name).arg(modelData.az)
                        checked: body.picked === modelData.az
                        leftPadding: 10
                        rightPadding: 10
                        implicitHeight: 40
                        focusPolicy: Qt.NoFocus
                        onClicked: body.pick(modelData.az)
                        onPressAndHold: body.naming = { at: index, az: modelData.az, name: modelData.name }
                    }
                }
            }
            // A favourite's name, for a new one or a held one.
            RowLayout {
                visible: !!body.naming
                Layout.fillWidth: true
                spacing: 6
                AppTextField {
                    id: favouriteName
                    objectName: "rotatorFavouriteName"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    placeholderText: body.naming ? qsTr("Name for %1°, e.g. Japan").arg(body.naming.az) : ""
                    Accessible.name: placeholderText
                    maximumLength: 14
                    onVisibleChanged: if (visible) { text = body.naming.name; forceActiveFocus() }
                    onAccepted: favouriteSave.clicked()
                }
                AppButton {
                    id: favouriteSave
                    objectName: "rotatorFavouriteSave"
                    text: qsTr("Save")
                    enabled: favouriteName.text.trim().length > 0
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        const list = body.favourites.slice(), one = { name: favouriteName.text.trim(), az: body.naming.az }
                        if (body.naming.at >= 0) list[body.naming.at] = one
                        else list.push(one)
                        body.keep(list)
                    }
                }
                AppButton {
                    objectName: "rotatorFavouriteRemove"
                    visible: !!body.naming && body.naming.at >= 0
                    text: qsTr("Remove")
                    focusPolicy: Qt.NoFocus
                    onClicked: body.keep(body.favourites.filter((f, i) => i !== body.naming.at))
                }
                AppButton {
                    objectName: "rotatorFavouriteCancel"
                    text: "×"
                    Accessible.name: qsTr("Cancel")
                    focusPolicy: Qt.NoFocus
                    onClicked: body.naming = null
                }
            }
            // Rotate to on a row of its own where the block is narrow.
            GridLayout {
                id: chooseRow
                Layout.fillWidth: true
                columns: width < 240 ? 2 : 3
                columnSpacing: 6
                rowSpacing: 6
                AppTextField {
                    id: typed
                    objectName: "rotatorTyped"
                    Layout.preferredWidth: 86
                    Layout.fillWidth: chooseRow.columns === 2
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
                    objectName: "rotatorKeep"
                    // The chosen heading, else where the antenna points now.
                    readonly property int az: body.picked >= 0 ? body.picked : Math.round(body.r.heading || 0) % 360
                    text: "★"
                    Accessible.name: qsTr("Keep %1 degrees as a favourite").arg(az)
                    enabled: (body.picked >= 0 || !!body.r.known) && body.favourites.length < 8 && !body.naming
                             && !body.favourites.some((f) => f.az === az)
                    focusPolicy: Qt.NoFocus
                    Layout.preferredWidth: Theme.touchTarget
                    onClicked: body.naming = { at: -1, az: az, name: "" }
                }
                AppButton {
                    objectName: "rotatorTurn"
                    text: body.picked >= 0 ? qsTr("Rotate to %1").arg(body.deg(body.picked)) : qsTr("Rotate")
                    enabled: body.ready && body.picked >= 0
                    checked: enabled
                    focusPolicy: Qt.NoFocus
                    Layout.columnSpan: chooseRow.columns === 2 ? 2 : 1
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
                // White on its red in the light theme too.
                contentItem: Text {
                    text: stopButton.text; font: stopButton.font; color: "white"
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: Theme.radius
                    color: stopButton.down ? "#7a1018" : body.turning ? "#c62828" : "#7a2024"
                    // Raised as the other keys in the Real 3D skin.
                    Loader { anchors.fill: parent; active: Theme.real; source: "RealButtonLight.qml" }
                }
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
