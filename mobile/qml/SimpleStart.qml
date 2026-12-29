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
// Roadmap 385 (the user's B on the pictures, 2026-12-14): every kind of
// radio one has, not the SmartLink favourites alone: the radios saved by
// address (a Tailscale or home network address, with their own names) and
// the ones found on this network, each once; on a tablet the cards side by
// side across the page.
Item {
    id: simple

    // The connect page's status line (Connecting…, Cancel, why it failed),
    // shown under the card a connect started from.
    property Component statusComponent
    property string connectFrom: ""
    property bool statusShown: false

    signal connectFavourite(int index)
    signal connectSaved(string address)
    signal connectFound(int row)
    // The cards on the page (the connect page shows this page only with one).
    readonly property int cardCount: favRep.count + savedVisible + foundVisible
    property int savedVisible: 0
    property int foundVisible: 0
    // A found radio already on a card by its address or its SmartLink serial
    // is not shown twice.
    function savedAddress(addr) {
        const saved = Engine.savedRadios
        for (let i = 0; i < saved.length; ++i)
            if ((saved[i].address || "").toLowerCase() === (addr || "").toLowerCase()) return true
        return false
    }
    function favouriteSerial(serial) {
        const favs = Engine.smartLinkFavourites
        for (let i = 0; i < favs.length; ++i)
            if (favs[i].serial === serial) return true
        return false
    }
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
        // At home SmartLink does not carry the voice (roadmap 596 (b)).
        if (r.ownNetwork)
            return r.homeAddress ? { text: qsTr("On your own network"), dot: Theme.good, dim: false }
                                 : { text: qsTr("On your own network: use its IP address"), dot: Theme.warning, dim: false }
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

    // A card of a saved or found radio, as the favourites' (roadmap 385).
    component SimpleCard: ColumnLayout {
        id: sc
        property string title
        property string detail
        property string stateText
        property color stateDot
        property bool last: false
        property string statusKey
        // Its station buttons' key (roadmap 413), "" for none.
        property string station
        signal tapped()
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: Theme.spacing / 2
        ItemDelegate {
            id: scTap
            Layout.fillWidth: true
            enabled: Engine.connectionState === "idle"
            implicitHeight: Math.max(2 * Theme.touchTarget, implicitContentHeight + topPadding + bottomPadding)
            topPadding: 16
            bottomPadding: 16
            leftPadding: 20
            rightPadding: 12
            Accessible.role: Accessible.Button
            Accessible.name: [sc.title, sc.detail, sc.stateText, sc.last ? qsTr("last used") : ""].filter(t => t && t.length > 0).join(", ")
            Accessible.onPressAction: if (scTap.enabled) scTap.clicked()
            background: Rectangle {
                color: scTap.down ? Theme.surfaceRaised : Theme.surface
                radius: 18
                border.width: sc.last ? 2 : 0
                border.color: Theme.accent
                RealPaint { radius: parent.radius; rim: !sc.last }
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
                            text: sc.title
                            color: Theme.text
                            font.pixelSize: Theme.px(28)
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.maximumWidth: scTap.availableWidth * 0.7
                        }
                        Label {
                            Accessible.ignored: true
                            text: sc.detail
                            color: Theme.textDim
                            font.pixelSize: Theme.px(14)
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                    RowLayout {
                        spacing: 8
                        Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: sc.stateDot }
                        Label {
                            Accessible.ignored: true
                            text: sc.stateText
                            color: Theme.text
                            font.pixelSize: Theme.px(16)
                            // A long state is read whole on the smallest phone too.
                            wrapMode: Text.Wrap
                            Layout.preferredWidth: Math.min(Math.ceil(implicitWidth), scTap.availableWidth - Theme.px(60)
                                                            - (lastUsed.visible ? lastUsed.implicitWidth + 8 : 0))
                        }
                        Label {
                            id: lastUsed
                            Accessible.ignored: true
                            visible: sc.last
                            text: qsTr("· last used")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(16)
                        }
                    }
                }
                Label {
                    Accessible.ignored: true
                    text: "›"
                    color: scTap.enabled ? Theme.textDim : Theme.surfaceRaised
                    font.pixelSize: Theme.px(34)
                }
            }
            onClicked: sc.tapped()
        }
        StationButtons {
            Layout.fillWidth: true
            radio: sc.station
            radioName: sc.title
        }
        Loader {
            Layout.fillWidth: true
            active: simple.connectFrom === sc.statusKey && simple.statusShown
            visible: active
            sourceComponent: simple.statusComponent
        }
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
            // What does this do, for a finger (WhatIsThis.qml).
            AppButton {
                objectName: "whatIsThisStart"
                text: "?"
                font.pixelSize: Theme.px(20)
                font.bold: true
                flat: true
                checked: Theme.asking
                Accessible.name: qsTr("What does this do")
                Layout.preferredWidth: Theme.touchTarget
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Theme.asking = !Theme.asking
            }
            AppButton {
                property bool opensView: true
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

        LinkWaiting { Layout.fillWidth: true }

        Flickable {
            id: cardsFlick
            objectName: "simpleCards"
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: cards.implicitHeight
            clip: true
            // Pulled down past its top it checks for a new version (403),
            // where the app looks for its own updates.
            boundsBehavior: Engine.updateCheckBuilt ? Flickable.DragOverBounds : Flickable.StopAtBounds
            GridLayout {
                id: cards
                width: parent.width
                // A tablet's width holds two or three cards side by side.
                columns: Math.max(1, Math.min(3, Math.floor(width / 380)))
                columnSpacing: Theme.spacing + 4
                rowSpacing: Theme.spacing + 4
                Repeater {
                    id: favRep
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
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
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
                                RealPaint { radius: parent.radius; rim: !card.last }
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
                                            // A long state is read whole on the smallest phone too.
                                            wrapMode: Text.Wrap
                                            Layout.preferredWidth: Math.min(Math.ceil(implicitWidth), tap.availableWidth - Theme.px(60)
                                                                            - (favLast.visible ? favLast.implicitWidth + 8 : 0))
                                        }
                                        Label {
                                            id: favLast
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
                        StationButtons {
                            Layout.fillWidth: true
                            radio: "smartlink:" + card.modelData.serial
                            radioName: card.modelData.alias || simple.partsOf(card.modelData).nick
                        }
                        Loader {
                            Layout.fillWidth: true
                            active: simple.connectFrom === "favourite:" + card.index && simple.statusShown
                            visible: active
                            sourceComponent: simple.statusComponent
                        }
                    }
                }
                // Roadmap 385: the radios saved by address.
                Repeater {
                    id: savedRep
                    model: Engine.savedRadios
                    onItemAdded: simple.savedVisible = count
                    onItemRemoved: simple.savedVisible = count
                    delegate: SimpleCard {
                        required property int index
                        required property var modelData
                        readonly property string learned: modelData.radio || ""
                        readonly property int cut: learned.indexOf(" — ")
                        objectName: "simpleSaved" + index
                        title: modelData.name || (cut > 0 ? learned.slice(0, cut) : learned) || modelData.address
                        detail: [cut > 0 ? learned.slice(cut + 3) : "", title === modelData.address ? "" : modelData.address]
                                .filter(t => t.length > 0).join(" · ")
                        stateText: qsTr("Tap to connect")
                        stateDot: Theme.textDim
                        last: Engine.lastRadioKey.toLowerCase() === ("address:" + modelData.address).toLowerCase()
                        statusKey: "saved:" + modelData.address
                        station: Engine.savedStationKey(modelData.address)
                        onTapped: simple.connectSaved(modelData.address)
                    }
                }
                // Roadmap 385: the radios found on this network (not the demo
                // radio, not one already on a card above).
                Repeater {
                    id: foundRep
                    model: Engine.radios
                    function countShown() {
                        let n = 0
                        for (let i = 0; i < count; ++i)
                            if (itemAt(i) && itemAt(i).shown) ++n
                        simple.foundVisible = n
                    }
                    onItemAdded: Qt.callLater(countShown)
                    onItemRemoved: Qt.callLater(countShown)
                    delegate: SimpleCard {
                        required property int index
                        required property string serial
                        required property string nickname
                        required property string model
                        required property string name
                        required property string address
                        required property string transport
                        required property bool inUse
                        readonly property bool shown: transport !== "sim" && !simple.savedAddress(address)
                                                      && !simple.favouriteSerial(serial)
                        onShownChanged: Qt.callLater(foundRep.countShown)
                        visible: shown
                        objectName: "simpleFound" + index
                        title: nickname.length > 0 ? nickname : (model.length > 0 ? model : name)
                        detail: [nickname.length > 0 ? model : "", address].filter(t => t.length > 0).join(" · ")
                        stateText: inUse ? qsTr("On this network, in use") : qsTr("On this network")
                        stateDot: inUse ? Theme.warning : Theme.good
                        last: Engine.lastRadioKey === "found:" + serial
                        statusKey: "lan:" + index
                        onTapped: simple.connectFound(index)
                    }
                }
                // A start's wait for the radio used last, or a session from
                // elsewhere: the status with no card to stand under.
                Loader {
                    Layout.fillWidth: true
                    Layout.columnSpan: cards.columns
                    active: simple.connectFrom.indexOf("favourite:") !== 0 && simple.connectFrom.indexOf("saved:") !== 0
                            && simple.connectFrom.indexOf("lan:") !== 0 && simple.statusShown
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
    // Roadmap 403: a pull down on the cards checks for a new version.
    PullToCheck {
        parent: cardsFlick
        flick: cardsFlick
    }
}
