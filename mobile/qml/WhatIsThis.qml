import QtQuick
import QtQuick.Controls
import AetherMobile

// "What does this do?" for every control (the user, 2026-12-28: "joku hover
// over ominaisuus kertoisi, mitä mikäkin tekee"). A resting mouse shows a box
// beside the control. A finger cannot rest over anything, so the ? button in
// Controls turns the app to asking: a tap then tells what the control does
// and does not press it, until ? or Done. One layer over the page for all of
// them: nothing is added to the controls themselves. The words: WhatTexts.qml,
// else what a screen reader says of the control.
Item {
    id: what
    objectName: "whatLayer"
    parent: Overlay.overlay
    anchors.fill: parent
    z: 1001
    // Only while it shows something: whoever looks for an open panel over the
    // page (the hints after the first connect, OperateKeys) would find this
    // layer there all the time (found by TnxQSO, issue 44).
    visible: Theme.asking || target !== null
    // Not a control itself (Engine.itemAt, the text fields' keyboard).
    property bool passesPresses: true
    property Item target: null
    property rect at: Qt.rect(0, 0, 0, 0)
    property string title: ""
    property string words: ""

    // The words, read into memory when the first box is asked for.
    Loader { id: texts; active: false; sourceComponent: Component { WhatTexts {} } }

    // What a control calls itself: the text on it, its label, and the name a
    // screen reader says.
    function wordsOf(item, says) {
        return [item.text, item.label, item.title, item.accessibleName, says.name].filter(w => typeof w === "string" && w.length > 0)
    }
    function pressable(item) { return typeof item.clicked === "function" || typeof item.tapped === "function" }
    // The name of the row an option belongs to ("Audio buffer: Normal"): a
    // text of the same row that has an explanation of its own.
    function rowWords(option) {
        for (let row = option.parent, up = 0; row && up < 4 && row.height <= 3 * Theme.touchTarget; row = row.parent, ++up) {
            const near = [...row.children]
            for (const c of row.children) if (c !== option && !pressable(c)) near.push(...c.children)
            for (const c of near) {
                if (c === option || !c.visible || pressable(c) || typeof c.text !== "string") continue
                const t = texts.item.of("", Engine.itemSays(c).file, [c.text])
                if (t) return t
            }
        }
        return null
    }
    // The control under the point: what a press there would meet.
    function under(x, y) {
        const p = what.mapToItem(null, x, y)
        return explain(Engine.itemAt(what, p.x, p.y))
    }
    // For the test tool (ShotPlan's whatall).
    function explained(item) {
        const t = explain(item)
        return t ? t.title + ": " + t.words : ""
    }
    // The nearest one up from the item that has an explanation.
    function explain(from) {
        texts.active = true
        let option = null
        for (let i = 0, item = from; i < 14 && item && item !== what.parent; ++i, item = item.parent) {
            // A resting mouse has the spot's own box (SpotBox).
            if (!Theme.asking && (item.objectName.indexOf("spot:") === 0 || item.objectName === "panadapter")) return null
            const says = Engine.itemSays(item)
            const words = wordsOf(item, says)
            const t = texts.item.of(item.objectName, says.file, words)
            if (t) return { item: around(item), title: t[0], words: t[1] }
            if (pressable(item) && !option) {
                option = item
                if (!texts.item.onlyState(says.description)) return { item: item, title: words[0] || "", words: says.description }
                const r = rowWords(item)
                if (r) return { item: item, title: r[0], words: r[1] }
            }
        }
        return null
    }
    // The word on a button: the frame goes round the button.
    function around(item) {
        while (!pressable(item) && item.parent && item.parent.width <= item.width + 48 && item.parent.height <= item.height + 40
               && item.parent.width >= item.width) item = item.parent
        return item
    }
    function show(x, y) {
        const t = under(x, y)
        if (!t) { hide(); return }
        // The lit ? again: out, as from any other lit button.
        if (Theme.asking && t.item.objectName.indexOf("whatIsThis") === 0) { Theme.asking = false; return }
        const p = t.item.mapToItem(what, 0, 0)
        at = Qt.rect(p.x, p.y, t.item.width, t.item.height)
        target = t.item
        title = t.title
        words = t.words
    }
    function hide() { target = null }
    // What only opens another view (a tab, Controls, Setup, the ⋯ menu, a
    // Close) works while asking too, or the other views' controls could not
    // be asked about (the user, 2026-12-29). A tab then tells what it holds;
    // true when something else opened, over which no box belongs.
    function openView(x, y) {
        const p = what.mapToItem(null, x, y)
        for (let i = 0, item = Engine.itemAt(what, p.x, p.y); i < 8 && item && item !== what.parent; ++i, item = item.parent) {
            if (typeof item.click !== "function") continue
            if (item.opensView !== true && item.text !== qsTr("Close")) return false
            hide()
            item.click()
            return item.tabIndex === undefined
        }
        return false
    }

    // The mouse and the presses, seen from the window: a pointer handler in
    // this layer would take them from the menus under it (PointerWatch.h).
    readonly property bool resting: !Theme.asking && Engine.mouseHints
    property point last: Qt.point(-1, -1)
    // Asking has just ended: the mouse is where Done was, not resting.
    property bool begins: false
    onRestingChanged: { begins = resting; if (!resting) rest.stop() }
    PointerWatch {
        window: what.Window.window
        onMoved: (x, y) => {
            Theme.mouseSeen = true
            if (!what.resting) return
            const p = what.mapFromItem(null, x, y)
            if (what.begins) { what.begins = false; what.last = p }
            if (p.x === what.last.x && p.y === what.last.y) return
            what.last = p
            if (what.target && (p.x < what.at.x || p.y < what.at.y || p.x > what.at.x + what.at.width || p.y > what.at.y + what.at.height)) what.hide()
            // Not over the page while on the air.
            if (!what.target && !Engine.transmitting) rest.restart()
        }
        onLeft: { rest.stop(); if (!Theme.asking) what.hide() }
        // A press: the operator knows what the control does.
        onPressed: { rest.stop(); if (!Theme.asking) what.hide() }
    }
    // The control has gone, or the page has moved under the box.
    Timer {
        interval: 200
        repeat: true
        running: what.target !== null
        onTriggered: {
            if (!what.target || !what.target.visible) { what.hide(); return }
            const p = what.target.mapToItem(what, 0, 0)
            if (Math.abs(p.x - what.at.x) > 2 || Math.abs(p.y - what.at.y) > 2) what.hide()
        }
    }
    Timer { id: rest; interval: 800; onTriggered: what.show(what.last.x, what.last.y) }
    MouseArea {
        anchors.fill: parent
        enabled: Theme.asking
        visible: enabled
        // A drag still scrolls the page under the finger.
        property Item page: null
        property real from: 0
        property real wasAt: 0
        property bool dragged: false
        function pageAt(x, y) {
            const p = what.mapToItem(null, x, y)
            for (let i = 0, item = Engine.itemAt(what, p.x, p.y); i < 40 && item; ++i, item = item.parent)
                if (typeof item.flick === "function" && item.contentHeight > item.height) return item
            return null
        }
        onPressed: (m) => { page = pageAt(m.x, m.y); from = m.y; wasAt = page ? page.contentY : 0; dragged = false }
        onPositionChanged: (m) => {
            if (!dragged && Math.abs(m.y - from) < 12) return
            if (!dragged) { dragged = true; what.hide() }
            if (page) page.contentY = Math.max(page.originY, Math.min(page.originY + page.contentHeight - page.height, wasAt - (m.y - from)))
        }
        onClicked: (m) => { if (!dragged) { if (!what.openView(m.x, m.y)) what.show(m.x, m.y) } }
        onWheel: (w) => w.accepted = false
    }
    Connections {
        target: Theme
        function onAskingChanged() { what.hide() }
    }
    // On the air the buttons press again at once.
    Connections {
        target: Engine
        enabled: Theme.asking
        function onTransmittingChanged() { if (Engine.transmitting) Theme.asking = false }
    }
    // Asking: what a tap does now, and the way out.
    Rectangle {
        visible: Theme.asking
        x: 4
        y: 2 + (what.parent ? what.parent.SafeArea.margins.top : 0)
        // On its side the Controls are the other half; upright the ? and ⋯ at
        // the top right stay in reach.
        width: Math.min(parent.width > parent.height ? parent.width / 2 - 8 : parent.width - 108, Theme.px(420))
        height: Math.max(42, askText.implicitHeight + 8)
        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.accent
        border.width: 2
        Text {
            id: askText
            anchors.left: parent.left
            anchors.right: askDone.left
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 10
            text: qsTr("Tap anything to see what it does.")
            color: Theme.text
            font.pixelSize: Theme.px(14)
            wrapMode: Text.WordWrap
        }
        AppButton {
            id: askDone
            objectName: "whatDone"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.rightMargin: 4
            height: 36
            width: Math.max(64, implicitWidth)
            text: qsTr("Done")
            onClicked: Theme.asking = false
        }
    }
    // The control asked about.
    Rectangle {
        visible: !!what.target
        x: what.at.x - 2; y: what.at.y - 2
        width: what.at.width + 4; height: what.at.height + 4
        radius: Theme.radius
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
    }
    Rectangle {
        id: box
        objectName: "whatBox"
        visible: !!what.target
        readonly property real gap: 8
        readonly property bool below: what.at.y + what.at.height + gap + height <= what.height - 6
        width: Math.min(Theme.px(300), what.width - 12)
        height: lines.implicitHeight + 20
        x: Math.max(6, Math.min(what.width - width - 6, what.at.x + what.at.width / 2 - width / 2))
        y: below ? what.at.y + what.at.height + gap : Math.max(6, what.at.y - gap - height)
        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.accent
        border.width: 1
        Column {
            id: lines
            x: 10; y: 10
            width: parent.width - 20
            spacing: 4
            Text { width: parent.width; text: what.title; color: Theme.text; font.pixelSize: Theme.px(15); font.bold: true; wrapMode: Text.WordWrap }
            Text { width: parent.width; text: what.words; color: Theme.text; font.pixelSize: Theme.px(14); wrapMode: Text.WordWrap }
        }
    }
}
