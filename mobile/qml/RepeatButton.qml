import QtQuick
import AetherMobile

// A button that keeps stepping while held, faster the longer it is held:
// stepped(n) on the press (n = 0) and then on every repeat (n = 1, 2, ...).
// The host turns n into a step size (e.g. 10 Hz, then 50, then 100).
// Each step is felt as a tap (Engine.haptic).
AppButton {
    id: button
    signal stepped(int n)
    property int count: 0
    focusPolicy: Qt.NoFocus
    onStepped: Engine.haptic("step")
    onPressed: {
        count = 0
        stepped(0)
        repeat.interval = 400
        repeat.start()
    }
    onReleased: repeat.stop()
    onCanceled: repeat.stop()
    // Roadmap 363 (Ian Gilchrist VK1HF's log of beta 144: EVO's Bass climbed
    // back one step every 50 ms after he pulled the slider down): a release
    // that never reached the button left the repeat running. The repeat
    // lives only while the button is pressed, whatever ended the press.
    onPressedChanged: if (!pressed) repeat.stop()
    onEnabledChanged: if (!enabled) repeat.stop()
    onVisibleChanged: if (!visible) repeat.stop()
    Timer {
        id: repeat
        repeat: true
        onTriggered: {
            if (!button.pressed) {
                stop()
                return
            }
            button.count += 1
            // Start at 8 steps a second, reach 20 a second after ~1.5 s.
            interval = button.count < 12 ? 120 : 50
            button.stepped(button.count)
        }
    }
}
