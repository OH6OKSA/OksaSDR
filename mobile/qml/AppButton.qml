import QtQuick
import QtQuick.Controls

// The app's button: the Basic style's colours with rounded corners. One
// size everywhere (the band buttons'); only PTT and KEY are larger.
Button {
    id: control
    // Never takes the keyboard focus: a tapped button would otherwise catch
    // the Magic Keyboard's Space (pressing itself instead of PTT) and arrows.
    focusPolicy: Qt.NoFocus
    font.pixelSize: Theme.buttonFont
    leftPadding: 4
    rightPadding: 4
    // An amber frame: something keeps running from this button (a macro
    // that repeats), so it is never left on unseen.
    property bool warn: false
    // Lit only to stand out (the confirm button of a dialog, the worked
    // call to clear): checked is then a look, not a state, and is not said.
    property bool primary: false
    // A choice offered but not suggested (a mode the band plan does not use):
    // its label dim, the face as the others (roadmap 230).
    property bool muted: false
    // A checked face and label of its own (the amplifier's Operate red and
    // Standby green, roadmap 202); the theme's otherwise.
    property color faceOn: Theme.buttonFaceOn
    property color textOn: Theme.buttonTextOn
    // Its face while not checked (the KX3's grey keys in the real look), and
    // no face at all where another is drawn (the Maestro's keys there).
    property color faceUp: Theme.buttonFace
    property bool bare: false

    // What a screen reader says of the state: Qt gives a button's checked
    // to VoiceOver and TalkBack only when the button is checkable, and a
    // checkable AppButton would flip itself on a tap before onClicked (the
    // toggles here bind checked to the radio and read !checked). So the
    // checked look is told as selected: iOS (and the iPad app on a Mac) has
    // the Selected trait for it, which Qt sets from the selected state;
    // Android and Linux have no such state through Qt, so the word goes in
    // the description, which TalkBack reads after the name. A button that
    // sets its own description says its state there itself.
    Accessible.selected: control.checked && !control.primary
    Accessible.description: control.checked && !control.primary && Qt.platform.os !== "ios" ? qsTr("selected") : ""

    // Roadmap 427: in an own layout's block the label gets smaller to fit
    // the block before it is cut ("Mac…" on a narrower screen than the
    // layout's own); elsewhere (Classic) the text keeps its size.
    property bool fitText: false
    contentItem: Text {
        text: control.text
        font: control.font
        fontSizeMode: control.fitText ? Text.HorizontalFit : Text.FixedSize
        minimumPixelSize: Math.max(9, Math.round(control.font.pixelSize * 0.6))
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: control.checked ? control.textOn : control.muted ? Theme.buttonTextMuted : Theme.buttonText
        opacity: control.enabled ? 1.0 : 0.4
    }

    background: Rectangle {
        implicitWidth: Theme.buttonWidth
        implicitHeight: Theme.touchTarget
        radius: Theme.radius
        color: control.checked ? (control.down ? Theme.buttonFaceOnDown : control.faceOn)
             : control.down ? Theme.buttonFaceDown : control.faceUp
        opacity: control.enabled ? 1.0 : 0.5
        // A checked button in the lit style has a light edge (roadmap 230):
        // on and off differ by more than the face colour.
        border.width: control.warn ? 2 : control.checked && !Theme.real ? Theme.litEdgeWidth : 0
        border.color: control.warn ? Theme.warning : Theme.litEdge
        visible: !control.bare
        // The real look's light on it: an empty Loader, and nothing more on
        // every button of the app, in the simple look.
        Loader {
            anchors.fill: parent
            active: Theme.real
            source: "RealButtonLight.qml"
        }
    }
}
