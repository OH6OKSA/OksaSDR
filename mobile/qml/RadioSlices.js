.pragma library

// Roadmap 413 (a): the slices of both radios in one row, the first radio's
// first. By id, not the slices themselves: a tuning step (each sends
// slicesChanged) updates a button in place instead of making it again (the
// Ulanzi Dial on Linux stood still ~0.1 s a step, 2026-12-07).
function list(engine) {
    const own = engine.sliceIds.map(id => ({ radio: engine, id: id }))
    const other = engine.other
    if (!other || other.connectionState !== "connected")
        return own
    const theirs = other.sliceIds.map(id => ({ radio: other, id: id }))
    return engine.second ? theirs.concat(own) : own.concat(theirs)
}

function slice(entry) {
    return entry.radio.slices.find(s => s.id === entry.id) || ({})
}
