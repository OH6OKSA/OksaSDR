.pragma library

// Roadmap 564: an antenna port as the user has named it (Radio Setup > RX).
// names: Engine.antennaNames, {port: name}. A port without a name, and a
// KIWI: receiver, is itself.

// For the main screen's row: six characters at most, as on the desktop.
// Roadmap 413 (d): another FlexRadio of the operator's by its name alone.
function antennaShort(port, names) {
    const own = port.startsWith("FLEX:") ? port.substring(5) : names ? names[port] : undefined
    if (!own) return port
    return own.length > 6 ? own.substring(0, 5).trim() + "\u2026" : own
}

// For the lists and the screen reader: the name with its port.
function antennaFull(port, names) {
    const own = names ? names[port] : undefined
    return own ? own + " (" + port + ")" : port
}
