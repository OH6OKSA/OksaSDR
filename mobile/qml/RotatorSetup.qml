import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Radio Setup › Amp › Rotator (roadmap 184): up to four antenna rotators,
// how each is reached and where. The fields are RadioSetupPage's own
// (textSetting).
ColumnLayout {
    id: rs
    property Component textSetting
    readonly property var list: Engine.rotators
    readonly property int at: Engine.rotatorNow
    readonly property var one: list[at] || ({})
    readonly property var r: Engine.rotator
    readonly property var kinds: [
        { id: "web", name: qsTr("Web controller"), port: 80, tells: qsTr("A controller with its own web page and the rotor API of LU7YS: the address is the one the web page has.") },
        { id: "pst", name: "PstRotator", port: 12000, tells: qsTr("PstRotator or PstRotatorAz on a PC: Setup › UDP Control on in it, and here the PC's address.") },
        { id: "hamlib", name: "Hamlib", port: 4533, tells: qsTr("Hamlib's rotctld on a computer or a Raspberry Pi: its address.") },
        { id: "greenheron", name: "Green Heron", port: 10000, tells: qsTr("Green Heron's Everyware server: its address. It takes headings but has no stop.") }]
    readonly property var kind: kinds.find(k => k.id === one.kind) || kinds[0]
    spacing: Theme.spacing / 2
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: rs.list
            delegate: AppButton {
                required property int index
                required property var modelData
                objectName: "rotatorSetup" + index
                text: modelData.name
                checked: rs.at === index
                leftPadding: 12
                rightPadding: 12
                focusPolicy: Qt.NoFocus
                onClicked: Engine.chooseRotator(index)
            }
        }
        AppButton {
            objectName: "rotatorAdd"
            visible: rs.list.length < 4
            text: rs.list.length === 0 ? qsTr("+ Add a rotator") : "+"
            Accessible.name: qsTr("Add a rotator")
            leftPadding: 12
            rightPadding: 12
            focusPolicy: Qt.NoFocus
            onClicked: Engine.setRotator(rs.list.length, {})
        }
    }
    ColumnLayout {
        visible: rs.list.length > 0
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Label { text: qsTr("Reached through"); color: Theme.text; font.pixelSize: Theme.px(15) }
        Flow {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: rs.kinds
                delegate: AppButton {
                    required property var modelData
                    objectName: "rotatorKind_" + modelData.id
                    text: modelData.name
                    checked: rs.kind.id === modelData.id
                    leftPadding: 12
                    rightPadding: 12
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.setRotator(rs.at, { kind: modelData.id })
                }
            }
        }
        Label { Layout.fillWidth: true; text: rs.kind.tells; color: Theme.textDim; font.pixelSize: Theme.px(12); wrapMode: Text.Wrap }
        Loader {
            Layout.fillWidth: true
            sourceComponent: rs.textSetting
            onLoaded: {
                item.objectName = "rotatorAddress"
                item.kind = "address"
                item.upper = false
                item.label = Qt.binding(() => qsTr("Address  (%1)").arg(rs.one.address || qsTr("not set")))
                item.current = Qt.binding(() => rs.one.address || "")
                item.hint = Qt.binding(() => qsTr("e.g. 192.168.1.80:%1").arg(rs.kind.port))
                item.saved.connect((t) => Engine.setRotator(rs.at, { address: t }))
            }
        }
        Loader {
            Layout.fillWidth: true
            sourceComponent: rs.textSetting
            onLoaded: {
                item.objectName = "rotatorName"
                item.upper = false
                item.label = Qt.binding(() => qsTr("Name  (%1)").arg(rs.one.name || ""))
                item.current = Qt.binding(() => rs.one.name || "")
                item.hint = qsTr("e.g. Tower 1")
                item.saved.connect((t) => Engine.setRotator(rs.at, { name: t }))
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                objectName: "rotatorSetupState"
                Layout.fillWidth: true
                text: !rs.one.address ? qsTr("Write the address.")
                      : rs.r.fault ? qsTr("Fault: %1").arg(rs.r.fault)
                      : rs.r.link === "on" ? (rs.r.known ? qsTr("Connected, the antenna points to %1°.").arg(Math.round(rs.r.heading) % 360) : qsTr("Connected, the heading is not known."))
                      : rs.r.link === "lost" ? qsTr("The rotator does not answer.") : qsTr("Connecting…")
                color: rs.r.link === "on" && !rs.r.fault ? Theme.good : rs.r.fault || rs.r.link === "lost" ? Theme.transmitTag : Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            AppButton {
                objectName: "rotatorRemove"
                text: qsTr("Remove")
                Accessible.name: qsTr("Remove %1").arg(rs.one.name || "")
                focusPolicy: Qt.NoFocus
                onClicked: Engine.removeRotator(rs.at)
            }
        }
    }
}
