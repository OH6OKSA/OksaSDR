import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// What a spot on the display is, in words (issue 39): opened by a hold or the
// right button it stays until a tap beside it or the spot leaves the view
// (PanadapterView), by a resting mouse it goes when the pointer leaves the
// spot. It never tunes.
Popup {
    id: box
    objectName: "spotBox"
    parent: Overlay.overlay
    // A resting mouse's takes nothing, no click either: the display works on
    // under it, also where a low window leaves it no room beside the tag.
    property bool held: false
    enabled: held
    modal: held
    dim: false
    // No focus: the page keeps the keyboard, or a held Space PTT was let go
    // as the box opened. Esc closes it from there (closeTopPopup).
    closePolicy: held ? Popup.CloseOnEscape | Popup.CloseOnPressOutside : Popup.NoAutoClose
    padding: Theme.spacing
    property var spot: ({})
    // The tag in the overlay's coordinates; the box is beside it, not over it.
    property rect tagRect: Qt.rect(0, 0, 0, 0)

    // The spot in words, the most telling first. A screen reader says them
    // without a hold (PanadapterView). Without By my log, or while the app
    // cannot use the log, need and worked say nothing.
    function wordsOf(s) {
        const out = []
        if (s.need === 2) out.push(qsTr("New DXCC"))
        else if (s.need === 1) out.push(qsTr("New DXCC on this band"))
        else if (s.need === 3) {
            out.push(s.needMode === "CW" ? qsTr("New DXCC on this band in CW")
                     : s.needMode === "PHONE" ? qsTr("New DXCC on this band in phone") : qsTr("New DXCC on this band in digital"))
            if (s.modeGuessed) out.push(qsTr("Mode taken from the frequency"))
        }
        if (s.worked === 2) out.push(qsTr("Station confirmed on this band (any mode)"))
        else if (s.worked === 1) out.push(qsTr("Station worked on this band (any mode)"), qsTr("Station not confirmed on this band"))
        // The station, not its DXCC. Not beside a needed DXCC, where it could
        // be read as the DXCC's; a worked station still says so there.
        else if (s.worked === 0 && !(s.need > 0)) out.push(qsTr("Station not worked on this band"))
        // Issue 50: the very call's upload, as a certificate is for one call.
        if (s.lotw === "home")
            out.push((s.lotwDate ? qsTr("Last LoTW upload %1 for %2, but %3 uploads").arg(s.lotwDate) : qsTr("No LoTW upload found for %1, but %2 uploads"))
                     .arg(s.call).arg(s.lotwHome))
        else if (s.lotw === "none") out.push(qsTr("No LoTW upload found for this call"))
        else if (s.lotw) out.push(qsTr("Last LoTW upload %1").arg(s.lotwDate))
        if (s.park) out.push((s.newPark ? qsTr("Park %1, not hunted yet") : qsTr("Park %1, hunted")).arg(s.park))
        return out
    }
    function sourceOf(s) {
        const names = { cluster: qsTr("DX cluster"), rbn: "RBN", psk: "PSK Reporter", pota: "POTA", wwff: "WWFF" }
        return names[s.kind] || s.source || ""
    }
    // A park spot without a spotter comes with the program's name as one.
    function spottedBy(s) {
        const by = (s.spotter || "").trim(), from = sourceOf(s)
        if (by.length === 0 || by.toUpperCase() === from.toUpperCase())
            return from.length > 0 ? qsTr("Spotted on %1").arg(from) : ""
        return from.length > 0 ? qsTr("Spotted by %1, %2").arg(by).arg(from) : qsTr("Spotted by %1").arg(by)
    }
    function show(s, rect, hold) {
        // modal is read as the box opens.
        if (visible) close()
        spot = s
        tagRect = rect
        held = hold
        open()
    }

    readonly property var insets: parent ? parent.SafeArea.margins : null
    readonly property real leftEdge: 8 + (insets ? insets.left : 0)
    readonly property real topEdge: 8 + (insets ? insets.top : 0)
    readonly property real rightEdge: (parent ? parent.width : 0) - 8 - (insets ? insets.right : 0)
    readonly property real bottomEdge: (parent ? parent.height : 0) - 8 - (insets ? insets.bottom : 0)
    // Clear of the finger under the tag.
    readonly property real gap: held ? 14 : 7
    readonly property bool below: tagRect.y + tagRect.height + gap + height <= bottomEdge
    readonly property bool above: tagRect.y - gap - height >= topEdge
    readonly property bool rightOf: rightEdge - (tagRect.x + tagRect.width) >= tagRect.x - leftEdge
    width: Math.min(Theme.px(250), rightEdge - leftEdge)
    height: Math.min(implicitHeight, bottomEdge - topEdge)
    // On a low screen beside the tag, where it fits neither under nor over it,
    // on the side with more room.
    x: Math.max(leftEdge, Math.min(rightEdge - width,
                                   below || above ? tagRect.x + tagRect.width / 2 - Math.min(60, width / 2)
                                   : rightOf ? tagRect.x + tagRect.width + gap : tagRect.x - gap - width))
    y: below ? tagRect.y + tagRect.height + gap : above ? tagRect.y - gap - height
       : Math.max(topEdge, Math.min(bottomEdge - height, tagRect.y))
    // Turned or folded: the spot is elsewhere.
    readonly property real roomWidth: parent ? parent.width : 0
    onRoomWidthChanged: close()

    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 1; RealPaint {} }
    // Scrolls if a big text size makes it higher than a phone on its side.
    contentItem: Flickable {
        implicitHeight: lines.implicitHeight
        contentHeight: lines.implicitHeight
        interactive: contentHeight > height
        clip: true
        ColumnLayout {
            id: lines
            width: parent.width
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                Label { objectName: "spotBoxCall"; text: box.spot.call || ""; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(16); font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                Label { text: qsTr("%1 MHz").arg(Number(box.spot.freq || 0).toFixed(4)); color: Theme.textDim; font.pixelSize: Theme.px(13) }
            }
            // Roadmap 184: where to turn the antenna. The middle of the
            // station's country, so "about".
            Label {
                objectName: "spotBoxBearing"
                readonly property int bearing: box.visible ? Engine.bearingToCall(box.spot.call || "") : -1
                Layout.fillWidth: true
                visible: bearing >= 0 && !turnRow.visible
                text: qsTr("Bearing about %1°, long path %2°").arg(bearing).arg((bearing + 180) % 360)
                color: Theme.text
                font.pixelSize: Theme.px(14)
                wrapMode: Text.Wrap
            }
            // With a rotator that answers: the same as buttons. The press is
            // the operator's yes; nothing turns without it.
            RowLayout {
                id: turnRow
                readonly property int bearing: box.visible ? Engine.bearingToCall(box.spot.call || "") : -1
                visible: box.held && bearing >= 0 && Engine.rotator.link === "on" && !!Engine.rotator.known
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                spacing: 6
                AppButton {
                    objectName: "spotBoxRotate"
                    text: qsTr("Rotate %1°").arg(turnRow.bearing)
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: { Engine.turnRotator(turnRow.bearing); box.close() }
                }
                AppButton {
                    objectName: "spotBoxRotateLong"
                    text: qsTr("Long path %1°").arg((turnRow.bearing + 180) % 360)
                    fitText: true
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: { Engine.turnRotator((turnRow.bearing + 180) % 360); box.close() }
                }
            }
            Repeater {
                model: box.wordsOf(box.spot)
                delegate: Label {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.pixelSize: Theme.px(14)
                    wrapMode: Text.Wrap
                }
            }
            // Other people's text: plain, and no longer than three lines.
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 4
                visible: text.length > 0
                text: box.spottedBy(box.spot)
                textFormat: Text.PlainText
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                visible: (box.spot.comment || "").trim().length > 0
                text: qsTr("Comment: %1").arg((box.spot.comment || "").trim())
                textFormat: Text.PlainText
                color: Theme.textDim
                font.pixelSize: Theme.px(12)
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }
        }
    }
}
