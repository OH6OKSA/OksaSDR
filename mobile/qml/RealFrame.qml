import QtQuick
import AetherMobile

// The Maestro's display in its frame (real look): black, and light with the
// light theme, whose dark blue mode and values are read on it.
Rectangle {
    radius: 9
    color: Theme.light ? "#e6eaee" : "#0a0c0f"
    RealLight { pic: "screen"; pad: 5; edge: 44 }
}
