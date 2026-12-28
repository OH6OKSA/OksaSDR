import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The spot alerts on the start page (roadmap 563): Setup opens only with a
// radio, and an alert watches without one, so its rules, the quiet hours and
// Off have to be at hand here too. The same tab as Setup › Alert.
Popup {
    id: popup
    objectName: "alertPage"
    Component.onCompleted: contentItem.parent.Accessible.name = qsTr("Alerts")
    modal: true
    anchors.centerIn: parent
    width: Math.min(parent.width * 0.95, 720)
    height: Math.min(parent.height * 0.9, implicitHeight)
    background: Rectangle { color: Theme.surface; radius: Theme.radius; RealPaint {} }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Alerts")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(22)
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            AppButton {
                objectName: "alertPageDone"
                text: qsTr("Done")
                onClicked: popup.close()
            }
        }
        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: contentHeight
            contentWidth: width
            contentHeight: setup.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
            // Built only when it is opened: a start costs nothing.
            Loader {
                id: setup
                width: flick.width - 12
                active: popup.visible
                sourceComponent: AlertSetup {}
            }
        }
    }
}
