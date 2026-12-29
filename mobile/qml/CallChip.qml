import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The calls pad (Ian Gilchrist VK1HF; Setup › App › Calls pad): on a voice
// mode, a chip beside the frequency with the call being worked, for when
// there is no pen. A net: up to five calls in order, "n of m" and › for the
// next, one marked net control (★). A tap opens the pad: add a call, tap
// one to put it on the chip, ≡ to reorder, hold for its name and note
// (roadmap 257, shown under the call in the list), net control, change or
// remove; Clear empties it. Kept on the device until cleared. A call goes in
// the log only when asked: hold it in the pad › Log this contact, or swipe the
// chip sideways for the one on air. That logs at once with 59 / 59 (changed
// later in the Log tab), after a few seconds in which Undo takes it back; a
// logged call keeps a ✓ on the pad.
Item {
    id: chip

    readonly property int maxCalls: 5
    property int cur: 0
    // Bumped on every change: ListModel.get() is not watched by bindings.
    property int rev: 0
    // Callsign characters only, a portable or QRP suffix included.
    readonly property var callRe: /^[A-Z0-9\/]{1,10}$/

    ListModel { id: calls }

    function load() {
        calls.clear()
        let o = {}
        try { o = JSON.parse(Engine.scratchCalls || "{}") } catch (e) { o = {} }
        const list = Array.isArray(o.calls) ? o.calls : []
        for (let i = 0; i < list.length && i < maxCalls; ++i)
            if (typeof list[i].c === "string") calls.append({ c: list[i].c, nc: !!list[i].nc, lg: !!list[i].lg, n: typeof list[i].n === "string" ? list[i].n : "" })
        cur = Math.max(0, Math.min(o.cur || 0, calls.count - 1))
        saved = Engine.scratchCalls || ""
        rev += 1
    }
    function save() {
        const list = []
        for (let i = 0; i < calls.count; ++i) list.push({ c: calls.get(i).c, nc: calls.get(i).nc, lg: calls.get(i).lg, n: calls.get(i).n })
        const json = JSON.stringify({ calls: list, cur: cur })
        saved = json
        Engine.scratchCalls = json
        rev += 1
    }
    // The pad is in several places (the page's top, an own layout's block,
    // over the spectrum, Big buttons), one list for them all: what another
    // one saved is read here too.
    property string saved: ""
    Connections {
        target: Engine
        function onScratchCallsChanged() {
            if (Engine.scratchCalls !== chip.saved) chip.load()
        }
    }
    function add(text) {
        const c = text.trim().toUpperCase()
        if (!callRe.test(c) || calls.count >= maxCalls) return false
        calls.append({ c: c, nc: false, lg: false, n: "" })
        if (calls.count === 1) cur = 0
        save()
        return true
    }
    function replaceAt(i, text) {
        const c = text.trim().toUpperCase()
        if (!callRe.test(c) || i < 0 || i >= calls.count) return false
        calls.setProperty(i, "c", c)
        calls.setProperty(i, "lg", false)
        save()
        return true
    }
    function setNote(i, text) {
        if (i < 0 || i >= calls.count) return
        calls.setProperty(i, "n", text.trim())
        save()
    }
    function removeAt(i) {
        if (i < 0 || i >= calls.count) return
        calls.remove(i)
        if (i < cur || cur >= calls.count) cur = Math.max(0, cur - 1)
        save()
    }
    function moveCall(from, to) {
        if (from === to) return
        calls.move(from, to, 1)
        if (cur === from) cur = to
        else if (from < cur && to >= cur) cur -= 1
        else if (from > cur && to <= cur) cur += 1
        save()
    }
    function setNetControl(i) {
        const was = calls.get(i).nc
        for (let k = 0; k < calls.count; ++k) calls.setProperty(k, "nc", false)
        if (!was) calls.setProperty(i, "nc", true)
        save()
    }
    function next() {
        if (calls.count > 1) { cur = (cur + 1) % calls.count; save() }
    }
    function clearAll() { calls.clear(); cur = 0; save() }

    // ---- Logging from the pad: the call and the time now, 59 both ways, the
    // operator's own park when one is set. Held back while Undo shows, so an
    // undone one never reaches the log (or an online log) at all.
    property var pendingLog: null
    function setLogged(call, on) {
        for (let k = 0; k < calls.count; ++k)
            if (calls.get(k).c === call) calls.setProperty(k, "lg", on)
        save()
    }
    function logAt(i) {
        if (i < 0 || i >= calls.count) return
        flushLog()
        const c = calls.get(i).c
        if (c.length < 3) return
        pendingLog = { call: c, timeOn: new Date().toISOString().substr(11, 5) }
        setLogged(c, true)
        logNote.text = qsTr("Logged %1  59 / 59").arg(c)
        logNote.open()
        logTimer.restart()
    }
    function flushLog() {
        if (!pendingLog) return
        const p = pendingLog
        pendingLog = null
        logTimer.stop()
        const ok = Engine.logQso({
            call: p.call, rstSent: "59", rstRcvd: "59", timeOn: p.timeOn,
            mySig: Engine.mySig, mySigInfo: Engine.mySig.length > 0 ? Engine.myRef : ""
        })
        if (!ok) setLogged(p.call, false)
    }
    function undoLog() {
        if (!pendingLog) return
        const c = pendingLog.call
        pendingLog = null
        logTimer.stop()
        logNote.close()
        setLogged(c, false)
    }
    Timer { id: logTimer; interval: 6000; onTriggered: { chip.flushLog(); logNote.close() } }
    Component.onDestruction: flushLog()
    function openPad() { pad.open() }

    Component.onCompleted: load()

    readonly property bool hasCall: calls.count > 0
    // Too low for the "n of m" line under the call.
    readonly property bool short: height < 52
    readonly property string onAir: chip.rev >= 0 && hasCall ? calls.get(Math.min(cur, calls.count - 1)).c : ""
    readonly property bool onAirNc: chip.rev >= 0 && hasCall && calls.get(Math.min(cur, calls.count - 1)).nc
    readonly property bool onAirLogged: chip.rev >= 0 && hasCall && calls.get(Math.min(cur, calls.count - 1)).lg

    // ---- The chip
    Rectangle {
        anchors.fill: parent
        radius: 12
        color: chipTap.pressed ? Theme.surfaceRaised : Theme.surface
        border.width: chip.hasCall ? 2 : 1
        border.color: chip.hasCall ? Theme.accent : Theme.surfaceRaised
    }
    // Logged: a ✓ on the chip's corner, off the call's own room.
    Rectangle {
        visible: chip.onAirLogged
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: -5
        anchors.rightMargin: -5
        z: 3
        width: 18
        height: 18
        radius: 9
        color: "#2e7d32"
        Label { anchors.centerIn: parent; text: "✓"; color: "white"; font.pixelSize: 12; font.bold: true }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 4
        anchors.topMargin: 3
        anchors.bottomMargin: 3
        spacing: 0
        RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 2
        Label {
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: chip.hasCall ? (chip.onAirNc ? "★" : "") + chip.onAir : qsTr("+ Call")
            color: chip.hasCall ? Theme.text : Theme.textDim
            font.family: "monospace"
            font.bold: chip.hasCall
            font.pixelSize: chip.hasCall ? 19 : 15
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 7
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: chip.hasCall ? Text.AlignLeft : Text.AlignHCenter
        }
        // Short (a phone's frequency row alone): › on the call's line.
        Rectangle {
            visible: chip.short && calls.count > 1
            implicitWidth: 26
            implicitHeight: 22
            radius: 6
            color: nextTapShort.pressed ? Theme.accent : Theme.surfaceRaised
            Label { anchors.centerIn: parent; text: "›"; color: Theme.text; font.pixelSize: 17; font.bold: true }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Next call")
            Accessible.onPressAction: chip.next()
            TapHandler { id: nextTapShort; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: chip.next() }
        }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: calls.count > 1 && !chip.short
            spacing: 2
            Label {
                text: qsTr("%1 of %2").arg(chip.cur + 1).arg(calls.count)
                color: Theme.textDim
                font.pixelSize: 12
                Layout.fillWidth: true
            }
            Rectangle {
                implicitWidth: 30
                implicitHeight: 22
                radius: 6
                color: nextTap.pressed ? Theme.accent : Theme.surfaceRaised
                Label { anchors.centerIn: parent; text: "›"; color: Theme.text; font.pixelSize: 17; font.bold: true }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Next call")
                Accessible.onPressAction: chip.next()
                TapHandler { id: nextTap; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: chip.next() }
            }
        }
    }
    // Under the › (declared first, so the › takes its own taps).
    TapHandler {
        id: chipTap
        onTapped: pad.open()
    }
    // A sideways swipe logs the call on air. The chip slides with the finger
    // and goes green once far enough to log; let go short of it and nothing
    // happens.
    readonly property real swipeAt: Math.max(48, width * 0.45)
    DragHandler {
        id: swipe
        target: null
        enabled: chip.hasCall
        yAxis.enabled: false
        // How far it went, kept here: the handler's own translation is
        // already back to nothing when it lets go.
        property real dx: 0
        onTranslationChanged: if (active) dx = activeTranslation.x
        onActiveChanged: {
            if (active) dx = 0
            else if (Math.abs(dx) >= chip.swipeAt) chip.logAt(chip.cur)
        }
    }
    Rectangle {
        visible: swipe.active
        anchors.fill: parent
        radius: 12
        color: Math.abs(swipe.dx) >= chip.swipeAt ? "#2e7d32" : "transparent"
        border.width: 2
        border.color: "#2e7d32"
        transform: Translate { x: swipe.active ? Math.max(-chip.width / 2, Math.min(chip.width / 2, swipe.dx)) : 0 }
        Label {
            anchors.centerIn: parent
            text: Math.abs(swipe.dx) >= chip.swipeAt ? qsTr("Log ✓") : qsTr("Log…")
            color: "white"
            font.bold: true
            font.pixelSize: 15
        }
    }
    Accessible.role: Accessible.Button
    Accessible.name: chip.hasCall ? qsTr("Calls: %1 on air%4, %2 of %3").arg(chip.onAir).arg(chip.cur + 1).arg(calls.count).arg(chip.onAirLogged ? qsTr(", logged") : "") : qsTr("Calls pad, empty")
    Accessible.onPressAction: pad.open()

    // ---- The pad
    Popup {
        id: pad
        parent: Overlay.overlay
        modal: true
        dim: true
        padding: 12
        width: Math.min(290, parent ? parent.width - 16 : 290)
        // Under the chip, its right edge on the chip's.
        onAboutToShow: {
            const p = chip.mapToItem(parent, chip.width, chip.height)
            x = Math.max(8, Math.min(p.x - width, parent.width - width - 8))
            y = p.y + 6
        }
        // Kept whole on the screen (roadmap 578): on a phone on its side the
        // room under the call box holds two calls, so the pad moves up, and
        // where even the whole height is too low its calls scroll.
        margins: 8
        bottomMargin: 8 + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
        background: Rectangle { color: Theme.surface; radius: 14; border.color: Theme.surfaceRaised; border.width: 1; RealPaint {} }
        // The row being changed (Change the call), -1 for a new one.
        property int editing: -1
        // The row whose name and note are being written, -1 for none.
        property int noting: -1
        property int dragFrom: -1
        property int dragTo: -1
        readonly property real rowStep: 46 + 4
        onOpened: if (calls.count === 0) entry.forceActiveFocus()
        onClosed: { editing = -1; noting = -1; entry.text = "" }

        function commit() {
            const ok = pad.editing >= 0 ? chip.replaceAt(pad.editing, entry.text) : chip.add(entry.text)
            if (ok) { entry.text = ""; pad.editing = -1 }
        }
        function commitNote() {
            chip.setNote(pad.noting, noteEntry.text)
            pad.noting = -1
        }

        contentItem: ColumnLayout {
            spacing: 8
            // A call's name and note, in the place of the call's field.
            RowLayout {
                visible: pad.noting >= 0
                Layout.fillWidth: true
                spacing: 8
                LongField {
                    id: noteEntry
                    objectName: "callsPadNote"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    placeholderText: chip.rev >= 0 && pad.noting >= 0 && pad.noting < calls.count
                                     ? qsTr("%1: name and note").arg(calls.get(pad.noting).c) : ""
                    placeholderTextColor: Theme.textDim
                    color: Theme.text
                    font.pixelSize: 15
                    leftPadding: 10
                    background: Rectangle {
                        color: Theme.background
                        radius: 8
                        border.width: noteEntry.activeFocus ? 2 : 1
                        border.color: noteEntry.activeFocus ? Theme.accent : Theme.surfaceRaised
                    }
                    maximumLength: 60
                    // Android: Return, not the Done that hides the keyboard first (142).
                    EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                    onAccepted: pad.commitNote()
                    Accessible.name: qsTr("Name and note")
                }
                AppButton {
                    objectName: "callsPadNoteSave"
                    text: qsTr("Save")
                    checked: true
                    Layout.preferredHeight: 44
                    Layout.preferredWidth: 60
                    focusPolicy: Qt.NoFocus
                    onClicked: pad.commitNote()
                }
            }
            RowLayout {
                visible: pad.noting < 0
                Layout.fillWidth: true
                spacing: 8
                AppTextField {
                    id: entry
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    enabled: pad.editing >= 0 || calls.count < chip.maxCalls
                    placeholderText: enabled ? qsTr("Call sign") : qsTr("%1 of %1: list full").arg(chip.maxCalls)
                    placeholderTextColor: Theme.textDim
                    color: Theme.text
                    font.family: "monospace"
                    font.bold: true
                    font.pixelSize: entry.text.length > 0 ? 18 : 15
                    leftPadding: 10
                    background: Rectangle {
                        color: Theme.background
                        radius: 8
                        border.width: entry.activeFocus ? 2 : 1
                        border.color: entry.activeFocus ? Theme.accent : Theme.surfaceRaised
                    }
                    maximumLength: 10
                    inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    validator: RegularExpressionValidator { regularExpression: /[A-Za-z0-9\/]{0,10}/ }
                    onTextEdited: { const u = text.toUpperCase(); if (u !== text) text = u }
                    onAccepted: pad.commit()
                    Accessible.name: pad.editing >= 0 ? qsTr("Change the call") : qsTr("Add a call")
                }
                AppButton {
                    text: pad.editing >= 0 ? qsTr("Save") : qsTr("Add")
                    enabled: entry.enabled && chip.callRe.test(entry.text.trim().toUpperCase())
                    checked: enabled
                    Layout.preferredHeight: 44
                    Layout.preferredWidth: 60
                    focusPolicy: Qt.NoFocus
                    onClicked: pad.commit()
                }
            }

            Flickable {
                id: callList
                objectName: "callsPadList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: calls.count * pad.rowStep
                Layout.minimumHeight: pad.rowStep
                Layout.maximumHeight: calls.count * pad.rowStep
                visible: calls.count > 0
                contentHeight: calls.count * pad.rowStep
                clip: contentHeight > height
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height + 1 && pad.dragFrom < 0
                ScrollBar.vertical: ScrollBar { policy: callList.interactive ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
                Repeater {
                    model: calls
                    delegate: Rectangle {
                        id: row
                        objectName: "callsRow" + index
                        required property int index
                        required property string c
                        required property bool nc
                        required property bool lg
                        required property string n
                        readonly property bool dragging: pad.dragFrom === index
                        readonly property int shown: dragging || pad.dragFrom < 0 ? index
                                                    : (index > pad.dragFrom && index <= pad.dragTo) ? index - 1
                                                    : (index < pad.dragFrom && index >= pad.dragTo) ? index + 1 : index
                        property real dragY: 0
                        width: callList.width
                        height: 46
                        y: dragging ? dragY : shown * pad.rowStep
                        z: dragging ? 2 : 1
                        radius: 8
                        color: dragging ? Theme.surfaceRaised : index === chip.cur ? "#1c3a5c"
                               : rowTap.pressed ? Theme.surfaceRaised : "transparent"
                        border.width: pad.editing === index || pad.noting === index ? 2 : 0
                        border.color: Theme.accent
                        Behavior on y { enabled: !row.dragging; NumberAnimation { duration: 120 } }

                        TapHandler {
                            id: rowTap
                            onTapped: { chip.cur = row.index; chip.save(); pad.close() }
                            // Under the held row: with a finger there is no
                            // mouse pointer for the menu to open at.
                            onLongPressed: { rowMenu.row = row.index; rowMenu.popup(row, 24, row.height) }
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            spacing: 8
                            Label { text: row.index + 1; color: Theme.textDim; font.pixelSize: 13; Layout.preferredWidth: 12 }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    text: row.c
                                    color: Theme.text
                                    font.family: "monospace"
                                    font.bold: true
                                    font.pixelSize: row.n.length > 0 ? 17 : 19
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    objectName: "callsPadNoteLine" + row.index
                                    visible: row.n.length > 0
                                    text: row.n
                                    textFormat: Text.PlainText
                                    color: Theme.textDim
                                    font.pixelSize: 12
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                            }
                            Label {
                                visible: row.lg
                                text: "✓"
                                color: "#66bb6a"
                                font.pixelSize: 18
                                font.bold: true
                                Accessible.name: qsTr("logged")
                            }
                            Rectangle {
                                visible: row.nc
                                implicitWidth: ncLabel.implicitWidth + 12
                                implicitHeight: 22
                                radius: 5
                                color: Theme.warning
                                Label { id: ncLabel; anchors.centerIn: parent; text: qsTr("★ NC"); color: "#10161c"; font.pixelSize: 12; font.bold: true }
                            }
                            Label {
                                visible: calls.count > 1 && (row.index === chip.cur || row.index === (chip.cur + 1) % calls.count)
                                text: row.index === chip.cur ? qsTr("on air") : qsTr("next")
                                color: row.index === chip.cur ? Theme.litEdge : Theme.textDim
                                font.pixelSize: 12
                            }
                            // ≡: hold and drag to reorder.
                            Item {
                                Layout.preferredWidth: 40
                                Layout.fillHeight: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Move %1").arg(row.c)
                                Label { anchors.centerIn: parent; text: "≡"; color: row.dragging ? Theme.accent : Theme.textDim; font.pixelSize: 22 }
                                DragHandler {
                                    target: null
                                    xAxis.enabled: false
                                    // Before the list's own scrolling takes it.
                                    dragThreshold: 4
                                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                                    onActiveChanged: {
                                        if (active) {
                                            row.dragY = row.index * pad.rowStep
                                            pad.dragFrom = row.index
                                            pad.dragTo = row.index
                                        } else {
                                            const from = pad.dragFrom, to = pad.dragTo
                                            pad.dragFrom = -1
                                            pad.dragTo = -1
                                            if (from >= 0 && to >= 0) chip.moveCall(from, to)
                                        }
                                    }
                                    onTranslationChanged: {
                                        if (!active) return
                                        const y = row.index * pad.rowStep + translation.y
                                        row.dragY = Math.max(0, Math.min(y, (calls.count - 1) * pad.rowStep))
                                        pad.dragTo = Math.max(0, Math.min(calls.count - 1, Math.round(row.dragY / pad.rowStep)))
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.surfaceRaised; visible: calls.count > 0 }
            RowLayout {
                Layout.fillWidth: true
                visible: calls.count > 0
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Tap a call: it is on air now.\nDrag ≡: change the order.\nHold a call: log it and more.\nSwipe the call box above: log it.")
                    color: Theme.textDim
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
                AppButton {
                    text: qsTr("Clear")
                    palette.buttonText: Theme.transmitText
                    Layout.preferredHeight: 40
                    focusPolicy: Qt.NoFocus
                    onClicked: chip.clearAll()
                }
            }
        }

        AppMenu {
            id: rowMenu
            property int row: -1
            MenuItem {
                text: chip.rev >= 0 && rowMenu.row >= 0 && rowMenu.row < calls.count && calls.get(rowMenu.row).lg ? qsTr("✓ Logged: log again") : qsTr("Log this contact")
                onTriggered: { chip.logAt(rowMenu.row); pad.close() }
            }
            MenuItem {
                text: chip.rev >= 0 && rowMenu.row >= 0 && rowMenu.row < calls.count && calls.get(rowMenu.row).nc ? qsTr("Not net control") : qsTr("★ Make net control")
                onTriggered: chip.setNetControl(rowMenu.row)
            }
            MenuItem {
                objectName: "callsPadNoteMenu"
                text: qsTr("Name and note…")
                onTriggered: {
                    pad.editing = -1
                    pad.noting = rowMenu.row
                    noteEntry.text = calls.get(rowMenu.row).n
                    noteEntry.forceActiveFocus()
                }
            }
            MenuItem {
                text: qsTr("Change the call")
                onTriggered: { pad.noting = -1; pad.editing = rowMenu.row; entry.text = calls.get(rowMenu.row).c; entry.forceActiveFocus() }
            }
            MenuItem {
                text: qsTr("Remove")
                onTriggered: chip.removeAt(rowMenu.row)
            }
        }
    }

    // ---- "Logged VK3ABC 59 / 59  Undo", under the chip while the log waits.
    Popup {
        id: logNote
        property alias text: noteText.text
        parent: Overlay.overlay
        modal: false
        closePolicy: Popup.NoAutoClose
        padding: 8
        // Placed again once its width is known (on the first showing it is
        // not yet when it is about to show).
        function place() {
            if (!parent) return
            const p = chip.mapToItem(parent, chip.width, chip.height)
            x = Math.max(8, Math.min(p.x - width, parent.width - width - 8))
            y = p.y + 6
        }
        onAboutToShow: place()
        onWidthChanged: place()
        background: Rectangle { color: "#1b3d1f"; radius: 10; border.color: "#2e7d32"; border.width: 1 }
        contentItem: RowLayout {
            spacing: 10
            Label {
                id: noteText
                color: "white"
                font.family: "monospace"
                font.bold: true
                font.pixelSize: 16
            }
            AppButton {
                objectName: "callsUndoLog"
                text: qsTr("Undo")
                Layout.preferredHeight: 40
                focusPolicy: Qt.NoFocus
                onClicked: chip.undoLog()
            }
        }
    }
}
