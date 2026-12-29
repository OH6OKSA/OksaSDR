import QtQuick
import QtQuick.Controls
import AetherMobile
import QtQuick.Layouts

// Radio chooser: radios on this network, SmartLink (remote) radios, and a
// connect-by-address field. Scrolls so it fits a phone.
Page {
    id: page
    background: Rectangle { color: Theme.background; RealPaint { plate: false } }
    // + Account pressed: the sign-in form for another SmartLink account,
    // the signed-in one kept until it succeeds.
    property bool addingAccount: false
    // Roadmap 288: the radio row a connect started from ("lan:2",
    // "smartlink:0", "favourite:1", "saved:ADDRESS"), "" for none known.
    property string connectFrom: ""
    readonly property bool statusShown: Engine.connectionState !== "idle" || Engine.lastError.length > 0
                                        || Engine.disconnectCause.length > 0 || Engine.startConnectWaiting.length > 0
    // The simple start page (SimpleStart.qml, Setup › App): the favourites
    // alone, this full list behind its ⋯ (showAll) until the next connect.
    property bool showAll: false
    // Roadmap 385: shown with any radio on it (favourites, saved by
    // address, found on this network).
    readonly property bool simpleShown: Engine.simpleStart && simpleStart.cardCount > 0
                                        && !page.showAll && !page.addingAccount
    Connections {
        target: Engine
        function onSmartLinkChanged() {
            if (Engine.smartLinkState === "signingIn")
                page.addingAccount = false
        }
        function onConnectionStateChanged() {
            if (Engine.connectionState === "connected")
                page.showAll = false
        }
    }

    // Roadmap 596 (b): what a SmartLink radio's card says at home, on the
    // radio's own network, "" elsewhere.
    function ownNetworkText(radio) {
        if (!radio.ownNetwork) return ""
        return radio.homeAddress ? qsTr("On your own network")
                                 : qsTr("On your own network: connect by its IP address, below")
    }

    // One tappable radio row (LAN or SmartLink).
    // A radio to connect to: a raised card with an accent edge and a
    // Connect chip, so it reads as something to tap (a tester took the plain
    // row for a label).
    component RadioRow: ItemDelegate {
        id: row
        property string title
        property string subtitle
        // A third line when there is one (a saved radio's address, which the
        // radio's own name otherwise pushed out of sight: Mike VA3MW).
        property string detail
        // The second line is advice to act on (roadmap 596 (b)): in the
        // warning colour, on two lines when it needs them.
        property bool advice: false
        // The second line is read whole: on a narrow page it gets a row of
        // its own when it does not fit beside "Connect ›".
        property bool whole: advice
        // The title as a screen reader says it: a favourite's "★ " is read
        // "black star", so its card says "Favourite" instead.
        property string spokenTitle: title
        // One button for VoiceOver and TalkBack: the card's lines in one
        // name (an ItemDelegate's name comes from text, which is not set),
        // what it shows as a state ("in use", "not reachable") with them,
        // and a double tap connecting as a tap does.
        Accessible.role: Accessible.Button
        Accessible.name: [spokenTitle, subtitle, detail].filter(t => t && t.length > 0).join(", ")
        Accessible.onPressAction: if (row.enabled) row.clicked()
        Layout.fillWidth: true
        // Taller with a large system text size (Android's font size), so the
        // lines stay inside the card (Ian Gilchrist VK1HF).
        implicitHeight: Math.max(2 * Theme.touchTarget + (detail.length > 0 ? 18 : 0),
                                 implicitContentHeight + topPadding + bottomPadding)
        enabled: Engine.connectionState === "idle"
        background: Rectangle {
            color: row.down ? Qt.lighter(Theme.surfaceRaised, 1.3) : Theme.surfaceRaised
            radius: Theme.radius
            border.width: 2
            border.color: row.enabled ? Theme.accent : Theme.surface
            opacity: row.enabled ? 1.0 : 0.6
            RealPaint { rim: false }
        }
        // On a narrow page (page.stackCards) the name has the card's first
        // row for itself, on two lines when it needs them, and "Connect ›"
        // sits under it beside the second line: beside the chip a 344 pt
        // screen left the name room for "★ OT…" at a large text size, and
        // for half a name at any (Ian Gilchrist VK1HF; roadmap 164).
        property bool stacked: false
        FontMetrics { id: lineMetrics; font.pixelSize: Theme.px(15) }
        readonly property bool ownLine: whole && lineMetrics.advanceWidth(subtitle) > availableWidth - 2 * Theme.spacing
                                        - Theme.spacing - chipMetrics.advanceWidth(qsTr("Connect ›"))
        contentItem: Loader { sourceComponent: row.stacked ? stackedContent : besideContent }
        Component {
            id: besideContent
            RowLayout {
                spacing: Theme.spacing
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { Accessible.ignored: true; text: row.title; color: Theme.text; font.pixelSize: Theme.px(20); elide: Text.ElideRight; Layout.fillWidth: true }
                    Label { Accessible.ignored: true; text: row.subtitle; visible: text.length > 0; color: row.advice ? Theme.warning : Theme.textDim; font.pixelSize: Theme.px(15); wrapMode: row.advice ? Text.Wrap : Text.NoWrap; maximumLineCount: row.advice ? 3 : 1; elide: Text.ElideRight; Layout.fillWidth: true }
                    Label { Accessible.ignored: true; text: row.detail; visible: text.length > 0; color: Theme.textDim; font.pixelSize: Theme.px(15); elide: Text.ElideRight; Layout.fillWidth: true }
                }
                ConnectChip { visible: row.enabled; down: row.down }
            }
        }
        Component {
            id: stackedContent
            ColumnLayout {
                spacing: 2
                Label {
                    Accessible.ignored: true
                    text: row.title
                    color: Theme.text
                    font.pixelSize: Theme.px(20)
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label { Accessible.ignored: true; text: row.subtitle; visible: row.ownLine; color: row.advice ? Theme.warning : Theme.textDim; font.pixelSize: Theme.px(15); wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight; Layout.fillWidth: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { Accessible.ignored: true; text: row.subtitle; visible: text.length > 0 && !row.ownLine; color: row.advice ? Theme.warning : Theme.textDim; font.pixelSize: Theme.px(15); wrapMode: row.advice ? Text.Wrap : Text.NoWrap; maximumLineCount: row.advice ? 3 : 1; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { Accessible.ignored: true; text: row.detail; visible: text.length > 0; color: Theme.textDim; font.pixelSize: Theme.px(15); elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                    ConnectChip { visible: row.enabled; down: row.down }
                }
            }
        }
    }

    // "Connect ›" on a radio's card, beside the name or under it. Its text
    // keeps the buttons' size at a large text size (the proposal's part (b),
    // chosen by the user on 2026-11-25: "164b mukaan").
    component ConnectChip: Rectangle {
        property bool down: false
        implicitWidth: chipLabel.implicitWidth + 2 * Theme.spacing
        implicitHeight: Theme.touchTarget * 0.8
        radius: Theme.radius
        color: down ? Theme.buttonFaceDown : Theme.buttonFace
        Label {
            id: chipLabel
            Accessible.ignored: true
            anchors.centerIn: parent
            text: qsTr("Connect ›")
            color: Theme.buttonText
            // A button's text: it keeps its size at a large system text
            // size, as the page's other buttons do (roadmap 164 b). Grown
            // with the text it took the room from the line beside it: at
            // 135 % on a narrow phone "Available" read "Avail…".
            font.pixelSize: Math.round(16 * Theme.bigScale)
        }
    }

    // The room the narrowest card on the page (a SmartLink radio's: inside
    // the box, ☆ beside it) leaves a name beside "Connect ›". Under some 23
    // characters of it (12 em), every card gives the name its own row
    // (RadioRow.stacked): each phone upright, a narrow Split View pane, and
    // wider windows only at a large text size. One rule for the page, so its
    // cards look alike and none changes as a radio appears.
    FontMetrics { id: chipMetrics; font.pixelSize: Theme.px(16) }
    readonly property real nameRoomBeside: Math.min(scroll.availableWidth, 560)
                                           - 2 * Theme.spacing                  // the SmartLink box's margins
                                           - Theme.spacing - Theme.touchTarget  // ☆ or ✎ beside the card
                                           - 24                                 // the card's own padding (Basic style)
                                           - Theme.spacing - (chipMetrics.advanceWidth(qsTr("Connect ›")) + 2 * Theme.spacing)
    readonly property bool stackCards: nameRoomBeside < 12 * Theme.px(20)

    SimpleStart {
        id: simpleStart
        anchors.fill: parent
        visible: page.simpleShown
        statusComponent: connectStatusComp
        connectFrom: page.connectFrom
        statusShown: page.statusShown
        onConnectFavourite: (index) => { page.connectFrom = "favourite:" + index; Engine.connectSmartLinkFavourite(index) }
        onConnectSaved: (address) => { page.connectFrom = "saved:" + address; Engine.connectToAddress(address) }
        onConnectFound: (row) => { page.connectFrom = "lan:" + row; Engine.connectToRadio(row) }
        onMenuRequested: startMenu.open()
    }
    StartMenu {
        id: startMenu
        onAllRadios: page.showAll = true
        onEditRadios: editRadios.open()
        onCheckConnection: { Engine.checkConnection(); connectionCheck.open() }
        onOpenLog: logPage.open()
        onOpenSupport: logPage.support()
        onOpenAlerts: alertPage.open()
    }
    EditRadios {
        id: editRadios
        onEditSaved: (index, radio) => radioEditor.edit(index, radio)
        onEditFavourite: (index, radio) => radioEditor.editFavourite(index, radio)
    }

    // Roadmap 403: a pull down on the radio list checks for a new version
    // (where the app looks for its own updates).
    Binding {
        target: scroll.contentItem
        property: "boundsBehavior"
        value: Flickable.DragOverBounds
        when: Engine.updateCheckBuilt
    }
    PullToCheck {
        parent: scroll
        flick: scroll.contentItem
    }

    PageScroll {
        id: scroll
        objectName: "connectScroll"
        visible: !page.simpleShown
        anchors.fill: parent
        // Clear of the notch / Dynamic Island and the home indicator.
        // The page's safe area, not the ScrollView's own: margins taken from
        // the item they move made a binding loop (logged on iPad).
        anchors.leftMargin: 2 * Theme.spacing + page.SafeArea.margins.left
        anchors.rightMargin: 2 * Theme.spacing + page.SafeArea.margins.right
        anchors.topMargin: 2 * Theme.spacing + page.SafeArea.margins.top
        anchors.bottomMargin: Theme.spacing + page.SafeArea.margins.bottom

        // At most a phone-and-a-half wide, centred: on an iPad, a Mac or an
        // external display the rows ran the window's whole width.
        ColumnLayout {
            width: Math.min(scroll.availableWidth, 560)
            x: (scroll.availableWidth - width) / 2
            spacing: Theme.spacing

            // Back to the simple start page from the full list.
            AppButton {
                objectName: "backToMyRadios"
                visible: Engine.simpleStart && simpleStart.cardCount > 0 && page.showAll
                text: qsTr("‹ My radios")
                focusPolicy: Qt.NoFocus
                onClicked: page.showAll = false
            }
            RowLayout {
                Layout.fillWidth: true
                // Smaller to fit beside the version and the buttons: with a
                // large system text size it ran over the version (Ian VK1HF).
                // The title and the version on one baseline (roadmap 279): a
                // title shrunk to fit is drawn at the top of its box, and the
                // version, centred in the row, sat lower than it.
                Label {
                    text: qsTr("OksaSDR")
                    color: Theme.text
                    font.pixelSize: Theme.px(34)
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 16
                    // Shrunk, in the middle of its box (the row's), not at its top.
                    verticalAlignment: versionUnder.visible ? Text.AlignTop : Text.AlignVCenter
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignBaseline
                    // A tap on the name opens the app's own site (roadmap 276 A,
                    // Ian Gilchrist VK1HF): what OksaSDR is, the manual, the
                    // downloads. Only the name is the target, not the free room
                    // beside it.
                    Accessible.role: Accessible.Link
                    objectName: "connectTitleLink"
                    Accessible.name: qsTr("OksaSDR, the app's own site")
                    Accessible.onPressAction: Qt.openUrlExternally("https://oksasdr.com")
                    Item {
                        width: parent.contentWidth
                        height: parent.height
                        TapHandler { onTapped: Qt.openUrlExternally("https://oksasdr.com") }
                    }
                    // The narrowest phones: under the name, as beside it the
                    // name ran over it.
                    Label {
                        id: versionUnder
                        visible: page.width < 350
                        anchors.bottom: parent.bottom
                        text: "v" + Engine.appVersion
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        font.bold: false
                    }
                }
                Label {
                    visible: !versionUnder.visible
                    text: "v" + Engine.appVersion
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    Layout.alignment: Qt.AlignBaseline
                }
                AppButton { text: qsTr("Manual"); onClicked: Qt.openUrlExternally(Engine.manualUrl) }
                AppButton { objectName: "startAlerts"; text: qsTr("Alerts"); onClicked: alertPage.open() }
                AppButton { text: qsTr("Log"); onClicked: logPage.open() }
            }

            // Cancel beside Connecting…: a connect (or a dropped session's
            // retry) that does not come through no longer holds the page.
            // Roadmap 288 (the user, 2026-12-03): Connecting…, its Cancel and a
            // failed connect's reason open under the radio row tapped
            // (page.connectFrom), where the eye is; here at the top only when
            // no row is known (a start's wait, a session from elsewhere).
            Component {
                id: connectStatusComp
                RowLayout {
                    Layout.fillWidth: true
                    // Roadmap 138: a session that ended without the operator's
                    // Disconnect says why (the radio, SmartLink, the network).
                    readonly property string ended: Engine.disconnectCause.length > 0
                                                    ? qsTr("The connection ended: %1.").arg(Engine.disconnectCause) : ""
                    // Roadmap 189: at a start with "connect to the radio used
                    // last" chosen, the wait for that radio shows here, with
                    // the same Cancel.
                    readonly property bool waiting: Engine.connectionState === "idle" && Engine.startConnectWaiting.length > 0
                    spacing: 12
                    Label {
                        objectName: "connectStatus"
                        Layout.fillWidth: true
                        text: parent.waiting ? qsTr("Waiting for %1…").arg(Engine.startConnectWaiting)
                              : Engine.connectionState === "connecting"
                              ? (parent.ended.length > 0 ? qsTr("Connecting again… (%1)").arg(Engine.disconnectCause) : qsTr("Connecting…"))
                              // The link's own error for a session that was up: said
                              // as its end ("The connection ended: ...").
                              : Engine.lastError.length > 0 && Engine.lastError !== Engine.disconnectCause ? Engine.lastError
                              : parent.ended.length > 0 ? parent.ended : Engine.lastError
                        color: Engine.connectionState === "connecting" || parent.waiting ? Theme.textDim : Theme.warning
                        font.pixelSize: Theme.px(17)
                        wrapMode: Text.Wrap
                    }
                    AppButton {
                        objectName: "cancelConnect"
                        visible: Engine.connectionState === "connecting" || parent.waiting
                        text: qsTr("Cancel")
                        focusPolicy: Qt.NoFocus
                        onClicked: parent.waiting ? Engine.cancelStartConnect() : Engine.disconnectRadio("Cancel on the connect page")
                    }
                }
            }
            LinkWaiting { Layout.fillWidth: true }
            Loader {
                Layout.fillWidth: true
                active: page.connectFrom === "" && page.statusShown
                visible: active
                sourceComponent: connectStatusComp
            }
            // The connection doctor: what blocks the connection, step by step
            // (MobileEngineDoctor.cpp). Offered after a failed connect, and
            // always for the last radio tried.
            // The demo radio's switch at the right of this row (roadmap 277,
            // the user 2026-12-03: the room beside Check the connection was
            // free; the top row was too tight on a phone and the network's
            // heading line keeps only its heading).
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "checkConnection"
                    // Shown while a connect runs too, only not pressable: the
                    // row keeps its place, and Demo is not left alone on it
                    // (roadmap 288).
                    enabled: Engine.connectionState === "idle" && Engine.startConnectWaiting.length === 0
                    text: Engine.lastError.length > 0 ? qsTr("Why? Check the connection") : qsTr("Check the connection")
                    focusPolicy: Qt.NoFocus
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: {
                        Engine.checkConnection()
                        connectionCheck.open()
                    }
                }
                // Roadmap 421 (Eddie K3CU: "pull up your log without connecting
                // the radio"): the contact log without a radio, in this row's
                // free room (as Demo, 277), while there is a log.
                AppButton {
                    objectName: "logbookOpen"
                    visible: Engine.qsoCount > 0
                    text: qsTr("Logbook")
                    focusPolicy: Qt.NoFocus
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: logbookDialog.open()
                }
                Item { Layout.fillWidth: true }
                // What does this do, for a finger (WhatIsThis.qml), as on the
                // simple start page; the narrowest phones' row is full.
                AppButton {
                    objectName: "whatIsThisStart"
                    visible: page.width >= 350
                    text: "?"
                    font.bold: true
                    checked: Theme.asking
                    Accessible.name: qsTr("What does this do")
                    focusPolicy: Qt.NoFocus
                    Layout.preferredWidth: Theme.touchTarget
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: Theme.asking = !Theme.asking
                }
                // Lit while the demo radio is listed under On this network.
                AppButton {
                    objectName: "demoRadioShown"
                    text: qsTr("Demo")
                    checked: Engine.showDemoRadio
                    Accessible.name: Engine.showDemoRadio ? qsTr("Demo radio, shown") : qsTr("Demo radio, hidden")
                    focusPolicy: Qt.NoFocus
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: Engine.showDemoRadio = !Engine.showDemoRadio
                }
            }

            // ---- This network ----
            // The demo radio's switch is on Check the connection's row (277).
            Label {
                text: Engine.lanRadioCount > 0 || (Engine.showDemoRadio && Engine.radios.count > 0)
                      ? qsTr("On this network") : qsTr("Searching this network…")
                Accessible.role: Accessible.Heading
                color: Theme.textDim
                font.pixelSize: Theme.px(17)
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Repeater {
                model: Engine.radios
                delegate: ColumnLayout {
                    id: lanRow
                    required property int index
                    required property string name
                    required property string nickname
                    required property string model
                    required property string address
                    required property string version
                    required property string transport
                    required property bool inUse
                    visible: transport !== "sim" || Engine.showDemoRadio
                    Layout.fillWidth: true
                    spacing: Theme.spacing / 2
                    RadioRow {
                        objectName: (lanRow.transport === "sim" ? "demoRadio" : "lanRadio") + lanRow.index
                        Layout.fillWidth: true
                        stacked: page.stackCards
                        title: (lanRow.nickname.length > 0 ? lanRow.nickname + " — " : "") + (lanRow.model.length > 0 ? lanRow.model : lanRow.name)
                        subtitle: lanRow.transport === "sim"
                                  ? qsTr("Built-in demo radio (receive only)")
                                  : lanRow.address + "   v" + lanRow.version + (lanRow.inUse ? qsTr("   in use") : "")
                        onClicked: { page.connectFrom = "lan:" + lanRow.index; Engine.connectToRadio(lanRow.index) }
                    }
                    Loader {
                        Layout.fillWidth: true
                        active: page.connectFrom === "lan:" + lanRow.index && page.statusShown
                        visible: active
                        sourceComponent: connectStatusComp
                    }
                }
            }

            // ---- SmartLink (remote) ----
            Label {
                text: qsTr("SmartLink (remote)")
                Accessible.role: Accessible.Heading
                color: Theme.textDim
                font.pixelSize: Theme.px(17)
                Layout.topMargin: Theme.spacing
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: smartLinkBox.implicitHeight + 2 * Theme.spacing
                radius: Theme.radius
                color: Theme.surface

                ColumnLayout {
                    id: smartLinkBox
                    anchors.fill: parent
                    anchors.margins: Theme.spacing
                    spacing: Theme.spacing / 2

                    // Favourite radios of every account (roadmap 62): a tap
                    // connects, changing the account first when it is
                    // another's; ✎ names it, makes its station buttons
                    // (roadmap 413) and takes it off the list.
                    Repeater {
                        model: page.addingAccount ? [] : Engine.smartLinkFavourites
                        delegate: ColumnLayout {
                            id: favRow
                            required property int index
                            required property var modelData
                            readonly property string shownName: modelData.alias || modelData.name
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.spacing
                                RadioRow {
                                    objectName: "smartLinkFavourite" + favRow.index
                                    stacked: page.stackCards
                                    title: "★ " + favRow.shownName
                                    spokenTitle: qsTr("Favourite %1").arg(favRow.shownName)
                                    readonly property string own: page.ownNetworkText(favRow.modelData)
                                    advice: own.length > 0 && !favRow.modelData.homeAddress
                                    whole: own.length > 0
                                    subtitle: own || favRow.modelData.account
                                              + (favRow.modelData.online ? "" : favRow.modelData.active && Engine.smartLinkState === "signedIn"
                                                                                ? qsTr("   not online") : "")
                                    enabled: Engine.connectionState === "idle" && favRow.modelData.canConnect
                                    onClicked: { page.connectFrom = "favourite:" + favRow.index; Engine.connectSmartLinkFavourite(favRow.index) }
                                }
                                AppButton {
                                    objectName: "smartLinkFavouriteEdit" + favRow.index
                                    text: "✎"
                                    font.pixelSize: Theme.px(22)
                                    Accessible.name: qsTr("Edit %1").arg(favRow.shownName)
                                    Layout.preferredWidth: Theme.touchTarget
                                    Layout.fillHeight: true
                                    focusPolicy: Qt.NoFocus
                                    onClicked: radioEditor.editFavourite(favRow.index, favRow.modelData)
                                }
                            }
                            StationButtons {
                                Layout.fillWidth: true
                                radio: "smartlink:" + favRow.modelData.serial
                                radioName: favRow.shownName
                            }
                            Loader {
                                Layout.fillWidth: true
                                active: page.connectFrom === "favourite:" + favRow.index && page.statusShown
                                visible: active
                                sourceComponent: connectStatusComp
                            }
                        }
                    }

                    // The accounts on this device when there are several: the
                    // active one checked, a tap changes to another.
                    Flow {
                        visible: !page.addingAccount && Engine.smartLinkAccounts.length > 1
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: Engine.smartLinkAccounts
                            delegate: AppButton {
                                required property int index
                                required property var modelData
                                objectName: "smartLinkAccount" + index
                                text: modelData.label
                                checked: modelData.active
                                leftPadding: 10
                                rightPadding: 10
                                focusPolicy: Qt.NoFocus
                                enabled: Engine.connectionState === "idle"
                                onClicked: Engine.switchSmartLinkAccount(index)
                            }
                        }
                    }

                    // Signed out: e-mail and password (FlexRadio account).
                    ColumnLayout {
                        visible: Engine.smartLinkState === "signedOut" || (page.addingAccount && Engine.smartLinkState !== "signingIn")
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: page.addingAccount ? qsTr("Sign in with another FlexRadio SmartLink account. The one signed in now is kept: change between them with a tap.")
                                                     : qsTr("Sign in with your FlexRadio SmartLink account to use your radio from anywhere.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(14)
                            wrapMode: Text.Wrap
                        }
                        LongField {
                            id: emailField
                            objectName: "smartLinkEmail"
                            Accessible.name: qsTr("SmartLink e-mail")
                            Layout.fillWidth: true
                            text: page.addingAccount ? "" : Engine.smartLinkEmail
                            placeholderText: qsTr("E-mail")
                            inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                            font.pixelSize: Theme.px(17)
                        }
                        PasswordField {
                            id: passwordField
                            Accessible.name: qsTr("SmartLink password")
                            Layout.fillWidth: true
                            placeholderText: qsTr("Password")
                            font.pixelSize: Theme.px(17)
                            // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
                            EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                            onAccepted: signIn.clicked()
                        }
                        // Forgot password? (roadmap 157, Bob Manley WB3BOB):
                        // FlexRadio's sign-in service mails its reset link
                        // to the e-mail typed above; the new password is set
                        // on its page, never here. Asked first; the answer
                        // shows under the button, the form's width (beside
                        // the button a narrow phone broke it into a column
                        // of short lines).
                        AppButton {
                            objectName: "smartLinkForgot"
                            text: qsTr("Forgot password?")
                            font.pixelSize: Theme.px(14)
                            leftPadding: 10
                            rightPadding: 10
                            enabled: emailField.text.indexOf("@") > 0 && Engine.smartLinkReset.state !== "sending"
                            focusPolicy: Qt.NoFocus
                            onClicked: confirmReset.open()
                        }
                        Label {
                            objectName: "smartLinkResetText"
                            Layout.fillWidth: true
                            visible: text.length > 0
                            text: Engine.smartLinkReset.text || ""
                            color: Engine.smartLinkReset.state === "failed" ? Theme.warning : Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.Wrap
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            AppButton {
                                id: signIn
                                text: qsTr("Sign in to SmartLink")
                                Layout.fillWidth: true
                                enabled: emailField.text.length > 0 && passwordField.text.length > 0
                                onClicked: {
                                    Engine.signInSmartLink(emailField.text, passwordField.text)
                                    passwordField.text = ""
                                }
                            }
                            AppButton {
                                objectName: "smartLinkAddCancel"
                                visible: page.addingAccount
                                text: qsTr("Cancel")
                                onClicked: {
                                    passwordField.text = ""
                                    page.addingAccount = false
                                }
                            }
                            // An account whose sign-in is gone, with others
                            // on the device: off the list.
                            AppButton {
                                objectName: "smartLinkRemoveAccount"
                                visible: !page.addingAccount && Engine.smartLinkAccounts.length > 1
                                text: qsTr("Remove")
                                onClicked: {
                                    passwordField.text = ""
                                    Engine.signOutSmartLink()
                                }
                            }
                        }
                    }

                    // Signing in.
                    RowLayout {
                        visible: Engine.smartLinkState === "signingIn"
                        BusyIndicator { running: visible; implicitWidth: 32; implicitHeight: 32 }
                        Label { text: qsTr("Signing in to SmartLink…"); color: Theme.textDim }
                    }

                    // Signed in: account, remote radios, sign out.
                    ColumnLayout {
                        visible: !page.addingAccount && (Engine.smartLinkState === "signedIn" || Engine.smartLinkState === "offline")
                        Layout.fillWidth: true
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                // The server's callsign and name, else the
                                // account's e-mail.
                                readonly property string activeLabel: {
                                    const accounts = Engine.smartLinkAccounts
                                    for (let i = 0; i < accounts.length; ++i)
                                        if (accounts[i].active)
                                            return accounts[i].label
                                    return ""
                                }
                                text: Engine.smartLinkAccount.length > 0 ? Engine.smartLinkAccount
                                      : activeLabel.length > 0 ? activeLabel : qsTr("Signed in")
                                color: Theme.text
                                font.pixelSize: Theme.px(16)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            AppButton {
                                objectName: "smartLinkAddAccount"
                                text: qsTr("+ Account")
                                focusPolicy: Qt.NoFocus
                                enabled: Engine.connectionState === "idle"
                                onClicked: page.addingAccount = true
                            }
                            // Two taps: the row appears where the sign-in
                            // form or the "Signing in" line was, and one
                            // stray tap there signed a tester out (the kept
                            // sign-in is removed with it).
                            AppButton {
                                id: signOut
                                property bool armed: false
                                text: armed ? qsTr("Sign out?") : qsTr("Sign out")
                                checked: armed
                                focusPolicy: Qt.NoFocus
                                onClicked: {
                                    if (armed) {
                                        armed = false
                                        Engine.signOutSmartLink()
                                    } else {
                                        armed = true
                                        disarm.restart()
                                    }
                                }
                                Timer { id: disarm; interval: 3000; onTriggered: signOut.armed = false }
                            }
                        }
                        Label {
                            visible: Engine.smartLinkState === "offline"
                            text: qsTr("SmartLink server not reachable. Retrying…")
                            color: Theme.warning
                            font.pixelSize: Theme.px(14)
                        }
                        Label {
                            visible: Engine.smartLinkState === "signedIn" && Engine.smartLinkRadios.length === 0
                            text: qsTr("No radios on this account are online.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(14)
                        }
                        Repeater {
                            model: Engine.smartLinkRadios
                            delegate: ColumnLayout {
                                id: wanRow
                                required property int index
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: Theme.spacing / 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spacing
                                    RadioRow {
                                        objectName: "smartLinkRadio" + wanRow.index
                                        stacked: page.stackCards
                                        title: (wanRow.modelData.nickname.length > 0 ? wanRow.modelData.nickname + " — " : "") + wanRow.modelData.model
                                        readonly property string own: page.ownNetworkText(wanRow.modelData)
                                        advice: own.length > 0 && !wanRow.modelData.homeAddress
                                        whole: own.length > 0
                                        subtitle: own || wanRow.modelData.status + (wanRow.modelData.reachable ? "" : qsTr("   not reachable"))
                                        enabled: Engine.connectionState === "idle" && wanRow.modelData.reachable
                                        onClicked: { page.connectFrom = "smartlink:" + wanRow.index; Engine.connectSmartLinkRadio(wanRow.index) }
                                    }
                                    // ☆ makes it a favourite, ★ takes it off.
                                    AppButton {
                                        objectName: "smartLinkFavouriteToggle" + wanRow.index
                                        text: wanRow.modelData.favourite ? "★" : "☆"
                                        checked: wanRow.modelData.favourite
                                        font.pixelSize: Theme.px(22)
                                        Accessible.name: wanRow.modelData.favourite ? qsTr("Remove from the favourites")
                                                                                    : qsTr("Add to the favourites")
                                        Layout.preferredWidth: Theme.touchTarget
                                        Layout.fillHeight: true
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.toggleSmartLinkFavourite(wanRow.index)
                                    }
                                }
                                Loader {
                                    Layout.fillWidth: true
                                    active: page.connectFrom === "smartlink:" + wanRow.index && page.statusShown
                                    visible: active
                                    sourceComponent: connectStatusComp
                                }
                            }
                        }
                    }
                }
            }

            // ---- By address ----
            Label {
                text: qsTr("By IP address or host name")
                Accessible.role: Accessible.Heading
                color: Theme.textDim
                font.pixelSize: Theme.px(17)
                Layout.topMargin: Theme.spacing
            }
            // The radios entered here, in the order added (Mike Walker VA3MW:
            // several, friends' radios shared over Tailscale too, where
            // changing the one address took trial and error): a tap connects,
            // ✎ names, changes or removes one.
            Repeater {
                model: Engine.savedRadios
                delegate: ColumnLayout {
                    id: savedRow
                    required property int index
                    required property var modelData
                    readonly property string address: modelData.address || ""
                    readonly property string userName: modelData.name || ""
                    readonly property string radioName: modelData.radio || ""
                    Layout.fillWidth: true
                    spacing: Theme.spacing / 2
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        RadioRow {
                            objectName: "savedRadio" + savedRow.index
                            stacked: page.stackCards
                            title: savedRow.userName || savedRow.radioName || savedRow.address
                            // The user's name over the radio's own, then the
                            // address on a line of its own.
                            readonly property bool named: savedRow.userName.length > 0 && savedRow.radioName.length > 0
                            readonly property string addressLine: [title === savedRow.address ? "" : savedRow.address,
                                       savedRow.modelData.last ? qsTr("last used") : ""].filter(t => t.length > 0).join("  ·  ")
                            subtitle: named ? savedRow.radioName : addressLine
                            detail: named ? addressLine : ""
                            onClicked: { page.connectFrom = "saved:" + savedRow.address; Engine.connectToAddress(savedRow.address) }
                        }
                        AppButton {
                            objectName: "savedRadioEdit" + savedRow.index
                            text: "✎"
                            font.pixelSize: Theme.px(22)
                            Accessible.name: qsTr("Edit %1").arg(savedRow.address)
                            Layout.preferredWidth: Theme.touchTarget
                            Layout.fillHeight: true
                            enabled: Engine.connectionState === "idle"
                            onClicked: radioEditor.edit(savedRow.index, savedRow.modelData)
                        }
                    }
                    StationButtons {
                        Layout.fillWidth: true
                        radio: Engine.savedStationKey(savedRow.address)
                        radioName: savedRow.userName || savedRow.radioName || savedRow.address
                    }
                    Loader {
                        Layout.fillWidth: true
                        active: page.connectFrom === "saved:" + savedRow.address && page.statusShown
                        visible: active
                        sourceComponent: connectStatusComp
                    }
                }
            }
            AppButton {
                objectName: "addRadio"
                text: qsTr("+ Add a radio")
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.touchTarget
                enabled: Engine.connectionState === "idle"
                onClicked: {
                    addressDialog.forEditor = false
                    addressDialog.startEntry = ""
                    addressDialog.actionText = qsTr("Connect")
                    addressDialog.open()
                }
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Enter a radio's IP address, or a host name that leads to it (ABC on the keypad): a dynamic DNS name, or a Tailscale MagicDNS name with the Tailscale app on. SmartSDR's radio list and your router's device list both show the address. This device must reach the radio on the same network or over a VPN. Each radio is kept on this list, on this device only; ✎ names or removes one, and makes its station buttons.")
                color: Theme.textDim
                font.pixelSize: Theme.px(14)
                wrapMode: Text.Wrap
            }
            // Roadmap 549: the privacy policy, at the list's end as the row at
            // the top is full on a phone; on the simple start page in ⋯.
            Label {
                objectName: "connectPrivacy"
                text: qsTr("Privacy policy")
                color: Theme.accent
                font.pixelSize: Theme.px(16)
                verticalAlignment: Text.AlignVCenter
                Layout.preferredHeight: Theme.touchTarget
                Accessible.role: Accessible.Link
                Accessible.name: text
                Accessible.onPressAction: Qt.openUrlExternally(Engine.privacyUrl)
                TapHandler { onTapped: Qt.openUrlExternally(Engine.privacyUrl) }
            }
        }
    }

    LogPage { id: logPage }
    AlertPage { id: alertPage }
    ContactsDialog { id: logbookDialog; heading: qsTr("Logbook") }
    AddressDialog {
        id: addressDialog
        // A new radio connects (and joins the list); a saved one's new
        // address goes back to its editor.
        property bool forEditor: false
        onConnectRequested: (address) => forEditor ? (radioEditor.address = address) : (page.connectFrom = "saved:" + address, Engine.connectToAddress(address))
    }
    // Forgot password? asks before anything is sent (roadmap 157).
    AppDialog {
        id: confirmReset
        objectName: "confirmReset"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 2 * Theme.spacing : 400, 420)
        modal: true
        title: qsTr("Send a password reset e-mail?")
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                text: qsTr("FlexRadio's sign-in service mails a reset link to %1. The new password is set on its page, not in this app.").arg(emailField.text.trim())
                wrapMode: Text.Wrap
                color: Theme.text
            }
        }
        onAccepted: Engine.requestSmartLinkPasswordReset(emailField.text)
    }
    // A radio's ✎: its name, address, station buttons and removing it.
    RadioEditor {
        id: radioEditor
        onAddressTapped: {
            addressDialog.forEditor = true
            addressDialog.startEntry = radioEditor.address
            addressDialog.actionText = qsTr("OK")
            addressDialog.open()
        }
    }

    // The connection doctor's steps: each a mark, its title and what it found.
    Dialog {
        id: connectionCheck
        objectName: "connectionCheck"
        // Named on its item: Accessible on a Popup itself is refused ("must be
        // attached to an object deriving from Item").
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Connection check"))
        modal: true
        anchors.centerIn: parent
        width: Math.min(560, parent.width - 24)
        height: Math.min(implicitHeight, parent.height - 24)
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Connection check")
                    Accessible.role: Accessible.Heading
                    color: Theme.text
                    font.pixelSize: Theme.px(20)
                    font.bold: true
                    Layout.fillWidth: true
                }
                AppButton {
                    objectName: "connectionCheckClose"
                    text: qsTr("Close")
                    focusPolicy: Qt.NoFocus
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: connectionCheck.close()
                }
            }
            Label {
                Layout.fillWidth: true
                visible: Engine.connectionCheckTarget.length > 0
                text: Engine.connectionCheckTarget.indexOf("smartlink:") === 0
                      ? qsTr("SmartLink radio %1").arg(Engine.connectionCheckTarget.substring(10))
                      : qsTr("To %1").arg(Engine.connectionCheckTarget)
                color: Theme.textDim
                font.pixelSize: Theme.px(14)
                elide: Text.ElideRight
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: Math.min(stepsColumn.implicitHeight, page.height * 0.6)
                contentWidth: availableWidth
                clip: true
                ColumnLayout {
                    id: stepsColumn
                    width: parent.width
                    spacing: Theme.spacing
                    Repeater {
                        model: Engine.connectionCheck
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            // The state as a coloured word, readable without colour too.
                            Label {
                                Layout.alignment: Qt.AlignTop
                                Layout.preferredWidth: 52
                                text: modelData.state === "ok" ? qsTr("OK")
                                    : modelData.state === "fail" ? qsTr("Fails")
                                    : modelData.state === "warn" ? qsTr("Note")
                                    : modelData.state === "running" ? "…" : qsTr("Info")
                                color: modelData.state === "ok" ? Theme.good
                                     : modelData.state === "fail" ? Theme.transmit
                                     : modelData.state === "warn" ? Theme.warning : Theme.textDim
                                font.pixelSize: Theme.px(15)
                                font.bold: true
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { text: modelData.title; color: Theme.text; font.pixelSize: Theme.px(16); font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                Label {
                                    visible: text.length > 0
                                    text: modelData.detail
                                    color: Theme.textDim
                                    font.pixelSize: Theme.px(14)
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: Engine.connectionCheckRunning ? qsTr("Checking…") : qsTr("Nothing on the radio is changed by the check.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    wrapMode: Text.Wrap
                }
                AppButton {
                    objectName: "connectionCheckAgain"
                    text: qsTr("Check again")
                    enabled: !Engine.connectionCheckRunning
                    focusPolicy: Qt.NoFocus
                    Layout.preferredHeight: Theme.touchTarget
                    onClicked: Engine.checkConnection()
                }
            }
        }
    }
}
