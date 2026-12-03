import QtQuick
import QtQuick.Controls
import AetherMobile

// A held slice chip's menu: make it the TX slice, or close it. One for the
// main screen's chips and Big buttons'.
Menu {
    id: menu
    property var slice
    modal: true
    dim: false
    MenuItem {
        text: qsTr("Make TX slice")
        enabled: !!slice && !slice.tx
        onTriggered: Engine.makeTxSlice(slice.id)
    }
    // Roadmap 282: follow another slice by the offset between them now
    // (QO-100's TX slice following the receive slice), or stop.
    Instantiator {
        model: slice && !slice.follows ? Engine.slices.filter(s => s.id !== slice.id) : []
        delegate: MenuItem {
            required property var modelData
            objectName: "sliceFollow" + modelData.letter
            readonly property real khz: ((slice ? slice.frequency : 0) - modelData.frequency) * 1000
            text: qsTr("Follow %1 at %2 kHz").arg(modelData.letter)
                  .arg((khz >= 0 ? "+" : "−") + Math.abs(khz).toFixed(3))
            onTriggered: Engine.setSliceFollow(slice.id, modelData.id)
        }
        onObjectAdded: (index, object) => menu.insertItem(1 + index, object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }
    MenuItem {
        objectName: "sliceUnfollow" + (slice ? slice.letter : "")
        visible: !!slice && !!slice.follows
        height: visible ? implicitHeight : 0
        text: slice && slice.follows ? qsTr("Stop following slice %1").arg(slice.follows) : ""
        onTriggered: Engine.setSliceFollow(slice.id, -1)
    }
    MenuItem {
        objectName: "sliceClose" + (slice ? slice.letter : "")
        text: qsTr("Close slice")
        enabled: Engine.slices.length > 1
        onTriggered: Engine.removeSlice(slice.id)
    }
}
