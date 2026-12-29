import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Setup › Alert (roadmap 563): OksaSDR Alert's rules. Each says what it hunts,
// on which bands and modes and heard where; a tap on one opens it for
// changing. Until build 274 these were one watch list, one choice of needed
// DXCC and New park in Setup › Spots.
ColumnLayout {
    id: alertSetup
    spacing: Theme.spacing / 2
    readonly property var settings: Engine.spotAlertSettings
    // The rule open for changing.
    property string openRule: ""
    readonly property var bands: ["160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m",
                                  "4m", "2m", "70cm", "23cm"]
    readonly property var kinds: [{ key: "calls", name: qsTr("Calls") }, { key: "needed", name: qsTr("Needed DXCC") },
                                  { key: "countries", name: qsTr("Countries") }, { key: "newPark", name: qsTr("New park") },
                                  { key: "places", name: qsTr("Parks and summits") }]
    readonly property var modeKinds: [{ key: "CW", name: "CW" }, { key: "PHONE", name: qsTr("Phone") }, { key: "DIGITAL", name: qsTr("Digital") },
                                      { key: "FT8", name: "FT8" }, { key: "FT4", name: "FT4" }, { key: "RTTY", name: "RTTY" },
                                      { key: "PSK", name: "PSK" }, { key: "OLIVIA", name: "Olivia" }, { key: "JS8", name: "JS8" }]

    component Caption: Label {
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
    }
    // One of a row of choices.
    component Choice: AppButton {
        focusPolicy: Qt.NoFocus
        width: Math.max(Theme.buttonWidth, implicitContentWidth + 20)
        Accessible.role: Accessible.RadioButton
        Accessible.checked: checked
    }

    // Roadmap 563 e: one row; the times open under it.
    property bool muteOpen: false
    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Label {
            objectName: "alertMuteState"
            Layout.fillWidth: true
            text: alertSetup.settings.mutedUntil ? qsTr("Muted until %1").arg(alertSetup.settings.mutedUntil) : qsTr("All alerts")
            color: alertSetup.settings.mutedUntil ? Theme.warning : Theme.textDim
            font.pixelSize: Theme.px(14)
            elide: Text.ElideRight
        }
        AppButton {
            objectName: "alertMute"
            text: alertSetup.settings.mutedUntil ? qsTr("End the mute") : qsTr("Mute for…")
            checked: alertSetup.muteOpen
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: implicitContentWidth + 24
            onClicked: {
                if (alertSetup.settings.mutedUntil) Engine.muteAlerts(0)
                else alertSetup.muteOpen = !alertSetup.muteOpen
            }
        }
    }
    AlertMuteChoices {
        visible: alertSetup.muteOpen
        Layout.fillWidth: true
        onChosen: alertSetup.muteOpen = false
    }

    Repeater {
        // By the count, so that a change in a rule does not make its row
        // again and take the keyboard from its field.
        model: Engine.alertRules.length
        delegate: Rectangle {
            id: ruleBox
            required property int index
            readonly property var rule: Engine.alertRules[index] || ({})
            readonly property bool open: alertSetup.openRule !== "" && alertSetup.openRule === rule.id
            Layout.fillWidth: true
            implicitHeight: ruleCol.implicitHeight + 2 * Theme.spacing
            color: Theme.surface
            radius: Theme.radius
            border.width: open ? 1 : 0
            border.color: Theme.accent
            ColumnLayout {
                id: ruleCol
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.spacing }
                spacing: Theme.spacing / 2
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    AbstractButton {
                        objectName: "alertRule" + ruleBox.index
                        Layout.fillWidth: true
                        Layout.minimumHeight: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        Accessible.name: qsTr("%1. %2").arg(ruleBox.rule.name || "").arg(ruleBox.rule.sub || "")
                        Accessible.description: ruleBox.open ? qsTr("Closes it") : qsTr("Opens it for changing")
                        onClicked: alertSetup.openRule = ruleBox.open ? "" : ruleBox.rule.id
                        contentItem: ColumnLayout {
                            spacing: 2
                            Label {
                                Layout.fillWidth: true
                                text: ruleBox.rule.name || ""
                                color: ruleBox.rule.on && ruleBox.rule.complete ? Theme.text : Theme.textDim
                                font.pixelSize: Theme.px(16)
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: ruleBox.rule.sub || ""
                                color: Theme.textDim
                                font.pixelSize: Theme.px(13)
                                elide: Text.ElideRight
                            }
                        }
                    }
                    AppButton {
                        objectName: "alertRuleOn" + ruleBox.index
                        Accessible.name: qsTr("Alert %1: %2").arg(ruleBox.rule.name || "").arg(text)
                        text: ruleBox.rule.on ? qsTr("On") : qsTr("Off")
                        checked: !!ruleBox.rule.on
                        focusPolicy: Qt.NoFocus
                        Layout.preferredWidth: Theme.buttonWidth
                        onClicked: Engine.setAlertRule(ruleBox.rule.id, "on", !ruleBox.rule.on)
                    }
                }
                ColumnLayout {
                    visible: ruleBox.open
                    Layout.fillWidth: true
                    spacing: Theme.spacing / 2
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Repeater {
                            model: alertSetup.kinds
                            delegate: Choice {
                                required property var modelData
                                objectName: "alertWhat_" + modelData.key
                                text: modelData.name
                                checked: ruleBox.rule.what === modelData.key
                                onClicked: Engine.setAlertRule(ruleBox.rule.id, "what", modelData.key)
                            }
                        }
                    }
                    LongField {
                        id: textField
                        objectName: "alertText" + ruleBox.index
                        readonly property string what: ruleBox.rule.what || ""
                        visible: what === "calls" || what === "countries" || what === "places"
                        Layout.fillWidth: true
                        Accessible.name: what === "calls" ? qsTr("Calls") : what === "countries" ? qsTr("Countries") : qsTr("Parks and summits")
                        placeholderText: what === "calls" ? "3Y0*, VK9XY" : what === "countries" ? "JA, ZL" : "FI-0001, OHFF, OH/JS, VK1/AC-040"
                        font.pixelSize: Theme.px(16)
                        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhPreferUppercase
                        // The engine's text, but never under the user's fingers.
                        function take() { if (!activeFocus) text = ruleBox.rule.text || "" }
                        Component.onCompleted: take()
                        onWhatChanged: { focus = false; take() }
                        Connections { target: Engine; function onAlertRulesChanged() { textField.take() } }
                        function keep() { Engine.setAlertRule(ruleBox.rule.id, "text", text) }
                        onEditingFinished: keep()
                        onActiveFocusChanged: if (!activeFocus) { keep(); take() }
                    }
                    Label {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        text: ruleBox.rule.what === "countries" ? (ruleBox.rule.hint || "")
                              : ruleBox.rule.what === "places" ? qsTr("A country's parks or summits (OH, OHFF), an area (OH/JS) or one alone (FI-0001).")
                              : ruleBox.rule.what === "calls" ? qsTr("* stands for the rest of a call: 3Y0* is every 3Y0.")
                              : ruleBox.rule.what === "newPark" ? qsTr("A POTA or WWFF park you have not hunted yet.") : ""
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Flow {
                        visible: ruleBox.rule.what === "needed"
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Choice {
                            objectName: "alertNeededBand"
                            text: qsTr("On the band")
                            checked: !!ruleBox.rule.neededOnBand
                            onClicked: Engine.setAlertRule(ruleBox.rule.id, "neededOnBand", true)
                        }
                        Choice {
                            objectName: "alertNeededNew"
                            text: qsTr("New")
                            checked: !ruleBox.rule.neededOnBand
                            onClicked: Engine.setAlertRule(ruleBox.rule.id, "neededOnBand", false)
                        }
                    }
                    Caption { text: qsTr("Bands") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Choice {
                            objectName: "alertBand_all"
                            text: qsTr("All")
                            checked: (ruleBox.rule.bands || []).length === 0
                            onClicked: Engine.setAlertRule(ruleBox.rule.id, "band", "")
                        }
                        Repeater {
                            model: alertSetup.bands
                            delegate: Choice {
                                required property string modelData
                                objectName: "alertBand_" + modelData
                                Accessible.role: Accessible.CheckBox
                                text: modelData
                                checked: (ruleBox.rule.bands || []).indexOf(modelData) >= 0
                                onClicked: Engine.setAlertRule(ruleBox.rule.id, "band", modelData)
                            }
                        }
                    }
                    Caption {
                        Layout.fillWidth: true
                        visible: (ruleBox.rule.bands || []).length === 0
                        text: qsTr("All: every band your radio reaches. Tap a band to choose it, 2m too.")
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Caption { text: qsTr("Modes") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Choice {
                            objectName: "alertMode_all"
                            text: qsTr("All")
                            checked: (ruleBox.rule.modes || []).length === 0
                            onClicked: Engine.setAlertRule(ruleBox.rule.id, "mode", "")
                        }
                        Repeater {
                            model: alertSetup.modeKinds
                            delegate: Choice {
                                required property var modelData
                                objectName: "alertMode_" + modelData.key
                                Accessible.role: Accessible.CheckBox
                                text: modelData.name
                                checked: (ruleBox.rule.modes || []).indexOf(modelData.key) >= 0
                                onClicked: Engine.setAlertRule(ruleBox.rule.id, "mode", modelData.key)
                            }
                        }
                    }
                    // All or Digital lit, FT8's own button is not: Ian Gilchrist
                    // VK1HF got FT8 alerts "with FT8 clearly unchecked".
                    Caption {
                        objectName: "alertModeNote"
                        readonly property var modes: ruleBox.rule.modes || []
                        Layout.fillWidth: true
                        visible: modes.length === 0 || modes.indexOf("DIGITAL") >= 0
                        text: modes.length === 0 ? qsTr("All: every mode, FT8 too. For less, tap the ones you want.")
                                                 : qsTr("Digital: every digital mode, FT8 too.")
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Caption { text: qsTr("Heard in") }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Flow {
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            Repeater {
                                model: [{ key: "", name: qsTr("Anywhere") },
                                        { key: "continent", name: alertSetup.settings.ownContinent || qsTr("Continent") },
                                        { key: "country", name: alertSetup.settings.ownPrefix || qsTr("Country") }]
                                delegate: Choice {
                                    required property var modelData
                                    objectName: "alertFrom_" + (modelData.key || "anywhere")
                                    text: modelData.name
                                    checked: (ruleBox.rule.from || "") === modelData.key
                                    onClicked: Engine.setAlertRule(ruleBox.rule.id, "from", modelData.key)
                                }
                            }
                        }
                        AppButton {
                            objectName: "alertDelete"
                            text: qsTr("Delete")
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: implicitContentWidth + 20
                            Layout.alignment: Qt.AlignTop
                            onClicked: {
                                alertSetup.openRule = ""
                                Engine.removeAlertRule(ruleBox.rule.id)
                            }
                        }
                    }
                }
            }
        }
    }
    AppButton {
        objectName: "alertNew"
        text: qsTr("New alert")
        focusPolicy: Qt.NoFocus
        Layout.preferredWidth: implicitContentWidth + 24
        onClicked: alertSetup.openRule = Engine.addAlertRule()
    }

    // ---- When and how ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        spacing: Theme.spacing / 2
        Caption { text: qsTr("Quiet hours"); Layout.fillWidth: true; elide: Text.ElideRight }
        Repeater {
            model: ["quietFrom", "quietTo"]
            delegate: AppTextField {
                id: clockField
                required property string modelData
                required property int index
                objectName: "alert_" + modelData
                Accessible.name: index === 0 ? qsTr("Quiet hours begin") : qsTr("Quiet hours end")
                Layout.preferredWidth: Theme.px(72)
                horizontalAlignment: TextInput.AlignHCenter
                font.pixelSize: Theme.px(16)
                inputMethodHints: Qt.ImhTime
                function take() { if (!activeFocus) text = alertSetup.settings[modelData] || "" }
                Component.onCompleted: take()
                Connections { target: Engine; function onSpotAlertSettingsChanged() { clockField.take() } }
                // Enter is ready: a time that is none goes back to the old one.
                onAccepted: focus = false
                // A tap picks the whole time, so typing replaces it.
                onActiveFocusChanged: {
                    if (activeFocus) { Qt.callLater(selectAll); return }
                    Engine.setSpotAlertSetting(modelData, text)
                    take()
                }
            }
        }
        AppButton {
            objectName: "alertQuiet"
            Accessible.name: qsTr("Quiet hours: %1").arg(text)
            text: alertSetup.settings.quiet ? qsTr("On") : qsTr("Off")
            checked: !!alertSetup.settings.quiet
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Theme.buttonWidth
            onClicked: Engine.setSpotAlertSetting("quiet", !alertSetup.settings.quiet)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Caption { text: qsTr("Sound"); Layout.fillWidth: true }
        AppButton {
            objectName: "alertSound"
            Accessible.name: qsTr("Alert sound: %1").arg(text)
            text: alertSetup.settings.sound ? qsTr("On") : qsTr("Off")
            checked: !!alertSetup.settings.sound
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Theme.buttonWidth
            onClicked: Engine.setSpotAlertSetting("sound", !alertSetup.settings.sound)
        }
    }
    // The app in front (roadmap 563): one setting for four wishes.
    Caption { text: qsTr("While the app is open"); Layout.fillWidth: true }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: [{ v: "display", t: qsTr("On the display") }, { v: "notification", t: qsTr("Notification") },
                    { v: "qso", t: qsTr("Notification during a QSO") }]
            delegate: AppButton {
                required property var modelData
                objectName: "alertFront_" + modelData.v
                Accessible.name: qsTr("%1: %2").arg(qsTr("While the app is open")).arg(text)
                text: modelData.t
                checked: alertSetup.settings.front === modelData.v
                focusPolicy: Qt.NoFocus
                width: implicitContentWidth + 24
                onClicked: Engine.setSpotAlertSetting("front", modelData.v)
            }
        }
    }
    Label {
        objectName: "alertFrontNote"
        Layout.fillWidth: true
        text: alertSetup.settings.front === "notification"
              ? qsTr("An alert comes as this device's own notification, which goes away by itself. A tap on it tunes to the station.")
              : alertSetup.settings.front === "qso"
                ? qsTr("An alert pops up on the display. While you transmit and for 5 minutes after, it comes as a notification without a sound instead.")
                : qsTr("An alert pops up on the display and stays until you tap Tune or ×.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    Caption { text: qsTr("While it is behind others or closed"); Layout.fillWidth: true }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: [{ v: "off", t: qsTr("Off") }, { v: "background", t: qsTr("In the background") }]
                .concat(Engine.alertClosedPossible ? [{ v: "closed", t: qsTr("Also when closed") }] : [])
            delegate: AppButton {
                required property var modelData
                objectName: "alertNotify_" + modelData.v
                Accessible.name: qsTr("%1: %2").arg(qsTr("While it is behind others or closed")).arg(text)
                text: modelData.t
                checked: alertSetup.settings.notify === modelData.v
                focusPolicy: Qt.NoFocus
                width: implicitContentWidth + 24
                onClicked: Engine.setSpotAlertSetting("notify", modelData.v)
            }
        }
    }
    Label {
        objectName: "alertClosedNote"
        visible: Engine.alertClosedPossible
        Layout.fillWidth: true
        text: Engine.alertClosedHere
              ? qsTr("Also when closed: a small part of OksaSDR without a window goes on watching when you close the app, and starts when you sign in to this computer. It reads the cluster, POTA and WWFF as the app does, and nothing goes to OksaSDR's server. Turning it off removes it from the sign-in.")
              : qsTr("Also when closed: OksaSDR's own server watches for you and calls this device through Apple or Google. It gets your alerts, the quiet hours with your time zone, the countries worked and marks of the parks hunted if an alert needs them, and your country, never your callsign or name. Turning it off removes them.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
    // Tune, or a notification tapped, with no radio connected.
    Caption { text: qsTr("Tune connects to"); Layout.fillWidth: true }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Repeater {
            model: [{ v: "last", t: qsTr("Last radio") }, { v: "list", t: qsTr("The radio I choose") }]
            delegate: AppButton {
                required property var modelData
                objectName: "alertRadio_" + modelData.v
                Accessible.name: qsTr("%1: %2").arg(qsTr("Tune connects to")).arg(text)
                text: modelData.t
                checked: alertSetup.settings.radio === modelData.v
                focusPolicy: Qt.NoFocus
                width: implicitContentWidth + 24
                onClicked: Engine.setSpotAlertSetting("radio", modelData.v)
            }
        }
    }
    Label {
        objectName: "alertStatus"
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing / 2
        text: Engine.alertStatus
        color: Theme.good
        font.pixelSize: Theme.px(14)
        wrapMode: Text.WordWrap
    }
    AppButton {
        objectName: "alertTest"
        text: qsTr("Send a test alert")
        focusPolicy: Qt.NoFocus
        Layout.preferredWidth: implicitContentWidth + 24
        onClicked: Engine.testAlert()
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("Tap an alert to change it. An alert pops up in the middle of the screen, plays the sound and, with the app in the background, comes as a notification. Tune goes to the station as a tap on its spot does; with no radio connected it connects first, to the radio used last or to the one you choose. Each call alerts once per band in 30 minutes. In the quiet hours an alert only shows on the screen, without the sound or a notification.")
        color: Theme.textDim
        font.pixelSize: Theme.px(13)
        wrapMode: Text.WordWrap
    }
}
