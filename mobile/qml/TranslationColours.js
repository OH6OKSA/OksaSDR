.pragma library

// The live translation's text colours (roadmap 585) while the operator has
// chosen no others: by their keys in Engine.uiColours.
const usual = { captionEnglish: "#ffffff", captionNow: "#9fb0c0", captionOriginal: "#8b98a5" }
function of(chosen, key) { return chosen[key] || usual[key] }
