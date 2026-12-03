import QtQuick
import AetherMobile

// The info line (antennas, width, AGC, speaker, lock, DSP; the step is a
// block of its own)
// for an own layout's block (roadmap 113): in two rows where the block is
// tall enough for them, else one, its type scaled to the block's width.
// Measured from probes at full size, so the scale never feeds back into
// its own measure (as the tablet page measures its info panel).
Item {
    id: ib
    // Which of the line's parts this block shows (roadmap 268: the slice
    // and core settings, the speaker and icons, SPLIT and DSP as blocks).
    property bool showIdentity: true
    property bool showCore: true
    property bool showControls: true
    property bool showOptions: true

    // The probes: shown but never seen (a hidden item's later parts, the TX
    // tag or SPLIT as the radio's status comes in, would not be laid out).
    Item {
        width: 0
        height: 0
        clip: true
        opacity: 0
        enabled: false
        InfoPanel {
            id: probeTwo
            showIdentity: ib.showIdentity
            showCore: ib.showCore
            showControls: ib.showControls
            showOptions: ib.showOptions
            measureOnly: true
            showStep: false
        }
        InfoPanel {
            id: probeOne
            showIdentity: ib.showIdentity
            showCore: ib.showCore
            showControls: ib.showControls
            showOptions: ib.showOptions
            measureOnly: true
            showStep: false
            singleLine: true
        }
    }
    function scaleFor(single, w, h) {
        const p = single ? probeOne : probeTwo
        if (p.implicitWidth <= 0 || p.implicitHeight <= 0) return 0
        // A block the size Classic gives the line shows it at Classic's size
        // (268; it was 3 % smaller). Classic clips its line at its room by
        // a few pixels (the play icon's margin); so does the block (clip).
        return Math.min(1, (w + 6) / p.implicitWidth, (h + 1) / p.implicitHeight)
    }
    // The form that gives the larger type; two rows on a tie.
    function formFor(w, h) {
        const two = scaleFor(false, w, h)
        const one = scaleFor(true, w, h)
        return one > two * 1.05 ? { single: true, scale: one } : { single: false, scale: two }
    }
    // Its words open their choosers (antenna, AGC, the filter): below 70 %
    // of their size they were too small to tap and to read.
    function fits(w, h) { return formFor(w, h).scale >= 0.7 }

    readonly property var form: formFor(width, height)

    InfoPanel {
        objectName: "blockInfo"
        showIdentity: ib.showIdentity
        showCore: ib.showCore
        showControls: ib.showControls
        showOptions: ib.showOptions
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, ib.width)
        singleLine: ib.form.single
        showStep: false
        fontScale: Math.max(0.5, ib.form.scale)
        // Rows as high as the block lets them, apart from the type: Classic
        // narrows its line's type where it is short of width and keeps its
        // rows (an 800 x 1280 tablet upright).
        rowScale: Math.max(0.5, Math.min(1, (ib.height + 1) / Math.max(1, (ib.form.single ? probeOne : probeTwo).implicitHeight)))
        clip: true
    }
}
