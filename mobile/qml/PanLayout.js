.pragma library

// Roadmap 269: where the panadapters' views go when this client has two or
// more on a large screen (the tablet page: iPad, Mac, desktop, Android
// tablets, a foldable's inner screen; a phone keeps one view). The rule is
// kept here alone so it can change in one place.
//
// The owner's decisions (2026-12-18): two pans over each other (A over B),
// side by side as a choice in Controls › View; three A|B over C; four 2×2,
// as upstream AetherSDR's PanLayoutDialog. On a small display (the views
// over each other would be under kMinViewHeight px tall) they go side by
// side, and at most two show there. The user, later that day: on a foldable
// (and a large screen) the user chooses one view or several, over each other
// or side by side (Controls › View), and this fit rule goes first.

// The fit rule (the user, 2026-12-18: "se ei voi jäädä liian pieneksi se
// panadapteri"; the same rules on every screen, the user chooses the
// arrangement and the app keeps only what still looks sensible):
// a view is at least kMinViewHeight tall and kMinViewWidth wide; three or
// four views (A|B over C, 2×2) only where each of them gets at least
// kMinGridHeight, so a small display (a foldable's inner screen) shows at
// most two; two views go the way the user chose, else the other way, else
// one view.
const kMinViewHeight = 150
const kMinViewWidth = 320
const kMinGridHeight = 225
// At most this many views (the FLEX-6600's four panadapters; others stay
// narrow, unseen, as today's hidden pans).
const kMaxViews = 4

// Whether two views fit side by side (or over each other) in w × h.
function twoFit(w, h, gap, sideBySide) {
    return sideBySide ? (w - gap) / 2 >= kMinViewWidth && h >= kMinViewHeight
                      : (h - gap) / 2 >= kMinViewHeight && w >= kMinViewWidth
}

// Two views side by side: the user's choice where it fits, else the other way.
function twoSideBySide(w, h, gap, sideBySide) {
    return twoFit(w, h, gap, sideBySide) ? sideBySide : !sideBySide
}

// How many views fit `count` pans in a w × h display (gap between views).
function viewCount(count, w, h, gap, sideBySide) {
    if (count <= 1 || w <= 0 || h <= 0) return 1
    if (count >= 3 && (h - gap) / 2 >= kMinGridHeight && (w - gap) / 2 >= kMinViewWidth)
        return Math.min(count, kMaxViews)
    return twoFit(w, h, gap, !!sideBySide) || twoFit(w, h, gap, !sideBySide) ? 2 : 1
}

// The pans shown, in their order: all when they fit, else the one in focus
// and the first others in order (the focused one never left out).
function shownPans(ids, focusId, n) {
    if (ids.length <= n) return ids.slice()
    const focusIn = ids.indexOf(focusId) >= 0
    const out = []
    for (const id of ids) {
        // Room kept for the focused one until it is in.
        const room = n - out.length - (focusIn && out.indexOf(focusId) < 0 && id !== focusId ? 1 : 0)
        if (id === focusId || room > 0) out.push(id)
        if (out.length === n) break
    }
    return out
}

// The views' rectangles {x, y, w, h} for n views in a w × h display.
function rects(n, w, h, gap, sideBySide) {
    if (n <= 1) return [{ x: 0, y: 0, w: w, h: h }]
    const halfW = Math.floor((w - gap) / 2)
    const halfH = Math.floor((h - gap) / 2)
    if (n === 2) {
        if (twoSideBySide(w, h, gap, !!sideBySide))
            return [{ x: 0, y: 0, w: halfW, h: h }, { x: w - halfW, y: 0, w: halfW, h: h }]
        return [{ x: 0, y: 0, w: w, h: halfH }, { x: 0, y: h - halfH, w: w, h: halfH }]
    }
    if (n === 3)
        return [{ x: 0, y: 0, w: halfW, h: halfH }, { x: w - halfW, y: 0, w: halfW, h: halfH },
                { x: 0, y: h - halfH, w: w, h: halfH }]
    return [{ x: 0, y: 0, w: halfW, h: halfH }, { x: w - halfW, y: 0, w: halfW, h: halfH },
            { x: 0, y: h - halfH, w: halfW, h: halfH }, { x: w - halfW, y: h - halfH, w: halfW, h: halfH }]
}
