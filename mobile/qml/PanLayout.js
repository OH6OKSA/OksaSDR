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
// side, and at most two show there.

// The least height of a view over another (px): under it they go side by side.
const kMinViewHeight = 150
// At most this many views (the FLEX-6600's four panadapters; others stay
// narrow, unseen, as today's hidden pans).
const kMaxViews = 4

// How many views fit `count` pans in a w × h display (gap between views).
function viewCount(count, w, h, gap) {
    if (count <= 1 || w <= 0 || h <= 0) return 1
    const small = (h - gap) / 2 < kMinViewHeight
    return Math.min(count, small ? 2 : kMaxViews)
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
    const small = (h - gap) / 2 < kMinViewHeight
    if (n === 2) {
        if (sideBySide || small)
            return [{ x: 0, y: 0, w: halfW, h: h }, { x: w - halfW, y: 0, w: halfW, h: h }]
        return [{ x: 0, y: 0, w: w, h: halfH }, { x: 0, y: h - halfH, w: w, h: halfH }]
    }
    if (n === 3)
        return [{ x: 0, y: 0, w: halfW, h: halfH }, { x: w - halfW, y: 0, w: halfW, h: halfH },
                { x: 0, y: h - halfH, w: w, h: halfH }]
    return [{ x: 0, y: 0, w: halfW, h: halfH }, { x: w - halfW, y: 0, w: halfW, h: halfH },
            { x: 0, y: h - halfH, w: halfW, h: halfH }, { x: w - halfW, y: h - halfH, w: halfW, h: halfH }]
}
