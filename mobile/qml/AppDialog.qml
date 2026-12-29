import QtQuick
import QtQuick.Controls
import AetherMobile

// Roadmap 460 (Juan Carlos EA5WA, GitHub #28: "Yes/No message in the
// Disconnection menu are interchanged on windows and Android versions"; the
// user, 2026-12-20: "2 kaikk samaa"): a question's standard buttons in the
// same order on every platform, the answer that acts (Yes, OK) on the right
// as on the phones and the Mac. Qt's own Dialog lays them out by the
// system's rule, so Windows and Linux had Yes first. Otherwise the same as
// Dialog (the Basic style's footer, shown only when it has buttons).
Dialog {
    id: dialog
    // The real look's plate where the dialog has no background of its own (the
    // style's has square corners).
    readonly property Item plate: RealOver { of: dialog.background && dialog.background.radius === 0 ? dialog.background : null }
    footer: DialogButtonBox {
        visible: count > 0
        buttonLayout: DialogButtonBox.MacLayout
    }
}
