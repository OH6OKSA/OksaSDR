import QtQuick
import AetherMobile

// A meter's lit window in the real look: the panel's own, the KX3's amber,
// the Radio face's warm paper.
Rectangle {
    radius: 6
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.lcd ? "#ffb23e" : Theme.warm ? "#fbeccb" : Theme.light ? "#ffffff" : "#1c242d" }
        GradientStop { position: 1; color: Theme.lcd ? "#f0982a" : Theme.warm ? "#e7c88f" : Theme.light ? "#e9edf1" : "#0f1419" }
    }
    RealLight { pic: "well"; pad: 3; edge: 36 }
}
