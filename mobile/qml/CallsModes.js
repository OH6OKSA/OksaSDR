.pragma library

// The modes the calls pad's chip shows on (Setup › App › Calls pad): the
// voice modes, as Ian Gilchrist VK1HF's pull request #27 made it (roadmap
// 376), and CW since roadmap 447 (Ian, 2026-12-19: "Calls chip did not
// appear 30mtrs CW.. LSB is does."). One list for every place the chip is.
function shown(mode) {
    return ["USB", "LSB", "AM", "SAM", "DSB", "FM", "NFM", "DFM", "CW"].indexOf(mode) >= 0
}
