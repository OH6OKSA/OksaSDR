import QtQuick
import QtQuick.Controls
import AetherMobile

// A field whose text can be longer than the field (roadmap 573, Stefan
// DF6VI: on an iPad a finger could not reach the text's beginning, and
// emptying it took a long press on the keyboard's delete key). A finger drawn
// along it moves the cursor, and at an end the text goes on scrolling; × at
// its right empties it.
AppTextField {
    id: field
    // Room at the right for something else inside the field (Paste).
    property real rightRoom: 0
    readonly property bool clearShown: enabled && !readOnly && text.length + preeditText.length > 0
    rightPadding: rightRoom + (clearShown ? clearHit.width : rightRoom > 0 ? 0 : leftPadding)

    // As if the user had deleted it all: the field is in use after it, so
    // that what listens to its edits or to its end hears of it.
    function clearByHand() {
        forceActiveFocus()
        Qt.inputMethod.reset()
        clear()
        textEdited()
    }

    Item {
        id: clearHit
        objectName: field.objectName.length > 0 ? field.objectName + "Clear" : ""
        visible: field.clearShown
        z: 1
        anchors.right: parent.right
        anchors.rightMargin: field.rightRoom
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 40
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Empty the field")
        Accessible.onPressAction: field.clearByHand()
        Rectangle {
            anchors.centerIn: parent
            width: 22
            height: 22
            radius: 11
            color: Theme.textDim
            Text {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -1
                text: "×"
                font.pixelSize: 19
                font.bold: true
                color: Theme.surface
                Accessible.ignored: true
            }
        }
        TapHandler { onTapped: field.clearByHand() }
    }

    DragHandler {
        id: pull
        target: null
        acceptedDevices: PointerDevice.TouchScreen
        yAxis.enabled: false
        enabled: field.activeFocus && field.contentWidth > field.width - field.leftPadding - field.rightPadding
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        // -1 / 1 while the finger is at the left / right end, 0 between them.
        property int end: 0
        function follow(x) {
            end = x < field.leftPadding + 14 ? -1 : x > field.width - field.rightPadding - 14 ? 1 : 0
            if (end === 0) {
                field.cursorPosition = field.positionAt(x - field.leftPadding, field.height / 2)
            }
        }
        onCentroidChanged: if (active) follow(centroid.position.x)
        onActiveChanged: if (!active) end = 0
    }
    Timer {
        interval: 45
        repeat: true
        running: pull.active && pull.end !== 0
        onTriggered: field.cursorPosition = Math.max(0, Math.min(field.length, field.cursorPosition + pull.end))
    }
}
