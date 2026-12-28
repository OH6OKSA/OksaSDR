import QtQuick
import QtQuick.Controls
import AetherMobile

// Hold-to-talk PTT; the straight key (KEY) in CW modes; the tune carrier's
// off switch while tuning. One component for the page and the controls
// drawer, which carries its own copy at the bottom so the button is never
// covered.
AppButton {
    id: ptt
    property int fontPx: 32
    // The radio it keys: with two radios (roadmap 413 a) the one whose slice
    // has the red TX, from either page; else this one.
    readonly property var tx: Engine.txRadio || Engine
    // A press here keeps the text field typed in and its on-screen keyboard
    // (TextFocusRelease; roadmap 142): call while logging, then go on typing.
    readonly property bool keepsTextFocus: true
    // Stays enabled while held: disabling a pressed button cancels the
    // press, which would unkey mid-transmission.
    readonly property bool keyMode: ptt.tx.cwMode && !ptt.tx.tuning
    // Tap on, tap off (TX tab), voice only; the straight key always holds.
    readonly property bool toggleMode: Engine.pttToggle && !keyMode && !ptt.tx.tuning
    // CW paddles (CW tab > Key): dit and dah side by side over the button,
    // each its own touch so both can be held (iambic squeeze).
    readonly property bool paddleMode: keyMode && ptt.tx.cwPaddles
    // "left" or "right": this button is one paddle only, and the page puts
    // the other where the other thumb is (a phone: one at each edge, the
    // Controls button between); both halves share paddleState (dit, dah).
    property string paddleSide: "both"
    property QtObject paddleState: null
    // FT8 / FT4 decoding keys the radio itself: the pages hide PTT then, so
    // the display gets the room (Halt TX is on the Digi tab). RADE is voice
    // and keeps it, and so does a TX slice in a voice mode while decoding is
    // on (Engine.digiOwnsTx: it had no PTT at all).
    // Roadmap 342 (Dean Landis II N7VBN): also whenever the transmit slice
    // is in DIGU / DIGL with nothing there to key by PTT (a voice PTT is
    // refused there); RTTY and PSK in DIGU keep the row for their Macros.
    readonly property bool digiHidden: !ptt.tx.rade
                                       && (ptt.tx.digiOwnsTx || (ptt.tx.txSliceInDigu && !ptt.tx.textModeActive))
    // Put away on a phone by the operator's choice (roadmap 565, Torsten
    // Ernst; Setup > App > PTT > Hidden): for listening, and for those who
    // key by a foot switch, VOX or a key. All of those key as before. The CW
    // paddles are a choice of their own and stay.
    readonly property bool putAway: Theme.phoneLayout && Engine.pttPlace === "hidden" && !paddleMode
    // The phone page's rows go by this: its button's room is the waterfall's.
    readonly property bool away: digiHidden || putAway
    // A finger is on it: the button itself or one of its paddles (the side
    // drawer's copy stays while held, OperatePage).
    readonly property bool held: pressed || paddles.dit || paddles.dah || skirt.pressed
    // Room to press under the button, not drawn (pt). For a button right
    // above the on-screen keyboard: on the user's iPad in landscape (build
    // 213) 14 of 30 presses meant for PTT came in 0-24 pt under its edge
    // (y 483-507 for a button at 417-483), which keyed nothing, let the Log
    // tab's field go and put the keyboard away. A press there keys as one
    // on the button; nothing else is under it but the keyboard.
    property real touchBelow: 0
    // Transmit lock (TX tab, Larry Averbeck): in standby the button says SB
    // and a second's hold arms it (nothing is sent); armed, the time left
    // shows under the label as OA m:ss.
    readonly property bool txStandby: ptt.tx.txLocked && !ptt.tx.tuning
    property bool arming: false
    function armedLeft() {
        const s = ptt.tx.txArmedSeconds
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }
    enabled: (keyMode ? ptt.tx.cwKeyAvailable : ptt.tx.pttAvailable) || ptt.tx.tuning || pressed || skirt.pressed
    text: ptt.tx.tuning ? qsTr("TUNE") : txStandby ? qsTr("SB")
          : keyMode ? (ptt.tx.cwKeyDown ? qsTr("KEY ●") : qsTr("KEY"))
          : ptt.tx.pttLatched ? qsTr("TX ■") : ptt.tx.transmitting ? qsTr("TX") : qsTr("PTT")
    focusPolicy: Qt.NoFocus
    font.pixelSize: fontPx
    font.bold: true
    // In words for a screen reader (its double tap and hold keys, as a
    // finger's hold does).
    Accessible.name: ptt.tx.tuning ? qsTr("Tune, transmitting") : txStandby ? qsTr("Transmit locked, standby")
                     : keyMode ? qsTr("CW key")
                     : ptt.tx.pttLatched ? qsTr("Transmitting, tap to stop") : ptt.tx.transmitting ? qsTr("Transmitting")
                     : qsTr("Push to talk")
    Accessible.description: txStandby ? qsTr("Hold for a second to unlock transmitting")
                            : toggleMode ? qsTr("Tap to transmit, tap again to stop")
                            : qsTr("Double tap and hold to transmit")
    // A screen reader's double tap is Qt's click(): press and release at
    // once. Through onPressed / onReleased that keyed the radio for no time
    // at all (PTT down and up in one go, a dit on the CW key) and could never
    // arm the transmit lock, whose hold it cut to nothing. So the double tap
    // does what a tap means where a tap is meant (stop the tune carrier,
    // switch in Tap on / off) and nothing where a hold is (Hold to talk, the
    // key, standby): those are keyed by the screen reader's double tap and
    // hold, which passes a real touch through and keys as a finger's hold.
    Accessible.onPressAction: {
        if (!ptt.enabled || ptt.paddleMode)
            return
        if (ptt.tx.tuning)
            ptt.tx.stopTransmit("PTT (screen reader) during tune")
        else if (ptt.toggleMode && !ptt.txStandby)
            ptt.tx.togglePtt()
    }
    // Ready, unavailable and transmitting must look different at a glance:
    // ready has a bright border and label, unavailable is dim.
    contentItem: Item {
        Accessible.ignored: true
        visible: !ptt.paddleMode || !ptt.enabled || ptt.txStandby
        implicitHeight: label.implicitHeight + (lockLine.visible ? lockLine.implicitHeight : 0)
        Column {
            anchors.centerIn: parent
            Text {
                id: label
                anchors.horizontalCenter: parent.horizontalCenter
                text: ptt.text
                font: ptt.font
                color: ptt.txStandby ? Theme.textDim : ptt.enabled ? "white" : Theme.textDim
                opacity: ptt.enabled ? 1.0 : 0.5
            }
            Text {
                id: lockLine
                anchors.horizontalCenter: parent.horizontalCenter
                visible: (ptt.tx.txLock || ptt.txStandby) && !ptt.tx.tuning && ptt.enabled
                text: ptt.txStandby ? qsTr("hold to unlock") : qsTr("OA %1").arg(ptt.armedLeft())
                font.pixelSize: Math.max(11, ptt.fontPx * 0.4)
                color: ptt.txStandby ? Theme.textDim : "white"
                // While transmitting the face is the transmit red, on which this
                // small white text was 3.91 : 1: a darker red behind the time
                // alone makes it 6.50 (roadmap 230).
                Rectangle {
                    z: -1
                    visible: (ptt.tx.transmitting || ptt.tx.cwKeyDown) && !ptt.txStandby
                    anchors.centerIn: parent
                    width: parent.implicitWidth + 8
                    height: parent.implicitHeight + 2
                    radius: 3
                    color: "#b3262b"
                }
            }
        }
    }
    background: Rectangle {
        radius: Theme.radius
        // The paddles draw their own faces.
        opacity: ptt.paddleMode && ptt.enabled ? 0 : 1
        color: ptt.tx.transmitting || ptt.tx.tuning || ptt.tx.cwKeyDown ? Theme.transmit
             : ptt.enabled && !ptt.txStandby ? Theme.pttReady : Theme.surface
        border.width: Theme.rim ? 0 : ptt.tx.transmitting ? 3 : ptt.enabled && !ptt.txStandby ? 2 : 1
        border.color: ptt.tx.transmitting ? "white"
                    : ptt.enabled && !ptt.txStandby ? Theme.transmit : Theme.surfaceRaised
        RealLight {
            pic: (Theme.rim ? "rim" : "key") + (ptt.tx.transmitting || ptt.tx.tuning || ptt.tx.cwKeyDown ? "-lit" : ptt.pressed ? "-down" : "-up")
            pad: Theme.rim ? 8 : 6
            edge: Theme.rim ? 44 : 40
        }
    }
    // Hold to transmit; release (or losing the touch) always unkeys. While
    // the tune carrier is on, PTT is its off switch.
    // In tap on/off mode a press switches and the release does nothing.
    // A tap felt on press and release, voice only: the straight key and the
    // paddles key too fast for it.
    // y: the press down from the button's top edge, for the log (not the
    // straight key's, which keys every dit).
    function pressAction(y) {
        if (!keyMode)
            Engine.notePttPress(y, height, touchBelow)
        if (txStandby) {
            arming = true
            ptt.tx.armHold(true)
            return
        }
        if (paddleMode) return
        if (!keyMode) Engine.haptic("press")
        if (ptt.tx.tuning) ptt.tx.stopTransmit("PTT pressed during tune")
        else if (keyMode) ptt.tx.setCwKey(true)
        else if (toggleMode) ptt.tx.togglePtt()
        else ptt.tx.setPtt(true)
    }
    function releaseAction() {
        if (arming) {
            arming = false
            ptt.tx.armHold(false)
            return
        }
        if (paddleMode) return
        if (keyMode) ptt.tx.setCwKey(false, "key released")
        else if (!toggleMode) {
            Engine.haptic("release")
            ptt.tx.setPtt(false, "button released")
        }
    }
    function cancelAction() {
        if (arming) {
            arming = false
            ptt.tx.armHold(false)
            return
        }
        if (paddleMode) return
        if (keyMode) ptt.tx.setCwKey(false, "touch cancelled by the system")
        else if (!toggleMode) ptt.tx.setPtt(false, "touch cancelled by the system")
    }
    onPressed: pressAction(pressY)
    onReleased: releaseAction()
    onCanceled: cancelAction()
    // The room under the button (touchBelow): the same press, release and
    // cancel as the button's own, and held as long as the finger is down
    // wherever it rolls. Not for the paddles, which have their own touches.
    // While the button cannot key it takes nothing, as the button itself.
    MouseArea {
        id: skirt
        objectName: "pttTouchBelow"
        y: ptt.height
        width: ptt.width
        height: ptt.touchBelow
        visible: ptt.touchBelow > 0
        enabled: !ptt.paddleMode
        onPressed: (mouse) => ptt.pressAction(ptt.height + mouse.y)
        onReleased: ptt.releaseAction()
        onCanceled: ptt.cancelAction()
    }

    Item {
        id: paddles
        visible: ptt.paddleMode && ptt.enabled && !ptt.txStandby
        anchors.fill: parent
        z: 2
        // The keyer swaps the paddles itself (the radio's setting): the left
        // pad is always the "dit" input; only its label follows the swap.
        readonly property bool swapped: ptt.tx.cwSwapPaddles
        readonly property bool dit: leftPad.visible && leftPad.tap.pressed
        readonly property bool dah: rightPad.visible && rightPad.tap.pressed
        function report() {
            if (ptt.paddleState) {
                if (ptt.paddleSide !== "right") ptt.paddleState.dit = dit
                if (ptt.paddleSide !== "left") ptt.paddleState.dah = dah
            } else {
                ptt.tx.setCwPaddleState(dit, dah)
            }
        }
        onDitChanged: report()
        onDahChanged: report()
        // Hidden or disabled with a paddle down: let go.
        onVisibleChanged: if (!visible) report()
        component Pad: Rectangle {
            id: pad
            property alias tap: padTap
            property string symbol
            property string name
            radius: Theme.radius
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Paddle, %1").arg(pad.name)
            color: padTap.pressed ? Theme.transmit : Theme.pttReady
            border.width: 2
            border.color: padTap.pressed ? "white" : Theme.transmit
            Column {
                anchors.centerIn: parent
                Text {
                    Accessible.ignored: true
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: pad.symbol
                    color: "white"
                    font.pixelSize: ptt.fontPx * 1.3
                    font.bold: true
                }
                Text {
                    Accessible.ignored: true
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: pad.name
                    color: "white"
                    opacity: 0.8
                    font.pixelSize: Math.max(11, ptt.fontPx * 0.4)
                }
            }
            // Pressed while the finger stays on it; sliding off lets go.
            TapHandler { id: padTap; gesturePolicy: TapHandler.WithinBounds }
        }
        Row {
            anchors.fill: parent
            spacing: 4
            Pad {
                id: leftPad
                visible: ptt.paddleSide !== "right"
                width: ptt.paddleSide === "both" ? (parent.width - 4) / 2 : parent.width
                height: parent.height
                symbol: paddles.swapped ? "–" : "•"
                name: paddles.swapped ? qsTr("dah") : qsTr("dit")
            }
            Pad {
                id: rightPad
                visible: ptt.paddleSide !== "left"
                width: ptt.paddleSide === "both" ? (parent.width - 4) / 2 : parent.width
                height: parent.height
                symbol: paddles.swapped ? "•" : "–"
                name: paddles.swapped ? qsTr("dit") : qsTr("dah")
            }
        }
    }
}
