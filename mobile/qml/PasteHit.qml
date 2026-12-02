import QtQuick
import QtQuick.Controls
import AetherMobile

// "Paste" inside a text field, at its right (roadmap 266): the clipboard's
// text into the field with one tap. On a Mac the iPad app's fields took no
// paste at all (Cmd+V and Edit › Paste go to the system's text responder,
// which the app's fields do not use there: their keys come as key events,
// MacTextKeys), and a key copied from a logbook's web page is long to type.
// A child of the field, so a press on it keeps the field (TextFocusRelease).
Item {
    id: ph
    // The field it pastes into: its parent by default.
    property Item field: parent
    width: label.implicitWidth + 16
    height: field ? field.height : 0
    visible: field && field.enabled
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Paste")
    Accessible.description: qsTr("Pastes the clipboard's text into the field")
    Accessible.onPressAction: ph.paste()

    function paste() {
        if (!field) return
        field.forceActiveFocus()
        field.paste()
    }

    Label {
        id: label
        anchors.centerIn: parent
        text: qsTr("Paste")
        color: Theme.accent
        font.pixelSize: Math.round((ph.field ? ph.field.font.pixelSize : Theme.px(15)) * 0.85)
        Accessible.ignored: true
    }
    TapHandler { onTapped: ph.paste() }
}
