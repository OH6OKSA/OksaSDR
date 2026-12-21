import QtQuick
import AetherMobile

// Roadmap 463 (Vesa Laulumaa OH6HPS; the look agreed on pictures
// 2026-12-21): a band button's conditions, as Radio Setup › App › Band
// conditions chooses. Stations: how many stations receivers near this
// station heard on the band in the last 15 minutes, over the band's name;
// MUF: the value under the highest open band's name. The button dims (dim,
// for its opacity) by the count with Stations, above the MUF with MUF or
// Both (by the count while the MUF is not known). One component for every
// band row: the tablet's, the phone's and an own layout's Bands block.
Item {
    id: bm
    // The button's band ("20m"); WWV, GEN and the like have no marks.
    property string band: ""
    // The button is lit (its marks white on the lit face).
    property bool lit: false

    readonly property int mode: Engine.bandConditions
    readonly property real low: lowMHz(band)
    readonly property bool stations: (mode & 1) !== 0 && low > 0
    readonly property bool mufKnown: (mode & 2) !== 0 && low > 0 && Engine.bandMuf > 0
    readonly property int count: Engine.bandStations[band] !== undefined ? Engine.bandStations[band] : 0
    readonly property bool aboveMuf: mufKnown && low > Engine.bandMuf
    readonly property bool topOpen: mufKnown && !aboveMuf && band === highestOpen()
    readonly property real dim: mufKnown ? (aboveMuf ? 0.4 : 1)
                              : stations && Engine.bandStationsLive
                                ? (count === 0 ? 0.4 : count <= 5 ? 0.6 : count <= 15 ? 0.82 : 1) : 1

    // A band's lower edge (MHz); 0 for a button that is no amateur band.
    function lowMHz(b) {
        const edges = { "160m": 1.8, "80m": 3.5, "60m": 5.3, "40m": 7.0, "30m": 10.1, "20m": 14.0,
                        "17m": 18.068, "15m": 21.0, "12m": 24.89, "10m": 28.0, "6m": 50.0, "4m": 70.0, "2m": 144.0 }
        return edges[b] || 0
    }
    // The highest band of the row the MUF still carries.
    function highestOpen() {
        let best = "", f = 0
        for (const b of Engine.shownBands) {
            const l = lowMHz(b)
            if (l > 0 && l <= Engine.bandMuf && l > f) { f = l; best = b }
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
        objectName: "bandMuf"
        visible: bm.topOpen
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: Math.round(parent.height * 0.3)
        text: qsTr("MUF %1").arg(Math.round(Engine.bandMuf))
        color: Theme.warning
        font.pixelSize: Theme.px(11)
        font.bold: true
    }
}
