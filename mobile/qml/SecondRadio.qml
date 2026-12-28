import QtQuick
import QtQuick.Controls
import AetherMobile

// Roadmap 413 (a): the second radio's page. A QML engine of its own makes it,
// whose Engine is the second radio's, and TwoRadios lays it in the first one's
// window, in the place of the first radio's page (Main.qml's Loader); one of
// the two shows at a time. Until the second radio is connected there is
// nothing here but the questions a connect may ask.
Item {
    id: second
    objectName: "secondRadio"
    readonly property bool up: Engine.connectionState === "connected"

    // As Main.qml's: the room the page has inside the device's bars.
    readonly property real insideWidth: width - SafeArea.margins.left - SafeArea.margins.right
    readonly property real insideHeight: height - SafeArea.margins.top - SafeArea.margins.bottom
    // The on-screen keyboard's share, which TwoRadios keeps from the page.
    property real keyboardLift: 0
    Binding { target: Theme; property: "windowWidth"; value: second.insideWidth }
    Binding { target: Theme; property: "windowHeight"; value: second.insideHeight }
    Binding { target: Theme; property: "classHeight"; value: second.insideHeight + second.keyboardLift }
    // Settled, as Main.qml's pagePhone: a turning phone passes a square window.
    property bool pagePhone: Theme.phoneLayout
    readonly property bool phoneSized: Theme.phoneLayout
    Component.onCompleted: pagePhone = phoneSized
    onPhoneSizedChanged: Qt.callLater(() => { second.pagePhone = second.phoneSized })

    Loader {
        id: pages
        anchors.fill: parent
        focus: true
        sourceComponent: !second.up ? null : second.pagePhone ? phoneOperatePage : operatePage
    }
    Component { id: operatePage; OperatePage {} }
    Component { id: phoneOperatePage; PhoneOperatePage {} }

    // Refusals and errors to a screen reader, as Main.qml's for the first radio.
    readonly property string lastError: Engine.lastError
    onLastErrorChanged: if (lastError.length > 0) Accessible.announce(lastError)

    CertificateDialog {}
    StationConflictDialog {}
}
