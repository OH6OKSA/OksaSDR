import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The simple start page's ⋯ (Ian Gilchrist VK1HF): everything the full
// radio list has, out of sight until asked for. A sheet from the bottom.
Drawer {
    id: sheet
    edge: Qt.BottomEdge
    width: parent ? parent.width : 400
    height: Math.min(column.implicitHeight + 3 * Theme.spacing + 16, parent ? parent.height * 0.9 : 800)
    dim: true
    background: Rectangle { color: Theme.surface; radius: 22; Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 22; color: Theme.surface } }

    signal allRadios()
    signal editRadios()
    signal checkConnection()
    signal openLog()
    signal openSupport()
    signal openAlerts()
    onAboutToShow: rows.contentY = 0

    component Heading: Label {
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        font.letterSpacing: 1
        Accessible.role: Accessible.Heading
        Layout.leftMargin: 2 * Theme.spacing
        Layout.topMargin: Theme.spacing / 2
    }
    component Item_: ItemDelegate {
        id: entry
        property string label
        property string note
        Layout.fillWidth: true
        implicitHeight: Theme.touchTarget + 8
        leftPadding: 2 * Theme.spacing
        rightPadding: 2 * Theme.spacing
        Accessible.name: note.length > 0 ? label + ", " + note : label
        background: Rectangle { color: entry.down ? Theme.surfaceRaised : "transparent"; radius: 10 }
        contentItem: RowLayout {
            Label { text: entry.label; color: Theme.text; font.pixelSize: Theme.px(18); Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: entry.note; visible: text.length > 0; color: Theme.textDim; font.pixelSize: Theme.px(14) }
        }
    }

    // Roadmap 551: on a phone on its side the sheet is lower than its rows, and
    // HELP was out of reach below the edge: the rows scroll.
    Flickable {
        id: rows
        objectName: "startMenuRows"
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 2 * Theme.spacing
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        clip: true
        ScrollBar.vertical: ScrollBar { policy: rows.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
    ColumnLayout {
        id: column
        x: Theme.spacing
        y: Theme.spacing
        width: rows.width - 2 * Theme.spacing
        spacing: 0
        Rectangle { Layout.alignment: Qt.AlignHCenter; implicitWidth: 40; implicitHeight: 4; radius: 2; color: Theme.textDim; opacity: 0.6; Layout.bottomMargin: Theme.spacing }

        Heading { text: qsTr("RADIOS") }
        Item_ {
            objectName: "menuAllRadios"
            label: qsTr("All radios")
            note: Engine.smartLinkAccounts.length > 1 ? qsTr("%1 accounts").arg(Engine.smartLinkAccounts.length) : ""
            onClicked: { sheet.close(); sheet.allRadios() }
        }
        Item_ { label: qsTr("Connect by IP address"); onClicked: { sheet.close(); sheet.allRadios() } }
        Item_ { objectName: "menuEditRadios"; label: qsTr("Edit my radios"); onClicked: { sheet.close(); sheet.editRadios() } }
        Item_ {
            label: qsTr("Demo radio")
            note: Engine.showDemoRadio ? qsTr("shown") : qsTr("hidden")
            onClicked: { Engine.showDemoRadio = !Engine.showDemoRadio; if (Engine.showDemoRadio) { sheet.close(); sheet.allRadios() } }
        }

        Rectangle { Layout.fillWidth: true; Layout.margins: Theme.spacing; implicitHeight: 1; color: Theme.surfaceRaised }
        Heading { text: qsTr("SMARTLINK") }
        Item_ {
            label: qsTr("Accounts")
            note: Engine.smartLinkAccounts.map(a => (a.label || "").split(" ")[0]).join(", ")
            onClicked: { sheet.close(); sheet.allRadios() }
        }

        Item_ { objectName: "menuAlerts"; label: qsTr("Alerts"); onClicked: { sheet.close(); sheet.openAlerts() } }

        Rectangle { Layout.fillWidth: true; Layout.margins: Theme.spacing; implicitHeight: 1; color: Theme.surfaceRaised }
        Heading { text: qsTr("HELP") }
        Item_ { label: qsTr("Check the connection"); onClicked: { sheet.close(); sheet.checkConnection() } }
        Item_ { objectName: "menuSupport"; label: qsTr("Ask the support"); onClicked: { sheet.close(); sheet.openSupport() } }
        Item_ { label: qsTr("Log"); onClicked: { sheet.close(); sheet.openLog() } }
        Item_ {
            label: qsTr("Manual")
            note: "v" + Engine.appVersion
            onClicked: { sheet.close(); Qt.openUrlExternally(Engine.manualUrl) }
        }
        // Roadmap 549: Google Play and the App Store ask for it in the app.
        Item_ { objectName: "menuPrivacy"; label: qsTr("Privacy policy"); onClicked: { sheet.close(); Qt.openUrlExternally(Engine.privacyUrl) } }
    }
    }
}
