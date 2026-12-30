import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Setup › App (roadmap 131): this app's look and behaviour, set seldom,
// moved here from the View tab (the user, 2026-11-22: the Controls tabs
// keep what is used while operating, and one button leads to where the rest
// is set). The same Engine calls and stored values as before.
ColumnLayout {
    spacing: Theme.spacing / 2
    // Theme (roadmap 118, Larry Averbeck W9FLA; 125): the page dark (as it
    // has always been), light for daylight and tired eyes, or Auto as the
    // device's appearance; the display stays dark in all. Switched at once
    // and remembered.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Theme"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "themeDark"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Theme")).arg(text)
            text: qsTr("Dark")
            checked: Engine.theme === "dark"
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.theme = "dark"
        }
        AppButton {
            objectName: "themeLight"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Theme")).arg(text)
            text: qsTr("Light")
            checked: Engine.theme === "light"
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.theme = "light"
        }
        // The device's own appearance, switching with it (roadmap 125).
        AppButton {
            objectName: "themeAuto"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Theme")).arg(text)
            text: qsTr("Auto")
            checked: Engine.theme === "auto"
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.theme = "auto"
        }
    }
    // Radio skin (roadmap 566, 574; "Look" until build 280): Simple, the app
    // as it has been, or Real 3D, the
    // controls drawn as a radio's panel with light and shade. Switched at
    // once and remembered.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Radio skin"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "lookSimple"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Radio skin")).arg(text)
            text: qsTr("Simple")
            checked: !Engine.realLook
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.realLook = false
        }
        AppButton {
            objectName: "lookReal"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Radio skin")).arg(text)
            text: qsTr("Real 3D")
            checked: Engine.realLook
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.realLook = true
        }
    }
    // Text size: the system's (iOS Dynamic Type, Android's font scale) or a
    // fixed one; every text in the app follows (Theme.textScale), held to
    // 88-135 % so the layouts still fit.
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Text size"); color: Theme.textDim; font.pixelSize: Theme.px(15); wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Repeater {
                model: [{ v: "system", l: qsTr("System") }, { v: "100", l: "100 %" }, { v: "115", l: "115 %" }, { v: "130", l: "130 %" }]
                delegate: AppButton {
                    required property var modelData
                    objectName: "textSize" + modelData.v
                    Accessible.name: qsTr("%1: %2").arg(qsTr("Text size")).arg(text)
                    text: modelData.l
                    checked: Engine.textSize === modelData.v
                    Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.textSize = modelData.v
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: Engine.textSize === "system"
            text: Engine.systemTextScale > 1.351
                  ? qsTr("The system's text size is %1 %; the app stops at 135 % so its rows still fit.").arg(Math.round(Engine.systemTextScale * 100))
                  : qsTr("Follows the system's text size, now %1 %.").arg(Math.round(Engine.systemTextScale * 100))
            color: Theme.textDim
            font.pixelSize: Theme.px(12)
            wrapMode: Text.Wrap
        }
    }
    // The display's corner buttons: zoom, Band and B/S at the left (as the
    // desktop) or mirrored to the right for a right hand (Larry Averbeck),
    // + Slice / + Pan then at the left.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Zoom buttons"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "displayButtonsLeft"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Zoom buttons")).arg(text)
            text: qsTr("Left")
            checked: !Engine.displayButtonsRight
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.displayButtonsRight = false
        }
        AppButton {
            objectName: "displayButtonsRight"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Zoom buttons")).arg(text)
            text: qsTr("Right")
            checked: Engine.displayButtonsRight
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.displayButtonsRight = true
        }
    }
    // Roadmap 360 (Joe N9VX: his trackball's ring tuned down when turned
    // clockwise; AetherSDR's Reverse Mouse-Wheel Tuning Direction): the
    // wheel's tuning on the display the other way round. Not on a phone's
    // page (no mouse there).
    RowLayout {
        Layout.fillWidth: true
        visible: !Theme.phoneLayout
        Label { text: qsTr("Mouse wheel"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "wheelNormal"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Mouse wheel")).arg(text)
            text: qsTr("Normal")
            checked: !Engine.wheelReversed
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.wheelReversed = false
        }
        AppButton {
            objectName: "wheelReversed"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Mouse wheel")).arg(text)
            text: qsTr("Reversed")
            checked: Engine.wheelReversed
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.wheelReversed = true
        }
    }
    // Roadmap 361 (Sloan Davis: POTA distances in miles): every distance
    // the app shows, in one unit; the region's until chosen. Not both at
    // once: a decode row drops the distance first when its line is full.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Distances"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "distanceKm"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Distances")).arg(qsTr("kilometres"))
            text: "km"
            checked: !Engine.distanceMiles
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.distanceMiles = false
        }
        AppButton {
            objectName: "distanceMi"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Distances")).arg(qsTr("miles"))
            text: "mi"
            checked: Engine.distanceMiles
            Layout.preferredWidth: Theme.buttonWidth
            focusPolicy: Qt.NoFocus
            onClicked: Engine.distanceMiles = true
        }
    }
    // Where a phone's PTT sits (roadmap 191, Antonio Ferrulli IZ7LDG: a
    // big phone held in the left hand): at the left (the bottom row
    // mirrored, the Controls drawer's own row with it), across the page
    // upright, or at the right as always. In that order, as the user put
    // it: for the left hand, the middle one, for the right hand. A tablet's
    // page places PTT in its layouts.
    RowLayout {
        Layout.fillWidth: true
        visible: Theme.phoneLayout
        Label { text: qsTr("PTT"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        Repeater {
            model: [{ v: "left", t: qsTr("Left") }, { v: "wide", t: qsTr("Wide") }, { v: "right", t: qsTr("Right") },
                    { v: "hidden", t: qsTr("Hidden") }]
            delegate: AppButton {
                required property var modelData
                objectName: "pttPlace_" + modelData.v
                Accessible.name: qsTr("%1: %2").arg(qsTr("PTT")).arg(text)
                text: modelData.t
                checked: Engine.pttPlace === modelData.v
                Layout.preferredWidth: Theme.buttonWidth
                focusPolicy: Qt.NoFocus
                onClicked: Engine.pttPlace = modelData.v
            }
        }
    }
    // What the app does at a start (roadmap 189, Tyler Akerman K0OTC): the
    // radio list as always, or straight to the radio used last when it
    // shows up within a few seconds (found on this network, a saved address
    // or SmartLink, whichever way it was used).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("At start"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "startRadioList"
            Accessible.name: qsTr("%1: %2").arg(qsTr("At start")).arg(text)
            text: qsTr("Radio list")
            checked: !Engine.connectAtStart
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.connectAtStart = false
        }
        AppButton {
            objectName: "startLastRadio"
            Accessible.name: qsTr("%1: %2").arg(qsTr("At start")).arg(text)
            text: qsTr("Last radio")
            checked: Engine.connectAtStart
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.connectAtStart = true
        }
    }
    // The simple start page (SimpleStart.qml): the favourite radios alone.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Start page"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "startPageFull"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Start page")).arg(text)
            text: qsTr("Full list")
            checked: !Engine.simpleStart
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.simpleStart = false
        }
        AppButton {
            objectName: "startPageSimple"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Start page")).arg(text)
            text: qsTr("My radios")
            checked: Engine.simpleStart
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.simpleStart = true
        }
    }
    // Roadmap 408 (Ian Gilchrist VK1HF, two stations): the frequency, mode
    // and filter go over to the next radio (within two hours).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Slice follows me"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "sliceFollowsMeOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Slice follows me")).arg(text)
            text: Engine.sliceFollowsMe ? qsTr("On") : qsTr("Off")
            checked: Engine.sliceFollowsMe
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.sliceFollowsMe = !Engine.sliceFollowsMe
        }
    }
    Label {
        Layout.fillWidth: true
        text: Engine.sliceFollowsMe
              ? qsTr("On: connecting to another radio within two hours, its slice takes the frequency, mode and filter you had last, on whichever radio.")
              : qsTr("Off: each radio comes back where it was on it (within two hours).")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // The calls pad (CallChip.qml): a chip beside the frequency on voice modes.
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Calls pad"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "callsPadOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Calls pad")).arg(text)
            text: qsTr("Off")
            checked: !Engine.callsPad
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.callsPad = false
        }
        AppButton {
            objectName: "callsPadOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Calls pad")).arg(text)
            text: qsTr("On")
            checked: Engine.callsPad
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.callsPad = true
        }
    }
    // The CW tuning indicator (CwTuneMark.qml, roadmap 238).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("CW tuning indicator"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        AppButton {
            objectName: "cwTuneOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("CW tuning indicator")).arg(text)
            text: qsTr("Off")
            checked: !Engine.cwTune
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.cwTune = false
        }
        AppButton {
            objectName: "cwTuneOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("CW tuning indicator")).arg(text)
            text: qsTr("On")
            checked: Engine.cwTune
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.cwTune = true
        }
    }
    Label {
        visible: Engine.cwTune
        Layout.fillWidth: true
        text: qsTr("On CW, seven boxes beside the frequency show how far you are from the signal you hear: right of the middle you are above it, left below it. The calls pad takes the same place when it is on.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    ColourLegend {
        visible: Engine.cwTune
        entries: [{ k: "cwTuned", n: qsTr("Within 20 Hz"), c: Engine.uiColours.cwTuned || Theme.good },
                  { k: "cwOff", n: qsTr("Further off"), c: Engine.uiColours.cwOff || Theme.warning }]
    }
    // The band rows' bands (roadmap 392, Ian Gilchrist VK1HF): a band not
    // lit leaves the band row, Bands blocks and the phone's row; the band
    // button's chooser keeps every band.
    Label { text: qsTr("Band buttons"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16) }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Engine.bands
            delegate: AppButton {
                required property string modelData
                objectName: "bandShown_" + modelData
                text: modelData
                checked: Engine.hiddenBands.indexOf(modelData) < 0
                Accessible.name: qsTr("%1: %2").arg(modelData).arg(checked ? qsTr("shown") : qsTr("hidden"))
                width: Theme.buttonWidth
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setBandShown(modelData, !checked)
            }
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("The bands lit show as buttons; a band not lit gives its room to the others. Every band stays in the Band button's list.")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // Roadmap 463 (Vesa Laulumaa OH6HPS; agreed on pictures 2026-12-21):
    // conditions in the band buttons. Stations: PSK Reporter's live feed,
    // the receivers in the squares round this station's locator (Radio
    // Setup › Logging › Station); MUF: the MUF over the station.
    RowLayout {
        Layout.fillWidth: true
        // Wraps rather than cuts where four buttons leave it little room
        // (a phone upright).
        Label { text: qsTr("Band conditions"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Repeater {
            // The four agreed 2026-12-21 (MUF from KC2G's map, the user
            // 2026-12-22: without waiting for KC2G's answer).
            model: [{ label: qsTr("Off"), mode: 0 }, { label: qsTr("Stations"), mode: 1 },
                    { label: qsTr("MUF"), mode: 2 }, { label: qsTr("Both"), mode: 3 }]
            delegate: AppButton {
                required property var modelData
                objectName: "bandConditions" + modelData.mode
                Accessible.name: qsTr("%1: %2").arg(qsTr("Band conditions")).arg(text)
                text: modelData.label
                checked: Engine.bandConditions === modelData.mode
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                focusPolicy: Qt.NoFocus
                onClicked: Engine.bandConditions = modelData.mode
            }
        }
    }
    // 463 (the user, 2026-12-21: the radius the user's own): how far from
    // the locator a receiver may be, while Stations or Both is chosen; and
    // how many receivers within it reported in the last 15 minutes (Vesa
    // OH6HPS, 2026-12-22: in Lapland 0 stations can mean nobody listening).
    RowLayout {
        visible: (Engine.bandConditions & 1) !== 0
        Layout.fillWidth: true
        // The receivers under the radius, in the label's own room: the
        // slider keeps its width on a phone.
        Label {
            objectName: "bandConditionsReceivers"
            text: qsTr("Radius %1 km").arg(Math.round(radiusSlider.shown))
                  + (Engine.bandStationsLive
                     ? "\n" + (Engine.bandReceivers === 1 ? qsTr("1 receiver") : qsTr("%1 receivers").arg(Engine.bandReceivers))
                     : "")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.preferredWidth: Theme.px(120)
        }
        FineSlider {
            id: radiusSlider
            objectName: "bandConditionsRadius"
            accessibleName: qsTr("Radius")
            valueText: qsTr("%1 km").arg(Math.round(shown))
            Layout.fillWidth: true
            from: 10
            to: 500
            stepSize: 10
            value: Engine.bandConditionsRadius
            // Each change subscribes the feed anew: sent where a drag ends.
            liveDrag: false
            onMoved: (v) => Engine.bandConditionsRadius = Math.round(v)
        }
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Stations: the stations heard by receivers within the radius of your locator in the last 15 minutes, the count over the band's name; a band with none dims by half (no reports, not necessarily closed), one with a few a little. With no receiver near you reporting, nothing dims.")
              + " " + qsTr("MUF: the maximum usable frequency over your locator from KC2G's MUF map (prop.kc2g.com, from GIRO and INGV ionosondes), read every 15 minutes, under the highest open band; a band above it dims, one just above it (up to 15 %) by half. A map over 90 minutes old dims nothing. Both: a band with stations heard never dims by the MUF.")
              + (Engine.bandConditions !== 0 && Engine.myGrid.length < 4 ? " " + qsTr("Band conditions need your locator: Radio Setup › Logging › Station.") : "")
        color: Theme.textDim
        font.pixelSize: Theme.px(12)
        wrapMode: Text.WordWrap
    }
    // Band plan strip along the bottom of the spectrum.
    Label { text: qsTr("Band plan"); Accessible.role: Accessible.Heading; color: Theme.textDim; font.pixelSize: Theme.px(16) }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: [""].concat(Engine.bandPlans)
            delegate: AppButton {
                required property string modelData
                Accessible.name: qsTr("%1: %2").arg(qsTr("Band plan")).arg(text)
                text: modelData.length > 0 ? modelData : qsTr("Off")
                checked: Engine.bandPlan === modelData
                leftPadding: 10
                rightPadding: 10
                focusPolicy: Qt.NoFocus
                onClicked: Engine.bandPlan = modelData
            }
        }
    }
    // Band plan lock (Tyler K0OTC): the band plan sets and limits the mode
    // (HF); also in the mode chooser, and PLAN by the mode while it is on.
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Band plan lock (mode)")
            color: Theme.textDim
            font.pixelSize: Theme.px(16)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "bandPlanLock"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Band plan lock (mode)")).arg(text)
            text: Engine.bandPlanLock ? qsTr("On") : qsTr("Off")
            checked: Engine.bandPlanLock
            leftPadding: 10
            rightPadding: 10
            focusPolicy: Qt.NoFocus
            onClicked: Engine.bandPlanLock = !Engine.bandPlanLock
        }
    }
    // Roadmap 495 (Larry Averbeck; the user: "valinta oletuksena päällä"):
    // an amplifier's and a tuner's state on a meter's name by colour alone.
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Amp and tuner state on meters")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "meterStateColourOnly"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Amp and tuner state on meters")).arg(text)
            text: Engine.meterStateColourOnly ? qsTr("Colour") : qsTr("Colour + word")
            checked: !Engine.meterStateColourOnly
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.meterStateColourOnly = !Engine.meterStateColourOnly
        }
    }
    // Felt taps (iPhone, Android phones): PTT, the step buttons, − / + and a
    // slider's drag; the system's own setting still applies.
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Felt taps (phones)")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "hapticsOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Felt taps (phones)")).arg(text)
            text: Engine.hapticsOn ? qsTr("On") : qsTr("Off")
            checked: Engine.hapticsOn
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.hapticsOn = !Engine.hapticsOn
        }
    }
    // The first-run hints again (the gestures nothing on screen shows).
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Hints"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "showHints"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Hints")).arg(text)
            text: qsTr("Show again")
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.showHints()
        }
    }
    // Roadmap 593: only where a mouse is (or was, when this is off).
    RowLayout {
        visible: Theme.mouseSeen || !Engine.mouseHints
        Layout.fillWidth: true
        Label { text: qsTr("Explain what the mouse rests on"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        AppButton {
            objectName: "mouseHints"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Explain what the mouse rests on")).arg(text)
            text: Engine.mouseHints ? qsTr("On") : qsTr("Off")
            checked: Engine.mouseHints
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.mouseHints = !Engine.mouseHints
        }
    }
    // OksaSDR on the watch (roadmap 531). PTT on it is off until turned on here.
    RowLayout {
        visible: Engine.watchPossible
        Layout.fillWidth: true
        Label { text: qsTr("Watch"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "watchOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Watch")).arg(text)
            text: Engine.watchOn ? qsTr("On") : qsTr("Off")
            checked: Engine.watchOn
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchOn = !Engine.watchOn
        }
    }
    Label {
        objectName: "watchNote"
        visible: Engine.watchPossible
        Layout.fillWidth: true
        text: Engine.watchOn ? Engine.watchStatus
                             : qsTr("OksaSDR on your watch: the frequency by the crown, the band, the mode, the S meter, mute and, when you turn it on, PTT.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    // The words and the model of Controls › TX › PTT, a choice of its own: a
    // finger covers the watch, so the phone's choice need not suit it.
    Label {
        visible: Engine.watchOn
        Layout.fillWidth: true
        text: qsTr("PTT on the watch")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
        wrapMode: Text.Wrap
    }
    RowLayout {
        visible: Engine.watchOn
        Layout.fillWidth: true
        AppButton {
            objectName: "watchPttOff"
            Accessible.name: qsTr("%1: %2").arg(qsTr("PTT on the watch")).arg(text)
            text: qsTr("Off")
            checked: Engine.watchPtt === 0
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchPtt = 0
        }
        AppButton {
            objectName: "watchPttHold"
            Accessible.name: qsTr("%1: %2").arg(qsTr("PTT on the watch")).arg(text)
            text: qsTr("Hold to talk")
            checked: Engine.watchPtt === 1
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchPtt = 1
        }
        AppButton {
            objectName: "watchPttTap"
            Accessible.name: qsTr("%1: %2").arg(qsTr("PTT on the watch")).arg(text)
            text: qsTr("Tap on / off")
            checked: Engine.watchPtt === 2
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchPtt = 2
        }
        Item { Layout.fillWidth: true }
    }
    Label {
        objectName: "watchPttNote"
        visible: Engine.watchOn
        Layout.fillWidth: true
        text: Engine.watchPtt === 0 ? qsTr("The watch cannot transmit.")
              : (Engine.watchPtt === 1 ? qsTr("The radio transmits while you hold PTT on the watch.")
                                       : qsTr("A tap on PTT on the watch starts the transmission and another ends it. It ends also when you leave OksaSDR on the watch."))
                + " " + qsTr("It stops by itself about a second and a half after the watch is no longer heard, and after three minutes; the watch warns half a minute before.")
                + " " + (Engine.watchMic ? qsTr("The phone may be in your pocket.") : qsTr("The phone's microphone works only while OksaSDR is open on the phone."))
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        visible: Engine.watchOn && Engine.watchPtt > 0
        Layout.fillWidth: true
        Label { text: qsTr("Talk into"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "watchMicPhone"
            text: qsTr("Phone")
            checked: !Engine.watchMic
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchMic = false
        }
        AppButton {
            objectName: "watchMicWatch"
            text: qsTr("Watch")
            checked: Engine.watchMic
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchMic = true
        }
    }
    // With the radio's own microphone in use there is nothing to choose between.
    Label {
        objectName: "watchMicNote"
        visible: Engine.watchOn && Engine.watchPtt > 0 && text !== ""
        Layout.fillWidth: true
        text: Engine.pttLine
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    RowLayout {
        visible: Engine.watchOn
        Layout.fillWidth: true
        Label { text: qsTr("Listen on"); color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
        AppButton {
            objectName: "watchEarPhone"
            text: qsTr("Phone")
            checked: !Engine.watchEar
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchEar = false
        }
        AppButton {
            objectName: "watchEarWatch"
            text: qsTr("Watch")
            checked: Engine.watchEar
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.watchEar = true
        }
    }
    // Battery optimization on Android (roadmap 98 / 333): Google Play allows
    // a ham radio app no dialog asking the exemption, so Settings opens
    // OksaSDR's App info page, where the operator sets Unrestricted.
    RowLayout {
        visible: Qt.platform.os === "android"
        Layout.fillWidth: true
        Label {
            text: qsTr("Battery")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "batterySettings"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Battery")).arg(text)
            text: qsTr("Settings")
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.openBatterySettings()
        }
    }
    Label {
        visible: Qt.platform.os === "android"
        Layout.fillWidth: true
        text: Engine.batteryUnrestricted
              ? qsTr("Unrestricted: Android leaves OksaSDR running in the background.")
              : qsTr("Optimized: on some phones Android stops receive in the background. Settings opens OksaSDR's App info: there Battery › Unrestricted (on some phones: Allow background activity).")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    // New versions (roadmap 111): only in a copy that no store updates: one
    // installed from an APK, Linux's AppImage (roadmap 280), Windows' zip.
    RowLayout {
        id: newVersions
        // Roadmap 526: from the Microsoft Store, which updates its copy, the
        // same button opens the app's page there.
        readonly property bool store: Engine.updateStorePage !== ""
        visible: Engine.updateCheckBuilt || store
        Layout.fillWidth: true
        Label {
            text: qsTr("New versions")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        // Roadmap 403 (Ian Gilchrist VK1HF): at once, also with the daily
        // check Off; the result in the line under the row.
        AppButton {
            objectName: "updateCheckNow"
            text: Engine.updateChecking ? qsTr("Checking…") : qsTr("Check now")
            enabled: !Engine.updateChecking
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: newVersions.store ? Qt.openUrlExternally(Engine.updateStorePage) : Engine.checkForUpdateNow()
        }
        AppButton {
            objectName: "updateCheckOn"
            visible: !newVersions.store
            Accessible.name: qsTr("%1: %2").arg(qsTr("New versions")).arg(text)
            text: Engine.updateCheck ? qsTr("On") : qsTr("Off")
            checked: Engine.updateCheck
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.updateCheck = !Engine.updateCheck
        }
    }
    Label {
        visible: newVersions.visible
        Layout.fillWidth: true
        text: newVersions.store
              ? qsTr("The Microsoft Store updates OksaSDR. Check now opens its page there, which offers a newer version when the Store has one.")
              : (Engine.updateCheck
               ? qsTr("Asks GitHub once a day whether a newer version is out (GitHub sees this device's address). ")
               : qsTr("Off: no new version is looked for. "))
              + Engine.updateStatus
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    AppButton {
        objectName: "updateDownload"
        visible: Engine.updateCheckBuilt && Engine.updateBeta > 0
        text: String(Engine.updateApkUrl).indexOf("https://play.google.com/") === 0
              ? qsTr("Get build %1 from Google Play").arg(Engine.updateBeta)
              : Engine.updateSameBeta ? qsTr("Download the released build %1").arg(Engine.updateBeta)
                                    : qsTr("Download build %1").arg(Engine.updateBeta)
        Layout.fillWidth: true
        focusPolicy: Qt.NoFocus
        onClicked: Qt.openUrlExternally(Engine.updateApkUrl)
    }
    // Roadmap 368 (Ian Gilchrist VK1HF: "an option to allow Niko to see how
    // you're using it"; the user chose a summary the operator sends by mail):
    // counted on this device only while On, off by default; shown here as
    // it would go, sent only with Send.
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: qsTr("Usage summary")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "usageOn"
            Accessible.name: qsTr("%1: %2").arg(qsTr("Usage summary")).arg(text)
            text: Engine.usageOn ? qsTr("On") : qsTr("Off")
            checked: Engine.usageOn
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.usageOn = !Engine.usageOn
        }
    }
    Label {
        Layout.fillWidth: true
        text: Engine.usageOn
              ? qsTr("Counted on this device only: connections, minutes in each mode, FT8 / FT4 and RADE, QSOs logged per mode, the radio's model. Never your call, frequencies or the radio's serial. Nothing leaves the device until you press Send, which opens your mail app with the summary below.")
              : qsTr("Off: nothing is counted. On, it keeps a summary of how you use the app that you can send to the developer by mail.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.Wrap
    }
    Label {
        objectName: "usageText"
        visible: Engine.usageOn
        Layout.fillWidth: true
        text: Engine.usageText
        color: Theme.text
        font.pixelSize: Theme.px(12)
        wrapMode: Text.Wrap
    }
    RowLayout {
        visible: Engine.usageOn
        Layout.fillWidth: true
        AppButton {
            objectName: "usageSend"
            text: qsTr("Send to the developer")
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            onClicked: Engine.sendUsage()
        }
        // Roadmap 414: any app (Ian Gilchrist VK1HF mails from the Gmail
        // app; Send opens the system's Mail), as on the log page.
        AppButton {
            objectName: "usageShare"
            text: qsTr("Share")
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.shareUsage()
        }
        AppButton {
            objectName: "usageClear"
            text: qsTr("Clear")
            Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
            focusPolicy: Qt.NoFocus
            onClicked: Engine.clearUsage()
        }
    }
}
