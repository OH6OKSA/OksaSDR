import QtQuick
import QtQuick.Controls
import AetherMobile

// A hardware keyboard on the operating page, the tablet's and the phone's
// alike (the phone page took only the CW paddle keys): the CW paddles,
// arrows tune (up / down ten steps, Shift ten times as far), + / − zoom,
// F frequency entry, T TUNE (Shift+T two tones), A an ATU tune, F1–F12 the CW
// memories, Digi macros or voice macros
// (⌘1–⌘9 and ⌘0 too, Ctrl on Android and a PC keyboard: an iPad's Magic
// Keyboard has no F-keys), Esc stops them, Space PTT (unless switched off in
// Setup › Transmit, and never with a screen reader's keys held: roadmap 209).
// The page forwards its key events and focus changes; the
// keyboard focus returns to the page whenever a control took it.
Item {
    id: keys
    visible: false
    // The page, its frequency dialog, controls drawer and macros panel
    // (which stay open while operating: they do not keep the keyboard).
    property Item page
    property var freqDialog
    property var drawer
    property var macros
    property bool spacePtt: false
    // Roadmap 600: the Controls drawer takes the keyboard as it opens, and a
    // control in it (a slider by the mouse) for a moment, while Space is held
    // to talk. The transmission goes on; where Space is let go then, the
    // page's own key event never comes, so the engine tells of every release
    // of Space, and of the window losing the keyboard.
    readonly property bool inDrawer: {
        const w = page ? page.Window.window : null
        const f = w ? w.activeFocusItem : null
        if (!f || f.cursorPosition !== undefined || !drawer || !drawer.visible) return false
        // The drawer's own item, which has the keyboard at first, is around
        // its content.
        for (let it = f; it; it = it.parent) if (it === drawer.contentItem || it === drawer.contentItem.parent) return true
        return false
    }
    onInDrawerChanged: if (!inDrawer && spacePtt) Qt.callLater(endSpaceElsewhere)
    // From the drawer on to a dialog or a text field: let go, as from the page.
    function endSpaceElsewhere() {
        if (!keys.spacePtt || keys.inDrawer || (keys.page && keys.page.activeFocus)) return
        keys.spacePtt = false
        Engine.setPtt(false, "page lost keyboard focus")
    }
    // The same for an iPad's keyboard, whose Space the engine keys itself.
    Binding { target: Engine; property: "keyboardInDrawer"; value: keys.inDrawer }
    Connections {
        target: Engine
        function onSpaceReleased() {
            if (!keys.spacePtt) return
            keys.spacePtt = false
            Engine.setPtt(false, "space released")
        }
    }
    // A Space down that was not PTT: its release lets nothing go.
    property bool spaceNotPtt: false

    CwKeyboardPaddles { id: paddles }
    // Frequency entry from an own key or a MIDI button (roadmap 210).
    Connections {
        target: Engine
        function onFrequencyEntryRequested() { if (keys.freqDialog) keys.freqDialog.open() }
    }


    function press(event) {
        // While an own layout is edited nothing tunes or keys (roadmap 113).
        if (page && page.layoutEditing) return false
        // Any key ends a repeating macro (an F-key then starts its own).
        if (!event.isAutoRepeat) Engine.cancelMacroRepeat("a key")
        // Esc closes the popup opened last (a chooser, Radio Setup, the
        // Controls drawer: Engine.closeTopPopup, as the page keeps the
        // keyboard while they are open), and still stops the keyers below
        // (Engine.operateKey): it is the key that ends a transmission, so a
        // popup open does not take that from it.
        if (event.key === Qt.Key_Escape && !event.isAutoRepeat) {
            // Asking what the controls do (WhatIsThis) ends first.
            if (Theme.asking) Theme.asking = false
            else Engine.closeTopPopup()
        }
        if (paddles.handlePress(event)) {
            return true
        }
        if (event.isAutoRepeat && event.key === Qt.Key_Space) {
            return true
        }
        // CW memories M1-M12 and abort, as the desktop's CWX F-keys and Esc:
        // CW modes send the CW memories, RTTY and PSK the Digi tab's macros
        // (F1-F8, as fldigi's F-keys), voice modes the voice keyer; Esc
        // stops them (the Log tab's fields take the same, roadmap 90).
        if (Engine.operateKey(event.key, event.modifiers, event.isAutoRepeat)) {
            return true
        }
        const mult = (event.modifiers & Qt.ShiftModifier) ? 10 : 1
        switch (event.key) {
        case Qt.Key_Left: Engine.tuneBySteps(-mult); break
        case Qt.Key_Right: Engine.tuneBySteps(mult); break
        case Qt.Key_Down: Engine.tuneBySteps(-10 * mult); break
        case Qt.Key_Up: Engine.tuneBySteps(10 * mult); break
        case Qt.Key_Plus:
        case Qt.Key_Equal: Engine.zoom(0.5); break
        case Qt.Key_Minus: Engine.zoom(2.0); break
        case Qt.Key_F: if (keys.freqDialog) keys.freqDialog.open(); break
        // TUNE on / off, Shift+T with two tones, A an ATU tune cycle
        // (a Ulanzi dial's keys on a Mac through Ulanzi Studio, Christoph
        // DM5HF); a held key does not toggle again.
        case Qt.Key_T:
            // Switched off in Setup › Transmit (roadmap 227): nothing keys.
            if (!Engine.letterKeysTx) break
            if (!event.isAutoRepeat) {
                if (event.modifiers & Qt.ShiftModifier) Engine.toggleTwoToneTune()
                else Engine.toggleTune()
            }
            break
        case Qt.Key_A: if (!event.isAutoRepeat && Engine.letterKeysTx) Engine.atuTune(); break
        case Qt.Key_Space:
            // iOS: GameController keys Space itself (keyboardOnPage).
            if (Engine.nativeKeyboardSides) break
            // Switched off in Setup › Transmit, or pressed with a screen
            // reader's keys or the system's (Control and Option together,
            // or Command): Space keys nothing (roadmap 209).
            if (!Engine.spaceIsPtt || Engine.spaceHeldBack(event.modifiers)) {
                keys.spaceNotPtt = true
                Engine.noteSpaceNotPtt(!Engine.spaceIsPtt)
                break
            }
            if (Engine.pttToggle && !Engine.cwMode) {
                Engine.togglePtt()
                break
            }
            keys.spacePtt = true
            Engine.setPtt(true)
            break
        default: return false
        }
        return true
    }

    function release(event) {
        if (paddles.handleRelease(event)) {
            return true
        }
        if (event.key === Qt.Key_Space && Engine.nativeKeyboardSides) {
            return true
        }
        if (event.key === Qt.Key_Space && !event.isAutoRepeat) {
            if (keys.spaceNotPtt) {
                keys.spaceNotPtt = false
                return true
            }
            keys.spacePtt = false
            Engine.setPtt(false, "space released")
            return true
        }
        return false
    }

    function pageFocusChanged(active) {
        if (!active) paddles.releaseAll()
        if (paddles.active) Engine.logKeyboardPaddles("page keyboard focus " + (active ? "in" : "out"))
        if (!active && keys.spacePtt && !keys.inDrawer) {
            keys.spacePtt = false
            Engine.setPtt(false, "page lost keyboard focus")
        }
    }

    // Keyboard focus returns to the page whenever a control (a slider, a
    // switch, a popup that closed) took it, so Space and the arrows keep
    // working; text entry and the digit dialogs keep it. An open popup (a
    // ComboBox list, a dialog) keeps it too: taking focus from a ComboBox's
    // list closed it before a choice could be made.
    function popupOpen() {
        const kids = keys.page && keys.page.Overlay.overlay ? keys.page.Overlay.overlay.children : []
        // A spot alert's popup (roadmap 222) is no such popup: it takes no
        // keys, and it can stay on the screen for long.
        const win = keys.page ? keys.page.Window.window : null
        const alert = win && win.alertPopup ? win.alertPopup : null
        for (let i = 0; i < kids.length; ++i) {
            // A popup being closed can leave an empty place for a moment.
            if (!kids[i] || !kids[i].visible) continue
            if (alert && keys.within(alert, kids[i])) continue
            // Nor is the box that tells what a control does.
            if (kids[i].objectName === "whatLayer") continue
            if (!keys.within(keys.drawer, kids[i]) && !keys.within(keys.macros, kids[i])) return true
        }
        return false
    }
    // True if this overlay child holds the popup's content.
    function within(popup, kid) {
        for (let it = popup ? popup.contentItem : null; it; it = it.parent) {
            if (it === kid) return true
        }
        return false
    }
    function keepsKeyboard(item) {
        return keys.popupOpen()
            || (item !== null && (item.cursorPosition !== undefined || item.keepsKeyboard === true))
    }
    function giveBack() {
        const p = keys.page
        const now = p.Window.window ? p.Window.window.activeFocusItem : null
        if (p.visible && now !== p && !keys.keepsKeyboard(now)) {
            // Inside the page every focus scope between the control and the
            // page is let go too (the pinned panel's scroll view, a section's
            // Loader): the page's forceActiveFocus otherwise hands the focus
            // down that chain again, to the scroll view, and only another
            // round gave it to the page.
            let inPage = false
            for (let it = now; it; it = it.parent) {
                if (it === p) {
                    inPage = true
                    break
                }
            }
            if (inPage) {
                for (let it = now; it !== p; it = it.parent) it.focus = false
            } else if (now) {
                now.focus = false
            }
            p.forceActiveFocus()
        }
    }
    Connections {
        target: keys.page ? keys.page.Window.window : null
        function onActiveFocusItemChanged() {
            const p = keys.page
            const item = p.Window.window ? p.Window.window.activeFocusItem : null
            // The page itself, not p.activeFocus: that is true for a control
            // inside the page too (the tablet's pinned panel), and a slider
            // there kept the keys (build 149 on an iPad: Space and the
            // arrows went to an EQ band).
            if (!p.visible || item === p || keys.keepsKeyboard(item)) {
                return
            }
            Qt.callLater(keys.giveBack)
        }
    }
    // A ComboBox keeps the focus when its list closes, which changes no
    // focus item, so nothing above runs: Space then opened the list again.
    // Looked at again while anything but the page has the keyboard.
    Timer {
        interval: 300
        repeat: true
        running: !!keys.page && keys.page.visible && !!keys.page.Window.window
                 && keys.page.Window.activeFocusItem !== keys.page
        onTriggered: keys.giveBack()
    }
}
