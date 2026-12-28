import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A small chooser: a title over the options as the app's buttons, the
// current one checked. Picking one emits picked() and closes.
Popup {
    id: chooser
    property string title: ""
    property var options: []
    property string current: ""
    // What an option is shown as, where not as itself (564: an antenna port
    // with the user's own name). picked() gives the option.
    property var label: (option) => option
    readonly property int longest: {
        let n = 0
        for (const o of options) n = Math.max(n, String(label(o)).length)
        return n
    }
    readonly property bool named: options.some((o) => label(o) !== o)
    signal picked(string name)
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => chooser.title)
    // Modal without dimming: a tap outside only closes it (on the button that
    // opened it too), and never reaches the spectrum below to retune.
    modal: true
    dim: false

    margins: Theme.spacing

    // Above the window's unsafe bottom (Android's navigation bar or a

    // OnePlus taskbar; the home indicator), as the pages keep: a tall

    // panel scrolls instead of going under it.

    bottomMargin: Theme.spacing + (parent && parent.Window.contentItem ? parent.Window.contentItem.SafeArea.margins.bottom : 0)
    padding: Theme.spacing
    background: Rectangle {
        color: Theme.surface
        border.color: Theme.surfaceRaised
        radius: Theme.radius
        RealPaint {}
    }
    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2
        Label {
            visible: chooser.title.length > 0
            text: chooser.title
            Accessible.role: Accessible.Heading
            color: Theme.textDim
            font.pixelSize: Math.round(Theme.buttonFont * 0.85)
        }
        GridLayout {
            // Four of a port's short name in a row, two of a long one.
            columns: Math.min(chooser.longest > 9 ? 2 : 4, Math.max(1, chooser.options.length))
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: chooser.options
                delegate: AppButton {
                    required property string modelData
                    text: chooser.label(modelData)
                    checked: chooser.current === modelData
                    focusPolicy: Qt.NoFocus
                    // Wider only for a longer name (KIWI:<receiver>, roadmap
                    // 50), up to most of the window.
                    Layout.preferredWidth: Math.max(Theme.buttonWidth * 0.9, 64, Math.min(implicitWidth, Theme.windowWidth * 0.6))
                                           + (chooser.named ? Theme.spacing : 0)
                    // A column of names is one width, the short ones too.
                    Layout.fillWidth: chooser.named
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: {
                        chooser.picked(modelData)
                        chooser.close()
                    }
                }
            }
        }
    }
}
