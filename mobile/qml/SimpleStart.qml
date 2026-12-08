import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// The simple start page (Ian Gilchrist VK1HF, Setup › App › Start page):
// the favourite radios alone, one big card each, a tap anywhere on a card
// connects. Everything else of the radio list (this network, every
// SmartLink radio, accounts, by address, the demo radio, the connection
// check, the log, the manual) is behind ⋯ and "Other radios and settings",
// for the many who connect to the same radio or two every time.
Item {
    id: simple

    // The connect page's status line (Connecting…, Cancel, why it failed),
    // shown under the card a connect started from.
    property Component statusComponent
    property string connectFrom: ""
    property bool statusShown: false

    signal connectFavourite(int index)
    signal titleTapped()
    signal menuRequested()
    signal allRadiosRequested()

    // A favourite's card: its own name (Edit my radios) or the radio's
    // nickname, the model small beside it, and the state SmartLink gives.
    function partsOf(fav) {
        const name = fav.name || ""
        const cut = name.indexOf(" — ")
        return { nick: cut > 0 ? name.slice(0, cut) : name, model: cut > 0 ? name.slice(cut + 3) : "" }
    }
    function listed(fav) {
        const radios = Engine.smartLinkRadios
        for (let i = 0; i < radios.length; ++i)
            if (radios[i].serial === fav.serial) return radios[i]
        return null
    }
    // { text, color, dot }: green to connect, amber in use, grey unknown or off.
    function stateOf(fav) {
        if (!fav.canConnect)
            return { text: qsTr("Sign in to %1 first").arg(fav.account), dot: Theme.textDim, dim: true }
        if (!fav.active || Engine.smartLinkState !== "signedIn")
            return { text: qsTr("Tap to connect"), dot: Theme.textDim, dim: false }
        const r = listed(fav)
        if (!r || !r.reachable)
            return { text: qsTr("Offline"), dot: "#4c5966", dim: true }
        const s = r.status || qsTr("Available")
        return { text: s, dot: s.indexOf(qsTr("In use")) === 0 ? Theme.warning : Theme.good, dim: false }
    }
    // The owner on a card only when the device has more than one account and
    // the radio is not on the first (one's own): "K5YZW" of "K5YZW (Ed Ireland)".
    function ownerOf(fav) {
        const accounts = Engine.smartLinkAccounts
        if (accounts.length < 2 || !fav.account || accounts[0].label === fav.account) return ""
        return fav.account.split(" ")[0]
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 2 * Theme.spacing + simple.SafeArea.margins.left
        anchors.rightMargin: 2 * Theme.spacing + simple.SafeArea.margins.right
        anchors.topMargin: 2 * Theme.spacing + simple.SafeArea.margins.top
        anchors.bottomMargin: Theme.spacing + simple.SafeArea.margins.bottom
        spacing: 2 * Theme.spacing

        RowLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 560
            Layout.alignment: Qt.AlignHCenter
            Label {
                objectName: "simpleTitle"
                text: qsTr("OksaSDR")
                color: Theme.text
                font.pixelSize: Theme.px(28)
                font.bold: true
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("OksaSDR, version and updates")
                Accessible.onPressAction: simple.titleTapped()
                TapHandler { onTapped: simple.titleTapped() }
            }
            Item { Layout.fillWidth: true }
            AppButton {
                objectName: "simpleMenu"
                text: "⋯"
                font.pixelSize: Theme.px(24)
                flat: true
                Accessible.name: qsTr("Other radios and settings")
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: simple.menuRequested()
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: cards.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ColumnLayout {
                id: cards
                width: Math.min(parent.width, 560)
                x: (parent.width - width) / 2
                spacing: Theme.spacing + 4
                Repeater {
                    model: Engine.smartLinkFavourites
                    delegate: ColumnLayout {
                        id: card
                        required property int index
                        required property var modelData
                        readonly property var parts: simple.partsOf(modelData)
                        readonly property var st: simple.stateOf(modelData)
                        readonly property bool last: Engine.lastRadioKey === "smartlink:" + modelData.serial
                        readonly property string owner: simple.ownerOf(modelData)
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        ItemDelegate {
                            id: tap
                            objectName: "simpleFavourite" + card.index
                            Layout.fillWidth: true
                            enabled: Engine.connectionState === "idle" && card.modelData.canConnect
                            implicitHeight: Math.max(2 * Theme.touchTarget, implicitContentHeight + topPadding + bottomPadding)
                            topPadding: 16
                            bottomPadding: 16
                            leftPadding: 20
                            rightPadding: 12
                            Accessible.role: Accessible.Button
                            Accessible.name: [card.modelData.alias || card.parts.nick, card.parts.model, card.owner, card.st.text,
                                              card.last ? qsTr("last used") : ""].filter(t => t && t.length > 0).join(", ")
                            Accessible.onPressAction: if (tap.enabled) tap.clicked()
                            background: Rectangle {
                                color: tap.down ? Theme.surfaceRaised : Theme.surface
                                radius: 18
                                border.width: card.last ? 2 : 0
                                border.color: Theme.accent
                            }
                            contentItem: RowLayout {
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 10
                                        Label {
                                            Accessible.ignored: true
                                            text: card.modelData.alias || card.parts.nick
                                            color: Theme.text
                                            font.pixelSize: Theme.px(28)
                                            font.bold: true
                                            elide: Text.ElideRight
                                            Layout.maximumWidth: tap.availableWidth * 0.7
                                        }
                                        Label {
                                            Accessible.ignored: true
                                            text: [card.parts.model, card.owner].filter(t => t.length > 0).join(" · ")
                                            color: Theme.textDim
                                            font.pixelSize: Theme.px(14)
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                    RowLayout {
                                        spacing: 8
                                        Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: card.st.dot }
                                        Label {
                                            Accessible.ignored: true
                                            text: card.st.text
                                            color: card.st.dim ? Theme.textDim : Theme.text
                                            font.pixelSize: Theme.px(16)
                                        }
                                        Label {
                                            Accessible.ignored: true
                                            visible: card.last
                                            text: qsTr("· last used")
                                            color: Theme.textDim
                                            font.pixelSize: Theme.px(16)
                                        }
                                    }
                                }
                                Label {
                                    Accessible.ignored: true
                                    text: "›"
                                    color: tap.enabled ? Theme.textDim : Theme.surfaceRaised
                                    font.pixelSize: Theme.px(34)
                                }
                            }
                            onClicked: simple.connectFavourite(card.index)
                        }
                        Loader {
                            Layout.fillWidth: true
                            active: simple.connectFrom === "favourite:" + card.index && simple.statusShown
                            visible: active
                            sourceComponent: simple.statusComponent
                        }
                    }
                }
                // A start's wait for the radio used last, or a session from
                // elsewhere: the status with no card to stand under.
                Loader {
                    Layout.fillWidth: true
                    active: simple.connectFrom.indexOf("favourite:") !== 0 && simple.statusShown
                    visible: active
                    sourceComponent: simple.statusComponent
                }
            }
        }

        ItemDelegate {
            objectName: "simpleAllRadios"
            Layout.alignment: Qt.AlignHCenter
            implicitHeight: Theme.touchTarget
            background: Item {}
            contentItem: Label {
                text: qsTr("Other radios and settings ›")
                color: Theme.textDim
                font.pixelSize: Theme.px(16)
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            onClicked: simple.menuRequested()
        }
    }
}
