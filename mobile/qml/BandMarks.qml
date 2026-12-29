import QtQuick
import AetherMobile

// Roadmap 463 (Vesa Laulumaa OH6HPS; the look agreed on pictures
// 2026-12-21, his rules 2026-12-22): a band button's conditions, as Radio
// Setup › App › Band conditions chooses. Stations: how many stations
// receivers within the radius heard on the band in the last 15 minutes, over
// the band's name. MUF: the value under the highest open band's name. The
// button dims (dim, for its opacity):
// - stations heard always win: the count decides (a few: a little dim);
// - no stations: only half dim (no reports is not a closed band), and only
//   once the feed has run and some receiver near you has reported at all;
// - the MUF dims only when it is fresh (90 min) and graded by the band's
//   FT8 frequency: open up to the MUF, half dim up to 1.15 x MUF (longer
//   hops, scatter), dim above; with Both, fully dim only with no stations
//   AND the MUF below the band.
// One component for every band row: the tablet's, the phone's and an own
// layout's Bands block.
Item {
    id: bm
    // The button's band ("20m"); WWV, GEN and the like have no marks.
    property string band: ""
    // The button is lit (its marks white on the lit face).
    property bool lit: false

    readonly property int mode: Engine.bandConditions
    readonly property real ft8: ft8MHz(band)
    readonly property bool stations: (mode & 1) !== 0 && ft8 > 0
    readonly property bool mufKnown: (mode & 2) !== 0 && ft8 > 0 && Engine.bandMufFresh
    readonly property int count: Engine.bandStations[band] !== undefined ? Engine.bandStations[band] : 0
    // The feed says something: it has run its warm-up and receivers near
    // this station have reported.
    readonly property bool heardFrom: stations && Engine.bandStationsLive && Engine.bandReceivers > 0
    // 0 open, 1 marginal, 2 closed by the MUF; -1 unknown.
    readonly property int mufGrade: !mufKnown ? -1
                                  : ft8 <= Engine.bandMuf ? 0 : ft8 <= Engine.bandMuf * 1.15 ? 1 : 2
    readonly property bool topOpen: mufKnown && mufGrade === 0 && band === highestOpen()
    // Roadmap 486 (Vesa OH6HPS; the user: "sana"): with Both, the band's
    // estimate in a word in place of the MUF number, and a thin line in its
    // colour at the button's foot.
    readonly property string estimate: mode === 3 && Engine.bandEstimates[band] !== undefined ? Engine.bandEstimates[band] : ""
    readonly property color estColour: ({ "good": "#3fb950", "fair": "#e3b341", "poor": "#f0883e", "closed": "#8b949e",
                                          "aurora": "#c678dd" })[estimate] || Theme.textDim
    // A low button (a narrow phone's): the word a little higher and the line
    // thinner, or the line ran through the word.
    readonly property bool low: height > 0 && height < 50
    readonly property real dim: {
        if (heardFrom && count > 0)
            return count <= 5 ? 0.82 : 1
        if (heardFrom)
            return mufGrade === 2 ? 0.4 : 0.6
        return mufGrade === 2 ? 0.4 : mufGrade === 1 ? 0.6 : 1
    }

    // A band's FT8 frequency (MHz), the one its openings are judged by; 0
    // for a button that is no amateur band.
    function ft8MHz(b) {
        const f = { "160m": 1.840, "80m": 3.573, "60m": 5.357, "40m": 7.074, "30m": 10.136, "20m": 14.074,
                    "17m": 18.100, "15m": 21.074, "12m": 24.915, "10m": 28.074, "6m": 50.313, "4m": 70.154, "2m": 144.174 }
        return f[b] || 0
    }
    // The highest band of the row the MUF still carries.
    function highestOpen() {
        let best = "", top = 0
        for (const b of Engine.shownBands) {
            const f = ft8MHz(b)
            if (f > 0 && f <= Engine.bandMuf && f > top) { top = f; best = b }
        }
        return best
    }

    // Over and under the name, evenly round it (the pictures: 7 px from the
    // top, 8 from the bottom of a 53 px button).
    Text {
        objectName: "bandCount"
        visible: bm.stations && bm.count > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -Math.round(parent.height * 0.3)
        text: bm.count
        color: bm.lit ? Theme.buttonTextOn : Theme.accent
        font.pixelSize: Theme.px(11)
        font.bold: true
    }
    Text {
        objectName: "bandEstimate"
        visible: bm.estimate.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: Math.round(parent.height * (bm.low ? 0.27 : 0.3))
        text: bm.estimate === "good" ? qsTr("good") : bm.estimate === "fair" ? qsTr("fair") : bm.estimate === "poor" ? qsTr("poor")
            : bm.estimate === "closed" ? qsTr("closed") : qsTr("aurora")
        color: bm.lit ? Theme.buttonTextOn : bm.estColour
        font.pixelSize: Theme.px(11)
        font.bold: true
    }
    Rectangle {
        visible: bm.estimate.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: bm.low ? 1 : 2
        width: parent.width * 0.6
        height: bm.low ? 2 : 3
        radius: 1
        color: bm.estColour
    }
    Text {
        objectName: "bandMuf"
        visible: bm.topOpen && bm.estimate.length === 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: Math.round(parent.height * 0.3)
        text: qsTr("MUF %1").arg(Math.round(Engine.bandMuf))
        color: Theme.warning
        font.pixelSize: Theme.px(11)
        font.bold: true
    }
}
