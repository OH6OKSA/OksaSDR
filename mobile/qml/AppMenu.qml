import QtQuick
import QtQuick.Controls
import AetherMobile

// Menu as the style draws it, with the real look's plate (roadmap 566, 574).
Menu {
    id: menu
    readonly property Item plate: RealOver { of: menu.background }
}
