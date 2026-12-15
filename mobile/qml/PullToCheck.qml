import QtQuick
import QtQuick.Controls
import AetherMobile

// Roadmap 403 (Ian Gilchrist VK1HF, following every beta: "maybe a scroll
// down refresh like a web page ... don't want to clutter that new simple
// interface"): a pull down on a radio list asks GitHub for a new version at
// once. Nothing on the page until the list is pulled: then a line at the
// list's top says what letting go does, and after it the check and its
// result for a moment. Only where the app looks for its own updates (the
// GitHub APK and the Linux AppImage; TestFlight and the stores update
// theirs). Put it over the list: parent: the list (or its ScrollView), flick:
// the Flickable that is pulled.
Rectangle {
    id: hint
    objectName: "pullToCheck"
    property Flickable flick
    readonly property real need: Theme.touchTarget * 1.4
    readonly property real pulled: flick ? Math.max(0, -flick.contentY - flick.topMargin) : 0
    property bool asked: false
    readonly property bool checking: Engine.updateChecking && asked
    visible: Engine.updateCheckBuilt && (pulled > 6 || checking || resultShown.running)
    anchors.left: parent ? parent.left : undefined
    anchors.right: parent ? parent.right : undefined
    anchors.top: parent ? parent.top : undefined
    height: line.implicitHeight + Theme.spacing
    z: 5
    // Over the list's first row while it checks and shows the result.
    color: checking || resultShown.running ? Theme.background : "transparent"
    Label {
        id: line
        anchors.centerIn: parent
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: hint.checking ? qsTr("Checking for a new version…")
            : resultShown.running ? Engine.updateStatus
            : hint.pulled >= hint.need ? qsTr("Let go to check for a new version")
            : qsTr("Pull down to check for a new version")
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
    }

    Connections {
        target: hint.flick
        enabled: Engine.updateCheckBuilt
        function onDragEnded() {
            if (hint.pulled >= hint.need) {
                console.info("update check: asked by a pull down")
                hint.asked = true
                Engine.checkForUpdateNow()
            }
        }
    }
    Connections {
        target: Engine
        function onUpdateChanged() {
            if (hint.asked && !Engine.updateChecking) {
                hint.asked = false
                resultShown.restart()
            }
        }
    }
    // The result stays a moment, then the line goes.
    Timer { id: resultShown; interval: 6000 }
}
