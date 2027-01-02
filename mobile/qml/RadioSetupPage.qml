import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import AetherMobile

// Radio Setup, after SmartSDR's and the desktop's: the radio's own settings
// a radio needs on first use (identity, remote, transmit limits and timing,
// CW keyer and microphone, line out and headphones). Every change is written
// to the radio; values are re-read once a second while the page is open.
Popup {
    id: setup
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Radio Setup"))
    objectName: "radioSetup"
    parent: Overlay.overlay
    modal: true
    // Centred in the part of the window the on-screen keyboard leaves
    // (roadmap 142): its fields stay in sight while typing, and the
    // keyboard's Done finds room beside them.
    // Not when that leaves it too low to show a field below its tabs (a
    // phone in landscape): the system slides the window up then, as before.
    readonly property real windowCover: ApplicationWindow.window ? ApplicationWindow.window.keyboardCover || 0 : 0
    readonly property real keyboardCover: parent && parent.height - windowCover >= 420 ? windowCover : 0
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - keyboardCover - height) / 2) : 0
    width: Math.min(parent ? parent.width * 0.95 : 600, 640)
    height: parent ? (parent.height - keyboardCover) * 0.9 : 800
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; RealPaint {} }

    // The screen reader opens Setup in the shown tab's settings, and a tab
    // pressed takes it to that tab's (MobileEngineScreenReader.cpp).
    property Item screenReaderStart: sections.children[setup.section] || null

    property var d: ({})
    property var xvtrs: []
    property int section: 0
    // Another tab starts at its top (a long tab's scroll left a short one
    // out of sight).
    onSectionChanged: {
        scroll.contentItem.contentY = 0
        showSection()
    }
    // Roadmap 373 (Eddie K3CU's iPhone, build 249, "Starting new log and it
    // crashed"): a section whose rows went while Setup was closed (New log
    // made the Logs list's rows again) kept them in its layout, since a
    // closed popup has no window and its layouts are never polished, and
    // the StackLayout measured that section on the switch and read a
    // deleted row (EXC_BAD_ACCESS; a SIGSEGV on Linux with MALLOC_PERTURB_).
    // The sections' layouts are brought up to date first (only those that
    // changed: the rest return at once).
    function showSection() {
        sections.ensurePolished()
        sections.currentIndex = setup.section
    }
    // The TX band settings' band buttons: re-made only when the radio's
    // band list changes (not on every read, which would drop a tap).
    property var txBandList: []
    property string txBandKey: ""
    property int txBandId: -1
    readonly property var txBand: {
        const list = d.txBands || []
        for (let i = 0; i < list.length; ++i)
            if (list[i].id === txBandId) return list[i]
        return null
    }
    function bandLabel(name) { return /^[0-9]+$/.test(name) ? name + "m" : name }
    // USB cables: the cable buttons and the sources' antenna and slice
    // choices re-made only when they change, as the band buttons.
    property var usb: ({ cables: [], antennas: [], slices: [] })
    property var usbList: []
    property string usbKey: ""
    property string usbSn: ""
    property int usbBit: 0
    property var antennaChoices: []
    property var sliceChoices: []
    readonly property var cable: {
        const list = usb.cables || []
        for (let i = 0; i < list.length; ++i)
            if (list[i].sn === usbSn) return list[i]
        return null
    }
    function setUsb(key, value) { Engine.setUsbCable(usbSn, key, String(value)); refreshSoon.restart() }
    function setUsbBit(key, value) { Engine.setUsbCableBit(usbSn, usbBit, key, String(value)); refreshSoon.restart() }
    function refreshUsb() {
        usb = Engine.usbCables()
        const list = usb.cables || []
        const key = list.map(c => c.sn + ":" + c.name + ":" + c.present).join(",")
            + "|" + (usb.antennas || []).join(",") + "|" + (usb.slices || []).length
        if (key !== usbKey) {
            usbKey = key
            usbList = list.map(c => ({ sn: c.sn, label: (c.name || c.sn) + (c.present ? "" : qsTr(" (unplugged)")) }))
            antennaChoices = (usb.antennas || []).map(a => ({ label: a, value: a }))
            sliceChoices = (usb.slices || []).map(i => ({ label: String.fromCharCode(65 + i), value: String(i) }))
            if (!list.some(c => c.sn === usbSn)) usbSn = list.length > 0 ? list[0].sn : ""
        }
    }
    function refresh() {
        d = Engine.radioSetup()
        xvtrs = Engine.transverters()
        refreshUsb()
        const list = d.txBands || []
        const key = list.map(b => b.id + ":" + b.name).join(",")
        if (key !== txBandKey) {
            txBandKey = key
            txBandList = list.map(b => ({ id: b.id, name: b.name }))
            // The band the radio is on, else the first.
            if (!list.some(b => b.id === txBandId)) {
                const here = list.find(b => bandLabel(b.name) === Engine.activeBand)
                txBandId = here ? here.id : (list.length > 0 ? list[0].id : -1)
            }
        }
    }
    function set(key, value) { Engine.setRadioSetup(key, value); refreshSoon.restart() }
    function setBand(field, value) { set("txBand", { id: txBandId, field: field, value: value }) }
    // A change that could key the radio by itself asks first (a TX REQ
    // input read active high: an open input then requests transmit), and
    // so does one that can lose the radio or its frequency (a restart, an
    // address, the reference, a calibration).
    function setRisky(title, text, apply, yes) {
        risky.heading = title
        risky.text = text
        risky.apply = apply
        risky.yes = yes || qsTr("Switch")
        risky.open()
    }
    onOpened: refresh()
    Timer { interval: 1000; repeat: true; running: setup.opened; onTriggered: setup.refresh() }
    Timer { id: refreshSoon; interval: 300; onTriggered: setup.refresh() }

    // ---- pieces ----
    component Heading: Label {
        Accessible.role: Accessible.Heading
        color: Theme.textDim
        font.pixelSize: Theme.px(14)
        Layout.topMargin: Theme.spacing / 2
    }
    // One device's section on the Amp tab: a rule above and the name large
    // and bold, so RF-KIT, Power Genius and Tuner Genius read as separate
    // blocks (as a small dim Heading they ran together, build 152).
    component DeviceHeading: ColumnLayout {
        property alias text: deviceName.text
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        spacing: Theme.spacing / 2
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.textDim; opacity: 0.5 }
        Label {
            id: deviceName
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(19)
            font.bold: true
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
    }
    component Info: RowLayout {
        property string label
        property string value
        Layout.fillWidth: true
        Label { text: parent.label; color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        Label { text: parent.value.length > 0 ? parent.value : "–"; color: Theme.text; font.pixelSize: Theme.px(15); font.bold: true }
    }
    // On/off as two of the app's buttons, the current one dark.
    component OnOff: RowLayout {
        id: onOff
        property string label
        property bool on
        signal toggled(bool on)
        Layout.fillWidth: true
        Label { text: onOff.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        AppButton {
            objectName: onOff.objectName.length > 0 ? onOff.objectName + "Off" : ""
            text: qsTr("Off"); checked: !onOff.on; focusPolicy: Qt.NoFocus; Layout.preferredWidth: 64; onClicked: onOff.toggled(false)
            // The row's label is a Label beside the buttons, which a screen
            // reader never ties to them: the name carries it.
            Accessible.name: onOff.label.length > 0 ? qsTr("%1: %2").arg(onOff.label).arg(text) : text
        }
        AppButton {
            objectName: onOff.objectName.length > 0 ? onOff.objectName + "On" : ""
            text: qsTr("On"); checked: onOff.on; focusPolicy: Qt.NoFocus; Layout.preferredWidth: 64; onClicked: onOff.toggled(true)
            Accessible.name: onOff.label.length > 0 ? qsTr("%1: %2").arg(onOff.label).arg(text) : text
        }
    }
    // One of a few values as a row (or rows) of the app's buttons, the
    // current one dark; options [{label, value}].
    component Choice: ColumnLayout {
        id: choice
        property string label
        property var options: []
        property var current
        property int columns: 4
        signal chosen(var value)
        Layout.fillWidth: true
        spacing: 2
        Label { visible: choice.label.length > 0; text: choice.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        GridLayout {
            Layout.fillWidth: true
            columns: choice.columns
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                model: choice.options
                delegate: AppButton {
                    required property var modelData
                    objectName: choice.objectName.length > 0 ? choice.objectName + String(modelData.value).replace(/[^A-Za-z0-9]/g, "") : ""
                    text: modelData.label
                    // The group's label is a Label above the buttons, never
                    // tied to them by a screen reader: the name carries it.
                    Accessible.name: choice.label.length > 0 ? qsTr("%1: %2").arg(choice.label).arg(text) : text
                    checked: String(choice.current) === String(modelData.value)
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: if (!checked) choice.chosen(modelData.value)
                }
            }
        }
    }
    // Where a USB cable's frequency or band comes from (FlexLib's sources),
    // and which antenna or slice for the ones that name one.
    component SourceChoice: ColumnLayout {
        id: source
        property var item: ({})
        signal setKey(string key, string value)
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Choice {
            objectName: source.objectName.length > 0 ? source.objectName : ""
            label: qsTr("Frequency from")
            columns: 4
            options: [{ label: qsTr("None"), value: "None" }, { label: qsTr("TX pan"), value: "tx_pan" },
                      { label: qsTr("TX slice"), value: "tx_slice" }, { label: qsTr("Active slice"), value: "active_slice" },
                      { label: qsTr("TX antenna"), value: "tx_ant" }, { label: qsTr("RX antenna"), value: "rx_ant" },
                      { label: qsTr("Slice"), value: "ordinal_slice" }]
            current: source.item.source || "None"
            onChosen: (v) => source.setKey("source", v)
        }
        Choice {
            visible: source.item.source === "tx_ant" || source.item.source === "rx_ant"
            label: source.item.source === "tx_ant" ? qsTr("Transmit antenna") : qsTr("Receive antenna")
            columns: 4
            options: setup.antennaChoices
            current: source.item.source === "tx_ant" ? source.item.sourceTxAnt : source.item.sourceRxAnt
            onChosen: (v) => source.setKey(source.item.source === "tx_ant" ? "source_tx_ant" : "source_rx_ant", v)
        }
        Choice {
            visible: source.item.source === "ordinal_slice"
            label: qsTr("Slice")
            columns: 8
            options: setup.sliceChoices
            current: source.item.sourceSlice
            onChosen: (v) => source.setKey("source_slice", v)
        }
    }
    // A serial port's settings (CAT and Passthrough cables).
    component SerialSettings: ColumnLayout {
        id: serial
        property var item: ({})
        signal setKey(string key, string value)
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        Choice {
            objectName: "usbSpeed"
            label: qsTr("Speed (baud)")
            columns: 5
            options: [300, 600, 1200, 2400, 4800, 9600, 14400, 19200, 38400, 57600, 115200, 230400, 460800, 921600]
                     .map(b => ({ label: String(b), value: String(b) }))
            current: String(serial.item.speed || "")
            onChosen: (v) => serial.setKey("speed", v)
        }
        Choice {
            label: qsTr("Data bits")
            columns: 4
            options: [{ label: "7", value: "7" }, { label: "8", value: "8" }]
            current: String(serial.item.dataBits || "")
            onChosen: (v) => serial.setKey("data_bits", v)
        }
        Choice {
            label: qsTr("Parity")
            columns: 5
            options: ["none", "odd", "even", "mark", "space"].map(p => ({ label: p, value: p }))
            current: serial.item.parity || ""
            onChosen: (v) => serial.setKey("parity", v)
        }
        Choice {
            label: qsTr("Stop bits")
            columns: 4
            options: [{ label: "1", value: "1" }, { label: "2", value: "2" }]
            current: String(serial.item.stopBits || "")
            onChosen: (v) => serial.setKey("stop_bits", v)
        }
        Choice {
            label: qsTr("Flow control")
            columns: 4
            options: [{ label: qsTr("None"), value: "none" }, { label: "RTS/CTS", value: "rts_cts" },
                      { label: "DTR/DSR", value: "dtr_dsr" }, { label: "XON/XOFF", value: "xon_xoff" }]
            current: serial.item.flow || ""
            onChosen: (v) => serial.setKey("flow_control", v)
        }
    }
    // A slider that writes when released (not a command per pixel).
    component Level: ColumnLayout {
        id: level
        property string label
        property string unit: ""
        property real from: 0
        property real to: 100
        property real stepSize: 1
        property real current: 0
        signal committed(real value)
        Layout.fillWidth: true
        spacing: 0
        // Wrapped: unwrapped, a long one ("The radio's default RTTY mark")
        // set the whole tab's least width, past the scroll bar at a large
        // text size (Evgeny R0ACS, Ben Morris KT4O).
        Label {
            text: level.label + "  " + Math.round(slider.busy ? slider.shown : level.current) + level.unit
            color: Theme.text
            font.pixelSize: Theme.px(15)
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        // Sent on release, each − / + step on its own; follows the radio
        // except while a finger is on it.
        FineSlider {
            id: slider
            objectName: level.objectName.length > 0 ? level.objectName + "Slider" : ""
            accessibleName: level.label
            Layout.fillWidth: true
            from: level.from
            to: level.to
            stepSize: level.stepSize
            liveDrag: false
            value: level.current
            onMoved: (v) => level.committed(Math.round(v))
        }
    }
    // A text value with its own Save (written only on Save).
    component TextSetting: ColumnLayout {
        id: textSetting
        property string label
        property string current
        property string hint
        property bool upper: true
        // The keyboard a field asks for (roadmap 233, Justin Mann AI5OS: a
        // number field had a letter keyboard, an address capitals). A
        // number: iOS's numbers and punctuation (with Return and minus),
        // Android's signed decimal pad; an address: no capitals, URL keys.
        property string kind: "text"
        signal saved(string text)
        Layout.fillWidth: true
        spacing: 2
        Label { text: textSetting.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
        RowLayout {
            Layout.fillWidth: true
            LongField {
                id: field
                objectName: textSetting.objectName.length > 0 ? textSetting.objectName + "Field" : ""
                Accessible.name: textSetting.label
                Layout.fillWidth: true
                font.pixelSize: Theme.px(17)
                placeholderText: textSetting.current.length > 0 ? textSetting.current : textSetting.hint
                inputMethodHints: textSetting.kind === "number" ? (Qt.ImhFormattedNumbersOnly | Qt.ImhNoPredictiveText)
                                  : textSetting.kind === "address" ? (Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText)
                                  : textSetting.upper ? (Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText) : Qt.ImhNoPredictiveText
                // Android: Return, as its Done hides the keyboard before Enter arrives (Enter lost) and Next makes it a Tab (roadmap 142)
                EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDefault
                onAccepted: saveButton.clicked()
            }
            AppButton {
                id: saveButton
                objectName: textSetting.objectName.length > 0 ? textSetting.objectName + "Save" : ""
                text: qsTr("Save")
                enabled: field.text.trim().length > 0
                focusPolicy: Qt.NoFocus
                onClicked: {
                    textSetting.saved(textSetting.upper ? field.text.trim().toUpperCase() : field.text.trim())
                    field.text = ""
                }
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing / 2
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Radio Setup"); Accessible.role: Accessible.Heading; color: Theme.text; font.pixelSize: Theme.px(22); font.bold: true; Layout.fillWidth: true }
            // What does this do, for a finger (WhatIsThis.qml).
            AppButton {
                objectName: "whatIsThisSetup"
                text: "?"
                Accessible.name: qsTr("What does this do")
                checked: Theme.asking
                font.bold: true
                focusPolicy: Qt.NoFocus
                onClicked: Theme.asking = !Theme.asking
            }
            AppButton { text: qsTr("Close"); focusPolicy: Qt.NoFocus; onClicked: setup.close() }
        }
        // Fifteen in a row where each gets 88 px with the spacing ("Phone/CW"
        // whole; 7 in a row elided it on an iPad's 620 px), else 8 + 7,
        // 5 + 5 + 5, 4 + 4 + 4 + 3 on a phone, 3 x 5 on the narrowest. App,
        // Spots and FTx (roadmap 131) and Alert (563) last, so the others
        // keep their numbers (openSetup, the tests' setupTabN).
        GridLayout {
            id: setupTabs
            Layout.fillWidth: true
            columns: width >= 15 * 92 ? 15 : width >= 8 * 92 ? 8 : width >= 5 * 88 ? 5 : width >= 4 * 68 ? 4 : 3
            columnSpacing: 4
            rowSpacing: 4
            Accessible.role: Accessible.PageTabList
            Accessible.name: Qt.platform.os === "ios" ? "" : qsTr("Radio Setup sections")
            Repeater {
                id: setupTabButtons
                model: [qsTr("Radio"), qsTr("Transmit"), qsTr("Phone/CW"), qsTr("Audio"), qsTr("RX"), qsTr("Network"), qsTr("XVTR"), qsTr("Amp"), qsTr("USB"), qsTr("MIDI/Keys"), qsTr("Logging"), qsTr("App"), qsTr("Spots"), qsTr("FTx"), qsTr("Alert")]
                delegate: SectionTab {
                    required property int index
                    required property string modelData
                    objectName: "setupTab" + index
                    text: modelData
                    tabIndex: index
                    tabCount: setupTabButtons.count
                    checked: setup.section === index
                    focusPolicy: Qt.NoFocus
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    onClicked: {
                        if (Engine.setupIsFirsts(index)) {   // two radios (413 a)
                            setup.close()
                            Engine.openSetup(index)
                            return
                        }
                        setup.section = index
                        Engine.screenReaderFocus(sections.children[index], false)
                    }
                }
            }
        }
        PageScroll {
            id: scroll
            objectName: "setupScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            // The description scrolls with the settings: above the tabs it
            // took a phone's screen with a large text size (Ben Morris KT4O).
            // In a layout as the sections are, so its height follows the
            // scroll bar's margin on the layout pass (a bare Label's width
            // and height bound in a loop through it).
            // The shown section's own height: the StackLayout's is that of
            // its tallest section, which left empty space to scroll under
            // every shorter one (the user, build 180 on the iPad).
            readonly property Item shownSection: sections.children[setup.section] || null
            contentHeight: setupNote.implicitHeight + Theme.spacing / 2
                           + (shownSection ? shownSection.implicitHeight : sections.implicitHeight)
            ColumnLayout {
                id: setupNote
                width: scroll.availableWidth
                Label {
                    Layout.fillWidth: true
                    text: setup.section === 1 || setup.section === 2 || (setup.section === 3 && !!Engine.translation)
                          ? qsTr("The first part is this device's own and stays on it; the rest are the radio's own settings, as in SmartSDR's Radio Setup: changes are written to the radio.")
                          : setup.section === 11
                          ? qsTr("Not a setting of the radio: how this app looks and behaves on this device.")
                          : setup.section === 12
                          ? qsTr("Where this device reads spots from: it puts them on the radio, so every program on the radio shows them. What the display shows is chosen in Controls › Spots.")
                          : setup.section === 13
                          ? qsTr("Not a setting of the radio: FT8 / FT4 in this app on this device.")
                          : setup.section === 14
                          ? qsTr("OksaSDR Alert, on this device: the stations you hunt call you when they are spotted.")
                          : setup.section === 7
                          ? qsTr("The amplifier is not a setting of the radio: this device reaches it directly, and the address stays on this device.")
                          : setup.section === 9
                          ? qsTr("The MIDI controller is not a setting of the radio: it connects to this device, and its settings stay on this device.")
                          : setup.section === 10
                          ? qsTr("Not a setting of the radio: where this device logs each QSO besides its own log, the accounts for it, and contacts to import. They stay on this device.")
                          : qsTr("These are the radio's own settings, as in SmartSDR's Radio Setup: changes are written to the radio.")
                    color: Theme.textDim
                    font.pixelSize: Theme.px(13)
                    wrapMode: Text.Wrap
                }
            }
            StackLayout {
                id: sections
                y: setupNote.implicitHeight + Theme.spacing / 2
                width: scroll.availableWidth
                // Set by showSection() (roadmap 373), not bound.
                Component.onCompleted: currentIndex = setup.section

                // ---- Radio ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    TextSetting {
                        label: qsTr("Callsign  (%1)").arg(setup.d.callsign || qsTr("not set"))
                        current: setup.d.callsign || ""
                        hint: qsTr("e.g. OH6OKSA")
                        onSaved: (t) => setup.set("callsign", t)
                    }
                    TextSetting {
                        label: qsTr("Radio name  (%1)").arg(setup.d.nickname || "–")
                        current: setup.d.nickname || ""
                        hint: qsTr("Shown in the radio list")
                        upper: false
                        onSaved: (t) => setup.set("nickname", t)
                    }
                    // How the radio lists this device to its other stations
                    // (the desktop's Station Name).
                    TextSetting {
                        objectName: "setupStationName"
                        label: qsTr("This station's name  (%1)").arg(setup.d.stationName || "–")
                        current: setup.d.stationName || ""
                        hint: qsTr("Shown to the radio's other stations")
                        upper: false
                        onSaved: (t) => setup.set("stationName", t)
                    }
                    Heading { text: qsTr("Remote") }
                    OnOff {
                        label: qsTr("Remote on (SmartLink may power the radio on)")
                        on: !!setup.d.remoteOn
                        onToggled: (v) => setup.set("remoteOn", v)
                    }
                    OnOff {
                        label: qsTr("Mute the radio's own audio while remote")
                        on: !!setup.d.muteLocalWhenRemote
                        onToggled: (v) => setup.set("muteLocalWhenRemote", v)
                    }
                    Heading { text: qsTr("Stations") }
                    // Several stations at once (multiFLEX), as the radio
                    // reports it: firmware 4.3 refuses "radio set mf_enable"
                    // (could not parse), so it is shown, not set.
                    Info {
                        objectName: "setupMultiFlex"
                        visible: !!setup.d.multiFlexKnown
                        label: qsTr("multiFLEX (several stations)")
                        value: setup.d.multiFlex ? qsTr("On") : qsTr("Off")
                    }
                    AppButton {
                        text: qsTr("Connected stations (%1)…").arg(Engine.stations.length)
                        leftPadding: 16
                        rightPadding: 16
                        Layout.preferredHeight: Theme.touchTarget
                        onClicked: {
                            setup.close()
                            Engine.requestStations()
                        }
                    }
                    // Roadmap 413 (a) (Ian Gilchrist VK1HF): two radios at once.
                    Heading { text: qsTr("Second radio") }
                    Label {
                        Layout.fillWidth: true
                        text: Engine.second ? qsTr("This is the second radio's Radio Setup. The first one is %1.").arg(Engine.other ? Engine.other.radioLabel : "")
                            : Engine.other ? qsTr("Open now: %1. A tap on a radio's slice button chooses the radio: the controls, the settings and the sound there are that radio's.").arg(Engine.other.radioLabel)
                            : qsTr("Another FLEX of yours can be open beside this one, with its own slices, controls and sound. One of the two transmits at a time.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        AppButton {
                            id: secondOpen
                            objectName: "secondOpen"
                            visible: !Engine.other
                            text: qsTr("Open a second radio…")
                            leftPadding: 16
                            rightPadding: 16
                            Layout.preferredHeight: Theme.touchTarget
                            focusPolicy: Qt.NoFocus
                            property var found: []
                            property bool none: false
                            onClicked: {
                                found = Engine.secondCandidates()
                                none = found.length === 0
                                if (!none) secondChooser.open()
                            }
                            ChooserPopup {
                                id: secondChooser
                                objectName: "secondChooser"
                                title: qsTr("Second radio")
                                options: secondOpen.found.map((r) => r.name)
                                y: secondOpen.height + 4
                                onPicked: (name) => {
                                    const r = secondOpen.found.find((x) => x.name === name)
                                    if (!r) return
                                    setup.close()
                                    Engine.openSecondRadio(r.name, r.address)
                                }
                            }
                        }
                        AppButton {
                            objectName: "secondClose"
                            visible: !!Engine.other
                            text: qsTr("Close %1").arg(Engine.second ? Engine.radioLabel : Engine.other ? Engine.other.radioLabel : "")
                            leftPadding: 16
                            rightPadding: 16
                            Layout.preferredHeight: Theme.touchTarget
                            focusPolicy: Qt.NoFocus
                            onClicked: {
                                setup.close()
                                Engine.closeSecondRadio()
                            }
                        }
                        Label {
                            visible: secondOpen.visible && secondOpen.none
                            text: qsTr("No other radio is known here yet: add it first on the start page.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    Heading { text: qsTr("About the radio") }
                    Info { label: qsTr("Model"); value: setup.d.model || "" }
                    Info { label: qsTr("Serial"); value: setup.d.serial || "" }
                    Info { label: qsTr("Firmware"); value: setup.d.version || "" }
                    Info { label: qsTr("Region"); value: setup.d.region || "" }
                    Info { label: qsTr("Address"); value: setup.d.ip || "" }
                    Info { label: qsTr("Options"); value: setup.d.options || "" }
                    Heading { visible: !!setup.d.licenseKnown; text: qsTr("License") }
                    Info { visible: !!setup.d.licenseKnown; label: qsTr("Subscription"); value: setup.d.licenseSubscription || "" }
                    Info { visible: !!setup.d.licenseKnown; label: qsTr("Expires"); value: setup.d.licenseExpiration || "" }
                    Info { visible: !!setup.d.licenseKnown; label: qsTr("Highest licensed version"); value: setup.d.licenseMaxVersion || "" }
                    Info { visible: !!setup.d.licenseKnown; label: qsTr("Radio ID"); value: setup.d.licenseRadioId || "" }
                    // GPS, with one fitted: what the radio reports (nothing
                    // to set, as on the desktop).
                    Heading { visible: !!setup.d.gpsKnown; text: qsTr("GPS") }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Status"); value: setup.d.gpsStatus || "" }
                    Info {
                        visible: !!setup.d.gpsKnown
                        label: qsTr("Satellites")
                        value: qsTr("%1 tracked, %2 visible").arg(setup.d.gpsTracked || 0).arg(setup.d.gpsVisible || 0)
                    }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Grid"); value: setup.d.gpsGrid || "" }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Latitude"); value: setup.d.gpsLat || "" }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Longitude"); value: setup.d.gpsLon || "" }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Altitude"); value: setup.d.gpsAltitude || "" }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("Frequency error"); value: setup.d.gpsFreqError || "" }
                    Info { visible: !!setup.d.gpsKnown; label: qsTr("UTC"); value: setup.d.gpsTime || "" }
                    // Restart the radio (asked first): every station loses
                    // it until it is back, a minute or so.
                    AppButton {
                        objectName: "setupReboot"
                        visible: !!setup.d.canReboot
                        text: qsTr("Restart the radio…")
                        leftPadding: 16
                        rightPadding: 16
                        Layout.topMargin: Theme.spacing
                        Layout.preferredHeight: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        onClicked: setup.setRisky(qsTr("Restart the radio?"),
                                                  qsTr("Every station connected to it loses the radio until it has started again, about a minute. Over SmartLink, connect again by hand."),
                                                  () => Engine.rebootRadio(), qsTr("Restart"))
                    }
                }

                // ---- Transmit ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    // This device's part first (roadmap 131: from the TX tab).
                    Heading { text: qsTr("This device: PTT key (not in CW)") }
                    PttKeySetup { Layout.fillWidth: true }
                    // Space as PTT (roadmap 209, Justin Mann AI5OS): off for a
                    // screen reader that presses the controls with Space.
                    Heading { text: qsTr("This device: the keyboard") }
                    OnOff {
                        objectName: "spaceIsPtt"
                        label: qsTr("Space is PTT")
                        on: Engine.spaceIsPtt
                        onToggled: (v) => Engine.spaceIsPtt = v
                    }
                    Label {
                        Layout.fillWidth: true
                        // The keys by their names on the device at hand.
                        text: Qt.platform.os === "ios" || Qt.platform.os === "osx"
                              ? qsTr("With a keyboard, Space keys as PTT. Off: it keys nothing, for a screen reader that presses with Space. Pressed with Control and Option together (VoiceOver's keys) or with Command it never keys.")
                              : qsTr("With a keyboard, Space keys as PTT. Off: it keys nothing, for a screen reader that presses with Space. Pressed with Ctrl and Alt together or with the Search (Windows) key it never keys.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    // The letter keys that transmit (roadmap 227, Justin Mann
                    // AI5OS; WCAG 2.1.4): on as before, off for a stray key or
                    // a dictation that must key nothing.
                    OnOff {
                        objectName: "letterKeysTx"
                        label: qsTr("T and A transmit")
                        on: Engine.letterKeysTx
                        onToggled: (v) => Engine.letterKeysTx = v
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("With a keyboard, T keys TUNE (Shift+T two tones) and A starts an ATU tune. Off: these letters key nothing, so an accidental key or a dictation cannot key the radio.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Heading { text: qsTr("The radio") }
                    Level {
                        label: qsTr("Maximum power")
                        unit: " %"
                        current: setup.d.maxPower || 0
                        onCommitted: (v) => setup.set("maxPower", v)
                    }
                    Level {
                        label: qsTr("TX delay")
                        unit: " ms"
                        to: 500
                        stepSize: 5
                        current: setup.d.txDelay || 0
                        onCommitted: (v) => setup.set("txDelay", v)
                    }
                    Level {
                        label: qsTr("Transmit timeout (0 = off)")
                        unit: " s"
                        to: 600
                        stepSize: 10
                        current: setup.d.interlockTimeoutS || 0
                        onCommitted: (v) => setup.set("interlockTimeoutS", v)
                    }
                    // The radio's own setting, as SmartSDR's Show TX in
                    // waterfall: off, the waterfall waits while transmitting.
                    // APD's sampler port per TX antenna and its equalizer
                    // reset (FLEX-8000, Aurora; SmartSDR 4.2.18+), as the
                    // desktop's Radio Setup › APD: INTERNAL samples inside
                    // the radio; RX_A, RX_B, XVTA, XVTB take a coupled sample
                    // of an external amplifier's output.
                    Heading { visible: !!Engine.apd.configurable; text: qsTr("APD (adaptive pre-distortion)") }
                    Repeater {
                        // An antenna with only INTERNAL to choose has nothing to set.
                        model: Engine.apd.configurable ? Engine.apd.samplers.filter(x => x.available.length > 1) : []
                        delegate: Choice {
                            required property var modelData
                            objectName: "apdSampler" + modelData.ant
                            label: qsTr("Sampler for %1").arg(modelData.ant)
                            options: modelData.available.map(p => ({ label: p, value: p }))
                            columns: Math.min(5, modelData.available.length)
                            current: modelData.selected
                            onChosen: (v) => Engine.setApdSampler(modelData.ant, v)
                        }
                    }
                    RowLayout {
                        visible: !!Engine.apd.configurable
                        Layout.fillWidth: true
                        Label { text: qsTr("Equalizer"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
                        AppButton {
                            objectName: "apdReset"
                            text: qsTr("Reset")
                            leftPadding: 16
                            rightPadding: 16
                            focusPolicy: Qt.NoFocus
                            onClicked: Engine.resetApdEqualizer()
                        }
                    }
                    OnOff {
                        label: qsTr("Show my transmission in the waterfall")
                        on: !!setup.d.showTxInWaterfall
                        onToggled: (v) => setup.set("showTxInWaterfall", v)
                    }
                    Heading { text: qsTr("TUNE signal") }
                    RowLayout {
                        Layout.fillWidth: true
                        AppButton {
                            text: qsTr("Single tone")
                            Accessible.name: qsTr("%1: %2").arg(qsTr("TUNE signal")).arg(text)
                            checked: setup.d.tuneMode === "single_tone"
                            focusPolicy: Qt.NoFocus
                            Layout.fillWidth: true
                            onClicked: setup.set("tuneMode", "single_tone")
                        }
                        AppButton {
                            text: qsTr("Two tone")
                            Accessible.name: qsTr("%1: %2").arg(qsTr("TUNE signal")).arg(text)
                            checked: setup.d.tuneMode === "two_tone"
                            focusPolicy: Qt.NoFocus
                            Layout.fillWidth: true
                            onClicked: setup.set("tuneMode", "two_tone")
                        }
                    }

                    // ---- Keying an amplifier: SmartSDR's Timings and
                    // Interlocks and its TX Band Settings, as the desktop's
                    // Transmit tab, so no other program is needed ----
                    Heading { text: qsTr("Keying outputs: delay after PTT") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Each output closes this long after PTT, and the radio's signal waits for TX delay, so an amplifier's relays are set before RF arrives (an amplifier needs about 20 ms: e.g. TX1 20 ms, TX delay 30 ms). Kept in the radio's TX profile (%1).").arg(setup.d.txProfile || "–")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Level {
                        label: qsTr("RCA TX1")
                        unit: " ms"
                        to: 500
                        stepSize: 5
                        current: setup.d.tx1Delay || 0
                        onCommitted: (v) => setup.set("tx1Delay", v)
                    }
                    Level {
                        label: qsTr("RCA TX2")
                        unit: " ms"
                        to: 500
                        stepSize: 5
                        current: setup.d.tx2Delay || 0
                        onCommitted: (v) => setup.set("tx2Delay", v)
                    }
                    Level {
                        label: qsTr("RCA TX3")
                        unit: " ms"
                        to: 500
                        stepSize: 5
                        current: setup.d.tx3Delay || 0
                        onCommitted: (v) => setup.set("tx3Delay", v)
                    }
                    Level {
                        label: qsTr("ACC TX")
                        unit: " ms"
                        to: 500
                        stepSize: 5
                        current: setup.d.accTxDelay || 0
                        onCommitted: (v) => setup.set("accTxDelay", v)
                    }

                    Heading { text: qsTr("TX REQ inputs") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("A footswitch or sequencer on a TX REQ input keys the radio, on the bands where that input is on (below). Active low: a contact to ground transmits, the usual way. Active high: a high level transmits, and so does an open input.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: [{ key: "rcaTxReqPolarity", band: "rcaTxReq", label: qsTr("RCA TX REQ"), name: "Rca" },
                                { key: "accTxReqPolarity", band: "accTxReq", label: qsTr("ACC TX REQ"), name: "Acc" }]
                        delegate: RowLayout {
                            id: polarity
                            required property var modelData
                            Layout.fillWidth: true
                            readonly property bool high: (setup.d[modelData.key] || 0) === 1
                            Label { text: polarity.modelData.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true; wrapMode: Text.Wrap }
                            AppButton {
                                objectName: "txReq" + polarity.modelData.name + "Low"
                                text: qsTr("Active low")
                                Accessible.name: qsTr("%1: %2").arg(polarity.modelData.label).arg(text)
                                checked: !polarity.high
                                Layout.preferredWidth: Math.max(Theme.buttonWidth * 1.5, implicitWidth)
                                onClicked: if (polarity.high) setup.set(polarity.modelData.key, 0)
                            }
                            AppButton {
                                objectName: "txReq" + polarity.modelData.name + "High"
                                text: qsTr("Active high")
                                Accessible.name: qsTr("%1: %2").arg(polarity.modelData.label).arg(text)
                                checked: polarity.high
                                Layout.preferredWidth: Math.max(Theme.buttonWidth * 1.5, implicitWidth)
                                onClicked: {
                                    if (polarity.high) return
                                    const key = polarity.modelData.key
                                    setup.setRisky(qsTr("%1 active high?").arg(polarity.modelData.label),
                                                   qsTr("An open input then keys the radio: with nothing plugged in, the radio transmits on every band where %1 is on. Switch only with a sequencer that drives the input high to transmit.").arg(polarity.modelData.label),
                                                   () => setup.set(key, 1))
                                }
                            }
                        }
                    }

                    OnOff {
                        objectName: "pttMicOverride"
                        visible: !!setup.d.pttMicOverrideKnown
                        label: qsTr("PTT mic override (a hardware PTT sends the analog mic, whatever the TX source)")
                        on: !!setup.d.pttMicOverride
                        onToggled: (v) => setup.set("pttMicOverride", v)
                    }

                    Heading { text: qsTr("Inhibit during TUNE (this device)") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("The outputs held open while TUNE or the ATU transmits, so tuning at low power does not key the amplifier; only the outputs this turned off close again after, so one off on the band stays off. This device's setting, as the desktop's. SmartSDR 4.3 radios can also do it themselves per band: TX band settings below.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    OnOff { objectName: "tuneInhibitTx1"; label: qsTr("RCA TX1"); on: !!setup.d.TuneInhibitTx1; onToggled: (v) => setup.set("TuneInhibitTx1", v) }
                    OnOff { objectName: "tuneInhibitTx2"; label: qsTr("RCA TX2"); on: !!setup.d.TuneInhibitTx2; onToggled: (v) => setup.set("TuneInhibitTx2", v) }
                    OnOff { objectName: "tuneInhibitTx3"; label: qsTr("RCA TX3"); on: !!setup.d.TuneInhibitTx3; onToggled: (v) => setup.set("TuneInhibitTx3", v) }
                    OnOff { objectName: "tuneInhibitAccTx"; label: qsTr("ACC TX"); on: !!setup.d.TuneInhibitAccTx; onToggled: (v) => setup.set("TuneInhibitAccTx", v) }

                    Heading { text: qsTr("TX band settings") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Per band: the power, and which keying outputs and TX REQ inputs work there (TX profile %1). Pick a band:").arg(setup.d.txProfile || "–")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: width >= 7 * 64 ? 7 : 5
                        columnSpacing: 4
                        rowSpacing: 4
                        Repeater {
                            model: setup.txBandList
                            delegate: AppButton {
                                required property var modelData
                                objectName: "txBand" + modelData.name
                                text: setup.bandLabel(modelData.name)
                                checked: setup.txBandId === modelData.id
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                onClicked: setup.txBandId = modelData.id
                            }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: setup.txBand !== null
                        spacing: Theme.spacing / 2
                        readonly property var b: setup.txBand || ({})
                        readonly property string band: setup.txBand ? setup.bandLabel(setup.txBand.name) : ""
                        Level {
                            label: qsTr("RF power on %1").arg(parent.band)
                            unit: " %"
                            current: parent.b.rfPower || 0
                            onCommitted: (v) => setup.setBand("rfPower", v)
                        }
                        Level {
                            label: qsTr("Tune power on %1").arg(parent.band)
                            unit: " %"
                            current: parent.b.tunePower || 0
                            onCommitted: (v) => setup.setBand("tunePower", v)
                        }
                        OnOff { objectName: "txBandTx1"; label: qsTr("RCA TX1 output"); on: !!parent.b.tx1; onToggled: (v) => setup.setBand("tx1", v) }
                        OnOff { objectName: "txBandTx2"; label: qsTr("RCA TX2 output"); on: !!parent.b.tx2; onToggled: (v) => setup.setBand("tx2", v) }
                        OnOff { objectName: "txBandTx3"; label: qsTr("RCA TX3 output"); on: !!parent.b.tx3; onToggled: (v) => setup.setBand("tx3", v) }
                        OnOff { objectName: "txBandAccTx"; label: qsTr("ACC TX output"); on: !!parent.b.accTx; onToggled: (v) => setup.setBand("accTx", v) }
                        // SmartSDR 4.3+: the radio itself holds RCA TX1-3 open
                        // during TUNE on this band (only a radio that reports it).
                        OnOff {
                            objectName: "txBandTuneSuppress"
                            visible: !!parent.b.tuneSuppressKnown
                            label: qsTr("RCA TX1-3 held off during TUNE (the radio's own)")
                            on: !!parent.b.tuneSuppress
                            onToggled: (v) => setup.setBand("tuneSuppress", v)
                        }
                        OnOff {
                            objectName: "txBandRcaTxReq"
                            label: qsTr("RCA TX REQ input")
                            on: !!parent.b.rcaTxReq
                            onToggled: (v) => {
                                if (v && setup.d.rcaTxReqPolarity === 1)
                                    setup.setRisky(qsTr("RCA TX REQ on %1?").arg(parent.band),
                                                   qsTr("The input is set active high: with nothing plugged in, the radio transmits on %1 as soon as this is on.").arg(parent.band),
                                                   () => setup.setBand("rcaTxReq", true))
                                else
                                    setup.setBand("rcaTxReq", v)
                            }
                        }
                        OnOff {
                            objectName: "txBandAccTxReq"
                            label: qsTr("ACC TX REQ input")
                            on: !!parent.b.accTxReq
                            onToggled: (v) => {
                                if (v && setup.d.accTxReqPolarity === 1)
                                    setup.setRisky(qsTr("ACC TX REQ on %1?").arg(parent.band),
                                                   qsTr("The input is set active high: with nothing plugged in, the radio transmits on %1 as soon as this is on.").arg(parent.band),
                                                   () => setup.setBand("accTxReq", true))
                                else
                                    setup.setBand("accTxReq", v)
                            }
                        }
                        OnOff { objectName: "txBandInhibit"; label: qsTr("PTT inhibit (no transmitting on %1)").arg(parent.band); on: !!parent.b.inhibit; onToggled: (v) => setup.setBand("inhibit", v) }
                        OnOff { objectName: "txBandHwAlc"; label: qsTr("Hardware ALC (the amplifier's, at the ALC jack)"); on: !!parent.b.hwAlc; onToggled: (v) => setup.setBand("hwAlc", v) }
                    }
                }

                // ---- Phone/CW ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    // This device's part first (roadmap 131: from the CW tab).
                    Heading { text: qsTr("This device: CW keying") }
                    CwKeyingSetup { Layout.fillWidth: true }
                    // The radio's CW keyer next to this device's keying (the user,
                    // build 201's preview: the microphone sat between them).
                    Heading { text: qsTr("CW keyer") }
                    Level {
                        label: qsTr("Break-in delay")
                        unit: " ms"
                        to: 2000
                        stepSize: 10
                        current: setup.d.cwDelay || 0
                        onCommitted: (v) => setup.set("cwDelay", v)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Iambic"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
                        AppButton { text: qsTr("Off"); Accessible.name: qsTr("%1: %2").arg(qsTr("Iambic")).arg(text); checked: !setup.d.iambic; focusPolicy: Qt.NoFocus; Layout.preferredWidth: 56; onClicked: setup.set("iambic", false) }
                        AppButton {
                            text: "A"
                            Accessible.name: qsTr("%1: %2").arg(qsTr("Iambic")).arg(text)
                            checked: !!setup.d.iambic && setup.d.iambicMode === 0
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: 56
                            onClicked: { setup.set("iambic", true); setup.set("iambicMode", 0) }
                        }
                        AppButton {
                            text: "B"
                            Accessible.name: qsTr("%1: %2").arg(qsTr("Iambic")).arg(text)
                            checked: !!setup.d.iambic && setup.d.iambicMode === 1
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: 56
                            onClicked: { setup.set("iambic", true); setup.set("iambicMode", 1) }
                        }
                    }
                    OnOff { label: qsTr("Swap paddles"); on: !!setup.d.swapPaddles; onToggled: (v) => setup.set("swapPaddles", v) }
                    // CW on the upper or the lower sideband (the radio's CW
                    // mode; CWL as the desktop's Sideband).
                    Choice {
                        objectName: "setupCwSideband"
                        label: qsTr("CW sideband")
                        options: [{ label: qsTr("CWU (upper)"), value: false }, { label: qsTr("CWL (lower)"), value: true }]
                        columns: 2
                        current: !!setup.d.cwlEnabled
                        onChosen: (v) => setup.set("cwlEnabled", v)
                    }
                    OnOff {
                        objectName: "setupSyncCwx"
                        label: qsTr("CWX text at the keyer's speed")
                        on: !!setup.d.syncCwx
                        onToggled: (v) => setup.set("syncCwx", v)
                    }
                    // Roadmap 411: the CW text's waiting and keyed letters.
                    CwxColoursSetup { Layout.fillWidth: true }
                    Heading { text: qsTr("Microphone") }
                    OnOff { label: qsTr("Mic bias (electret microphones)"); on: !!setup.d.micBias; onToggled: (v) => setup.set("micBias", v) }
                    OnOff { label: qsTr("Mic boost (+20 dB)"); on: !!setup.d.micBoost; onToggled: (v) => setup.set("micBoost", v) }
                    OnOff {
                        objectName: "setupMetInRx"
                        label: qsTr("Mic level meter in receive too")
                        on: !!setup.d.metInRx
                        onToggled: (v) => setup.set("metInRx", v)
                    }
                    // This device's microphone gain is the TX tab's Mic level.
                    Heading { text: qsTr("RTTY") }
                    Level {
                        objectName: "setupRttyMark"
                        label: qsTr("The radio's default RTTY mark")
                        unit: " Hz"
                        from: 300
                        to: 3000
                        stepSize: 5
                        current: setup.d.rttyMarkDefault || 2125
                        onCommitted: (v) => setup.set("rttyMarkDefault", v)
                    }
                }

                // ---- Audio ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    // Roadmap 585; nothing in a build without it.
                    Loader {
                        active: !!Engine.translation
                        visible: active
                        source: "TranslationSetup.qml"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1   // the page's width, never the texts'
                    }
                    Heading { text: qsTr("The radio's own audio outputs") }
                    Level { label: qsTr("Line out"); current: setup.d.lineoutGain || 0; onCommitted: (v) => setup.set("lineoutGain", v) }
                    OnOff { label: qsTr("Line out muted"); on: !!setup.d.lineoutMute; onToggled: (v) => setup.set("lineoutMute", v) }
                    Level { label: qsTr("Headphones"); current: setup.d.headphoneGain || 0; onCommitted: (v) => setup.set("headphoneGain", v) }
                    OnOff { label: qsTr("Headphones muted"); on: !!setup.d.headphoneMute; onToggled: (v) => setup.set("headphoneMute", v) }
                    OnOff {
                        objectName: "setupFrontSpeaker"
                        visible: !!setup.d.frontSpeakerKnown
                        label: qsTr("Front speaker muted")
                        on: !!setup.d.frontSpeakerMute
                        onToggled: (v) => setup.set("frontSpeakerMute", v)
                    }
                    // This computer's speaker and microphone (the Linux build;
                    // a phone or tablet routes them itself). System default
                    // follows the desktop's own choice.
                    Heading { visible: Engine.audioDevicesChoosable; text: qsTr("This computer's audio") }
                    Label {
                        visible: Engine.audioDevicesChoosable
                        Layout.fillWidth: true
                        text: qsTr("Not the radio's: the speaker and microphone this app uses on this computer.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: Engine.audioDevicesChoosable
                               ? [{ label: qsTr("Speaker"), name: "setupAudioOutput", list: Engine.audioOutputs, out: true },
                                  { label: qsTr("Microphone"), name: "setupAudioInput", list: Engine.audioInputs, out: false }]
                               : []
                        delegate: RowLayout {
                            id: deviceRow
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            Label {
                                text: deviceRow.modelData.label
                                color: Theme.text
                                font.pixelSize: Theme.px(15)
                                Layout.preferredWidth: Theme.px(110)
                            }
                            AppComboBox {
                                objectName: deviceRow.modelData.name
                                Accessible.name: deviceRow.modelData.label
                                Component.onCompleted: contentItem.Accessible.ignored = true
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.touchTarget
                                font.pixelSize: Theme.buttonFont
                                model: deviceRow.modelData.list.map(d => d.name)
                                currentIndex: deviceRow.modelData.list.findIndex(d => d.current)
                                onActivated: (i) => deviceRow.modelData.out
                                                    ? Engine.setAudioOutputId(deviceRow.modelData.list[i].id)
                                                    : Engine.setAudioInputId(deviceRow.modelData.list[i].id)
                            }
                        }
                    }
                }

                // ---- RX: calibration, the 10 MHz reference, binaural
                // receive and the radio's filters, as the desktop's Receive
                // and Filters pages ----
                ColumnLayout {
                    id: rx
                    spacing: Theme.spacing / 2
                    readonly property var calWords: ({ "starting": qsTr("Starting…"), "running": qsTr("Calibrating…"),
                                                       "error": qsTr("The radio refused (%1); the offset is back at %2 ppb.").arg(setup.d.calResult || "").arg(setup.d.calPrevPpb || 0),
                                                       "timeout": qsTr("No end reported in 20 s. The offset was %1 ppb before: enter it below to go back.").arg(setup.d.calPrevPpb || 0),
                                                       "done": qsTr("Done: %1 ppb").arg(setup.d.calResult || "–") })
                    function oscLabel(v) {
                        return v === "auto" ? qsTr("Auto") : v === "tcxo" ? qsTr("TCXO") : v === "gpsdo" ? qsTr("GPSDO")
                             : v === "external" ? qsTr("External 10 MHz") : (v || "").toUpperCase()
                    }
                    Heading { text: qsTr("Frequency calibration") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("The radio measures a steady carrier of known frequency (a GPS-locked source, or a time station such as WWV on 10 or 15 MHz, strong and in the clear) and sets its own frequency offset from it. Or enter the offset yourself.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                    TextSetting {
                        kind: "number"
                        objectName: "setupCalFreq"
                        label: qsTr("Calibration frequency  (%1 MHz)").arg(Number(setup.d.calFreq || 0).toFixed(6))
                        current: Number(setup.d.calFreq || 0).toFixed(6)
                        hint: qsTr("MHz, e.g. 15.000000")
                        upper: false
                        onSaved: (t) => { const v = parseFloat(t.replace(",", ".")); if (v > 0) setup.set("calFreq", v) }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        AppButton {
                            objectName: "setupCalStart"
                            text: qsTr("Calibrate")
                            enabled: setup.d.calState !== "starting" && setup.d.calState !== "running"
                            leftPadding: 16
                            rightPadding: 16
                            focusPolicy: Qt.NoFocus
                            onClicked: setup.setRisky(qsTr("Calibrate on %1 MHz?").arg(Number(setup.d.calFreq || 0).toFixed(6)),
                                                      qsTr("The radio clears its frequency offset (now %1 ppb) and measures it again on that carrier. Without a strong, steady carrier there it measures noise: check the frequency first.").arg(setup.d.freqErrorPpb || 0),
                                                      () => Engine.startCalibration(), qsTr("Calibrate"))
                        }
                        Label {
                            Layout.fillWidth: true
                            text: rx.calWords[setup.d.calState || ""] || ""
                            color: setup.d.calState === "done" ? Theme.good
                                 : setup.d.calState === "error" || setup.d.calState === "timeout" ? Theme.transmit : Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.Wrap
                        }
                    }
                    TextSetting {
                        kind: "number"
                        objectName: "setupFreqError"
                        label: qsTr("Frequency offset  (%1 ppb)").arg(setup.d.freqErrorPpb || 0)
                        current: String(setup.d.freqErrorPpb || 0)
                        hint: qsTr("parts per billion")
                        upper: false
                        onSaved: (t) => { const v = parseInt(t); if (!isNaN(v)) setup.set("freqErrorPpb", v) }
                    }
                    Heading { text: qsTr("10 MHz reference") }
                    // The sources the radio has (as the desktop offers them);
                    // a change asks first: on an input with no signal the
                    // radio unlocks and drifts.
                    Choice {
                        objectName: "setupOsc"
                        options: {
                            const o = [{ label: qsTr("Auto"), value: "auto" }]
                            const st = setup.d.oscState || ""
                            const cur = setup.d.oscSetting || ""
                            if (st.length > 0 || setup.d.tcxoPresent || cur === "tcxo") o.push({ label: qsTr("TCXO"), value: "tcxo" })
                            if (setup.d.gpsdoPresent || cur === "gpsdo" || st === "gpsdo") o.push({ label: qsTr("GPSDO"), value: "gpsdo" })
                            if (st.length > 0 || setup.d.extPresent || cur === "external") o.push({ label: qsTr("External"), value: "external" })
                            return o
                        }
                        columns: 4
                        current: setup.d.oscSetting || ""
                        onChosen: (v) => setup.setRisky(qsTr("Use %1 as the reference?").arg(rx.oscLabel(v)),
                                                        qsTr("The radio's frequency reference changes. With no signal on the chosen input the radio unlocks and its frequency drifts."),
                                                        () => setup.set("oscillator", v), qsTr("Switch"))
                    }
                    Label {
                        Layout.fillWidth: true
                        readonly property string st: setup.d.oscState || ""
                        text: st.length === 0 ? qsTr("Waiting for the radio's oscillator status")
                            : (setup.d.oscSetting === "auto" && st !== "auto" ? qsTr("Auto → %1").arg(rx.oscLabel(st)) : rx.oscLabel(st))
                              + (setup.d.oscLocked ? qsTr(", locked") : qsTr(", not locked"))
                              + (st === "external" && !setup.d.extPresent ? qsTr(" (no signal found)") : "")
                        color: st.length === 0 ? Theme.textDim : setup.d.oscLocked ? Theme.good : Theme.transmit
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                    // Binaural receive and the digital modes' low-latency
                    // filters as the radio reports them: firmware 4.3 refuses
                    // "radio set binaural_rx" and "low_latency_digital_modes"
                    // (could not parse), so they are shown, not set.
                    Heading { text: qsTr("Receive audio") }
                    Info {
                        objectName: "setupBinaural"
                        label: qsTr("Binaural receive")
                        value: setup.d.binauralRx ? qsTr("On") : qsTr("Off")
                    }
                    // The radio's filter sharpness per mode: 0 the least delay
                    // (low latency), 3 the sharpest skirts; Auto lets the
                    // radio choose. As the desktop's Filters page.
                    Heading { visible: !!setup.d.filtersKnown; text: qsTr("Filters: low latency 0 … 3 sharp") }
                    Repeater {
                        model: setup.d.filtersKnown
                               ? [{ mode: "voice", label: qsTr("Voice"), level: setup.d.filterVoice, auto: setup.d.filterVoiceAuto },
                                  { mode: "cw", label: qsTr("CW"), level: setup.d.filterCw, auto: setup.d.filterCwAuto },
                                  { mode: "digital", label: qsTr("Digital"), level: setup.d.filterDigital, auto: setup.d.filterDigitalAuto }]
                               : []
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: modelData.label; color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
                            Repeater {
                                model: 4
                                delegate: AppButton {
                                    required property int index
                                    objectName: "setupFilter" + parent.modelData.mode + index
                                    text: index
                                    // "Voice filter: 0" (the row's label beside it).
                                    Accessible.name: qsTr("%1 filter: %2").arg(parent.modelData.label).arg(text)
                                    checked: !parent.modelData.auto && parent.modelData.level === index
                                    enabled: !parent.modelData.auto
                                    focusPolicy: Qt.NoFocus
                                    Layout.preferredWidth: 40
                                    onClicked: setup.set("filterLevel", { mode: parent.modelData.mode, value: index })
                                }
                            }
                            AppButton {
                                objectName: "setupFilterAuto" + modelData.mode
                                text: qsTr("Auto")
                                Accessible.name: qsTr("%1 filter: %2").arg(modelData.label).arg(text)
                                checked: !!modelData.auto
                                focusPolicy: Qt.NoFocus
                                onClicked: setup.set("filterAuto", { mode: modelData.mode, value: !checked })
                            }
                        }
                    }
                    Info {
                        objectName: "setupLowLatency"
                        visible: !!setup.d.filtersKnown
                        label: qsTr("Low-latency digital filters")
                        value: setup.d.lowLatencyDigital ? qsTr("On") : qsTr("Off")
                    }
                    // Roadmap 564 (Stephen Mitchell K7CB): the user's own names
                    // for the antenna ports, kept on this device for this
                    // radio; the radio has no place for them.
                    Heading { text: qsTr("Antenna names") }
                    Label {
                        Layout.fillWidth: true
                        text: Engine.antennaPorts.length > 0
                              ? qsTr("Shown on the main screen and in the RX and TX antenna lists. Kept on this device. Empty: the port's own name.")
                              : qsTr("Connect to a radio to see its antenna ports.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Flow {
                        id: antennaFlow
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        Repeater {
                            model: Engine.antennaPorts
                            delegate: RowLayout {
                                id: antennaRow
                                required property string modelData
                                readonly property string saved: Engine.antennaNames[modelData] || ""
                                spacing: 6
                                // No binding: a save in the middle of the typing
                                // would take the space after a word away.
                                onSavedChanged: if (!antennaField.activeFocus) antennaField.text = saved
                                Component.onCompleted: antennaField.text = saved
                                function save() {
                                    antennaTimer.stop()
                                    if (antennaField.text.trim() !== saved) Engine.setAntennaName(modelData, antennaField.text)
                                }
                                Label {
                                    text: antennaRow.modelData
                                    color: Theme.text
                                    font.pixelSize: Theme.px(15)
                                    Layout.preferredWidth: Math.ceil(Theme.px(15) * 3.1)
                                }
                                AppTextField {
                                    id: antennaField
                                    objectName: "antennaName" + antennaRow.modelData
                                    Accessible.name: qsTr("Name for %1").arg(antennaRow.modelData)
                                    text: ""
                                    placeholderText: qsTr("Name")
                                    maximumLength: 16
                                    font.pixelSize: Theme.px(15)
                                    // Two ports beside each other on a phone.
                                    Layout.preferredWidth: Math.round(Math.min(Theme.px(15) * 9,
                                        (antennaFlow.width - antennaFlow.spacing) / 2 - Theme.px(15) * 3.1 - 8))
                                    inputMethodHints: Qt.ImhNoPredictiveText
                                    EnterKey.type: Qt.platform.os === "android" ? Qt.EnterKeyReturn : Qt.EnterKeyDone
                                    onTextEdited: antennaTimer.restart()
                                    onEditingFinished: antennaRow.save()
                                    onAccepted: focus = false
                                }
                                // A name written and the page closed at once.
                                Timer { id: antennaTimer; interval: 700; onTriggered: antennaRow.save() }
                                Component.onDestruction: if (antennaTimer.running) save()
                            }
                        }
                    }
                    // Roadmap 50 (model C): a KiwiSDR on the internet as a
                    // slice's receive antenna, upstream's virtual RX antenna.
                    // Receive only; the radio is told nothing.
                    Heading { text: qsTr("KiwiSDR receivers") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("A KiwiSDR on the internet can be a slice's receive antenna: tap the slice's RX antenna and choose KIWI: and the receiver's name. The Flex still transmits, and the Kiwi is silent while it does. The receiver's operator sees your internet address and the callsign set on the Radio tab.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: Engine.kiwiReceivers
                        delegate: RowLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            Label {
                                text: modelData.name
                                color: Engine.kiwiActive === modelData.name ? Theme.accent : Theme.text
                                font.bold: true
                                font.pixelSize: Theme.px(15)
                            }
                            Label {
                                text: modelData.address
                                color: Theme.textDim
                                font.pixelSize: Theme.px(14)
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            AppButton {
                                objectName: "kiwiRemove" + index
                                text: qsTr("Remove")
                                Accessible.name: qsTr("Remove %1").arg(modelData.name)
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.removeKiwiReceiver(index)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        AppTextField {
                            id: kiwiName
                            objectName: "kiwiName"
                            Accessible.name: qsTr("Receiver name")
                            placeholderText: qsTr("Name")
                            font.pixelSize: Theme.px(15)
                            Layout.preferredWidth: Math.round(Theme.px(15) * 6)
                            inputMethodHints: Qt.ImhNoPredictiveText
                        }
                        LongField {
                            id: kiwiAddress
                            objectName: "kiwiAddress"
                            Accessible.name: qsTr("Receiver address")
                            placeholderText: qsTr("Address:port")
                            font.pixelSize: Theme.px(15)
                            Layout.fillWidth: true
                            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                        }
                        AppButton {
                            objectName: "kiwiAdd"
                            text: qsTr("Add")
                            enabled: kiwiAddress.text.trim().length > 0
                            focusPolicy: Qt.NoFocus
                            onClicked: {
                                if (Engine.addKiwiReceiver(kiwiName.text, kiwiAddress.text)) {
                                    kiwiName.text = ""
                                    kiwiAddress.text = ""
                                }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        AppButton {
                            objectName: "kiwiFind"
                            text: qsTr("Find receivers…")
                            Accessible.description: qsTr("Opens the public list of KiwiSDR receivers in the browser")
                            focusPolicy: Qt.NoFocus
                            onClicked: Engine.findKiwiReceivers()
                        }
                        Label {
                            objectName: "kiwiStatus"
                            text: Engine.kiwiStatus
                            visible: text.length > 0 && !Engine.rxAntenna.startsWith("FLEX:")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    // Roadmap 413 (d) (Ian Gilchrist VK1HF): another FLEX of
                    // the operator's as a slice's receive antenna.
                    Heading { text: qsTr("Other FLEX radios"); objectName: "flexHeading" }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Another FLEX of yours can be a slice's receive antenna: tap the slice's RX antenna and choose FLEX: and the radio's name. It follows the slice's frequency, mode and filter. This radio still transmits, and the other one is silent while it does.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: Engine.flexReceivers
                        delegate: RowLayout {
                            id: flexRow
                            required property var modelData
                            required property int index
                            readonly property bool active: Engine.kiwiActive === modelData.name && Engine.rxAntenna.startsWith("FLEX:")
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            Label {
                                text: flexRow.modelData.name
                                color: flexRow.active ? Theme.accent : Theme.text
                                font.bold: true
                                font.pixelSize: Theme.px(15)
                                elide: Text.ElideRight
                                Layout.maximumWidth: flexRow.width * 0.4
                            }
                            Label {
                                objectName: "flexState" + flexRow.index
                                text: (flexRow.modelData.address.startsWith("smartlink:") ? qsTr("SmartLink") : flexRow.modelData.address)
                                      + (flexRow.active ? " · " + Engine.kiwiStatus : "")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(14)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            AppButton {
                                objectName: "flexRemove" + flexRow.index
                                text: qsTr("Remove")
                                Accessible.name: qsTr("Remove %1").arg(flexRow.modelData.name)
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.removeFlexReceiver(flexRow.index)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        AppButton {
                            id: flexAdd
                            objectName: "flexAdd"
                            text: qsTr("Add a radio…")
                            focusPolicy: Qt.NoFocus
                            property var found: []
                            property bool none: false
                            onClicked: {
                                found = Engine.flexCandidates()
                                none = found.length === 0
                                if (!none) flexChooser.open()
                            }
                            ChooserPopup {
                                id: flexChooser
                                objectName: "flexChooser"
                                title: qsTr("Add a radio")
                                options: flexAdd.found.map((r) => r.name)
                                y: -height - 4
                                onPicked: (name) => {
                                    const r = flexAdd.found.find((x) => x.name === name)
                                    if (r) Engine.addFlexReceiver(r.name, r.address)
                                }
                            }
                        }
                        Label {
                            visible: flexAdd.none
                            text: qsTr("No other radio is known here yet: add it first on the start page.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                // ---- Network ----
                ColumnLayout {
                    id: network
                    spacing: Theme.spacing / 2
                    // Held −/+ count from the value at the press (the radio
                    // read-back lags behind the repeats).
                    property int acc: 1450
                    function step(n, dir) {
                        if (n === 0) acc = setup.d.networkMtu || 1450
                        acc = Math.max(576, Math.min(9000, acc + dir * (n < 10 ? 10 : 50)))
                        setup.set("networkMtu", acc)
                    }
                    // The radio's address as it reports it, and how it gets
                    // one: DHCP, or a static address written to it (asked
                    // first: the radio may move to another address).
                    Heading { text: qsTr("The radio's address") }
                    Info { label: qsTr("IP address"); value: setup.d.radioIp || setup.d.ip || "" }
                    Info { label: qsTr("Netmask"); value: setup.d.netmask || "" }
                    Info { label: qsTr("Gateway"); value: setup.d.gateway || "" }
                    Info { label: qsTr("MAC"); value: setup.d.mac || "" }
                    Info { visible: (setup.d.networkName || "").length > 0; label: qsTr("Network"); value: setup.d.networkName || "" }
                    ColumnLayout {
                        id: ipConfig
                        visible: !!setup.d.netConfigKnown
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        property bool editStatic: false
                        readonly property bool showStatic: editStatic || !!setup.d.hasStaticIp
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("Address by"); color: Theme.text; font.pixelSize: Theme.px(15); Layout.fillWidth: true }
                            AppButton {
                                objectName: "setupDhcp"
                                text: qsTr("DHCP")
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Address by")).arg(text)
                                checked: !setup.d.hasStaticIp && !ipConfig.editStatic
                                focusPolicy: Qt.NoFocus
                                Layout.preferredWidth: Theme.buttonWidth * 1.4
                                onClicked: {
                                    ipConfig.editStatic = false
                                    if (setup.d.hasStaticIp)
                                        setup.setRisky(qsTr("Let the radio take its address by DHCP?"),
                                                       qsTr("The radio restarts with the new setting (every station loses it for about a minute) and may get a new address: connect again there."),
                                                       () => setup.set("staticIp", {}), qsTr("Use DHCP"))
                                }
                            }
                            AppButton {
                                objectName: "setupStatic"
                                text: qsTr("Static")
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Address by")).arg(text)
                                checked: ipConfig.showStatic
                                focusPolicy: Qt.NoFocus
                                Layout.preferredWidth: Theme.buttonWidth * 1.4
                                onClicked: ipConfig.editStatic = true
                            }
                        }
                        GridLayout {
                            visible: ipConfig.showStatic
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: Theme.spacing
                            Label { text: qsTr("IP address"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                            AppTextField {
                                id: staticIpField
                                objectName: "setupStaticIp"
                                Accessible.name: qsTr("Static IP address")
                                Layout.fillWidth: true
                                // Sized to what it holds, about 15 characters (roadmap 158)
                                Layout.maximumWidth: Math.ceil(15 * font.pixelSize * 0.62) + leftPadding + rightPadding
                                font.pixelSize: Theme.px(17)
                                placeholderText: setup.d.staticIp || "192.168.1.60"
                                inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                            }
                            Label { text: qsTr("Netmask"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                            AppTextField {
                                id: staticMaskField
                                Accessible.name: qsTr("Static netmask")
                                Layout.fillWidth: true
                                // Sized to what it holds, about 15 characters (roadmap 158)
                                Layout.maximumWidth: Math.ceil(15 * font.pixelSize * 0.62) + leftPadding + rightPadding
                                font.pixelSize: Theme.px(17)
                                placeholderText: setup.d.staticNetmask || "255.255.255.0"
                                inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                            }
                            Label { text: qsTr("Gateway"); color: Theme.textDim; font.pixelSize: Theme.px(15) }
                            AppTextField {
                                id: staticGwField
                                Accessible.name: qsTr("Static gateway")
                                Layout.fillWidth: true
                                // Sized to what it holds, about 15 characters (roadmap 158)
                                Layout.maximumWidth: Math.ceil(15 * font.pixelSize * 0.62) + leftPadding + rightPadding
                                font.pixelSize: Theme.px(17)
                                placeholderText: setup.d.staticGateway || "192.168.1.1"
                                inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                            }
                        }
                        AppButton {
                            objectName: "setupStaticApply"
                            visible: ipConfig.showStatic
                            readonly property string ip: staticIpField.text.trim() || setup.d.staticIp || ""
                            readonly property string mask: staticMaskField.text.trim() || setup.d.staticNetmask || ""
                            readonly property string gw: staticGwField.text.trim() || setup.d.staticGateway || ""
                            readonly property bool valid: /^\d{1,3}(\.\d{1,3}){3}$/.test(ip) && /^\d{1,3}(\.\d{1,3}){3}$/.test(mask)
                                                         && /^\d{1,3}(\.\d{1,3}){3}$/.test(gw)
                            // Something to write: DHCP now, or a field changed.
                            readonly property bool changed: !setup.d.hasStaticIp || ip !== (setup.d.staticIp || "")
                                                           || mask !== (setup.d.staticNetmask || "") || gw !== (setup.d.staticGateway || "")
                            text: qsTr("Apply the static address…")
                            enabled: valid && changed
                            leftPadding: 16
                            rightPadding: 16
                            focusPolicy: Qt.NoFocus
                            onClicked: setup.setRisky(qsTr("Give the radio %1?").arg(ip),
                                                      qsTr("Netmask %1, gateway %2. The radio restarts at that address (every station loses it for about a minute): connect again there. A wrong address can leave the radio out of reach until it is set back at the radio.").arg(mask).arg(gw),
                                                      () => setup.set("staticIp", { ip: ip, netmask: mask, gateway: gw }), qsTr("Apply"))
                        }
                    }
                    // Whether only stations on private addresses may connect
                    // (the radio's own guard), as the radio reports it.
                    Info {
                        objectName: "setupPrivateIp"
                        visible: !!setup.d.privateIpKnown
                        label: qsTr("Private addresses only")
                        value: setup.d.enforcePrivateIp ? qsTr("On") : qsTr("Off")
                    }
                    Heading { text: qsTr("Network MTU") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Largest packet the radio sends this app (VITA-49 over UDP). 1450 suits most networks and VPNs; lower it if the waterfall or audio break up over a tunnel. Over Tailscale at most 1200 is used.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        RepeatButton {
                            text: "−"
                            Accessible.name: qsTr("Network MTU, one step down")
                            Accessible.description: qsTr("now %1 bytes").arg(setup.d.networkMtu || 1450)
                            Layout.preferredWidth: 56
                            onStepped: (n) => network.step(n, -1)
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: (setup.d.networkMtu || 1450) + " " + qsTr("bytes")
                            color: Theme.text
                            font.pixelSize: Theme.px(20)
                            font.bold: true
                        }
                        RepeatButton {
                            text: "+"
                            Accessible.name: qsTr("Network MTU, one step up")
                            Accessible.description: qsTr("now %1 bytes").arg(setup.d.networkMtu || 1450)
                            Layout.preferredWidth: 56
                            onStepped: (n) => network.step(n, 1)
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [1500, 1450, 1400, 1300, 1200, 1000]
                            delegate: AppButton {
                                required property int modelData
                                text: modelData + (modelData === 1450 ? " (" + qsTr("default") + ")" : "")
                                // "Network MTU: 1450 bytes (default)".
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Network MTU"))
                                                 .arg(modelData + " " + qsTr("bytes") + (modelData === 1450 ? " (" + qsTr("default") + ")" : ""))
                                checked: setup.d.networkMtu === modelData
                                leftPadding: 12
                                rightPadding: 12
                                focusPolicy: Qt.NoFocus
                                onClicked: setup.set("networkMtu", modelData)
                            }
                        }
                    }
                }

                // ---- XVTR: the radio's transverters, as the desktop's tab ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Transverters: each adds a band with its name to the band buttons. RF is the band's frequency, IF the radio's (LO = RF − IF); the LO error corrects the converter's offset; max power is the drive to the transverter at its IF.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: setup.xvtrs
                        delegate: ColumnLayout {
                            id: xv
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 2
                            function put(key, value) { Engine.setTransverter(xv.modelData.index, key, value); refreshSoon.restart() }
                            RowLayout {
                                Layout.fillWidth: true
                                Heading {
                                    text: (xv.modelData.name || qsTr("XVTR %1").arg(xv.modelData.index))
                                          + "  ·  " + (xv.modelData.valid ? qsTr("valid") : qsTr("not valid yet"))
                                    Layout.fillWidth: true
                                }
                                AppButton {
                                    text: qsTr("Remove")
                                    focusPolicy: Qt.NoFocus
                                    onClicked: { Engine.removeTransverter(xv.modelData.index); refreshSoon.restart() }
                                }
                            }
                            TextSetting {
                                label: qsTr("Name  (%1)").arg(xv.modelData.name || "–")
                                current: xv.modelData.name || ""
                                hint: qsTr("e.g. 2m")
                                upper: false
                                onSaved: (t) => xv.put("name", t)
                            }
                            TextSetting {
                                kind: "number"
                                label: qsTr("RF frequency, MHz  (%1)").arg(Number(xv.modelData.rfMhz).toFixed(3))
                                current: Number(xv.modelData.rfMhz).toFixed(3)
                                hint: "144.000"
                                onSaved: (t) => xv.put("rf_freq", t)
                            }
                            TextSetting {
                                kind: "number"
                                label: qsTr("IF frequency, MHz  (%1; LO %2)").arg(Number(xv.modelData.ifMhz).toFixed(3)).arg(Number(xv.modelData.loMhz).toFixed(3))
                                current: Number(xv.modelData.ifMhz).toFixed(3)
                                hint: "28.000"
                                onSaved: (t) => xv.put("if_freq", t)
                            }
                            TextSetting {
                                kind: "number"
                                label: qsTr("LO error, MHz  (%1)").arg(Number(xv.modelData.loErrorMhz).toFixed(6))
                                current: Number(xv.modelData.loErrorMhz).toFixed(6)
                                hint: "0.000000"
                                onSaved: (t) => xv.put("lo_error", t)
                            }
                            TextSetting {
                                kind: "number"
                                label: qsTr("RX gain, dB  (%1)").arg(Number(xv.modelData.rxGain).toFixed(1))
                                current: Number(xv.modelData.rxGain).toFixed(1)
                                hint: "0.0"
                                onSaved: (t) => xv.put("rx_gain", t)
                            }
                            TextSetting {
                                kind: "number"
                                label: qsTr("Max power, dBm  (%1; %2 to %3)").arg(Number(xv.modelData.maxPowerDbm).toFixed(1))
                                       .arg(Number(xv.modelData.maxPowerMin).toFixed(0)).arg(Number(xv.modelData.maxPowerMax).toFixed(0))
                                current: Number(xv.modelData.maxPowerDbm).toFixed(1)
                                hint: "0.0"
                                onSaved: (t) => xv.put("max_power", t)
                            }
                            OnOff {
                                label: qsTr("Receive only")
                                on: xv.modelData.rxOnly === true
                                onToggled: (v) => xv.put("rx_only", v)
                            }
                        }
                    }
                    Label {
                        visible: setup.xvtrs.length === 0
                        Layout.fillWidth: true
                        text: qsTr("No transverters on this radio.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(15)
                    }
                    AppButton {
                        objectName: "addTransverter"
                        text: qsTr("Add transverter")
                        focusPolicy: Qt.NoFocus
                        Layout.fillWidth: true
                        onClicked: { Engine.addTransverter(); refreshSoon.restart() }
                    }
                }

                // ---- Amp: by manufacturer (the user, 2026-11-05): choose the
                // maker, which shows only its devices; a maker in use always
                // shows, and first. RF-KIT's RF2K-S over its REST API, read only
                // unless Control is on (MobileEngineAmp.cpp); Elecraft's KPA1500
                // over its UDP server, read only (MobileEngineKpa.cpp); 4O3A's PGXL, TGXL
                // (found by the radio, read through it and directly) and
                // Antenna Genius (MobileEngine4o3a.cpp); kept on this device ----
                ColumnLayout {
                    id: ampTab
                    // Roadmap 313: the devices' maps only while this tab shows
                    // (each follows its device's readings).
                    readonly property bool tabShown: setup.opened && setup.section === 7
                    readonly property var ampD: tabShown ? Engine.amp : ({})
                    readonly property var kpaD: tabShown ? Engine.kpa : ({})
                    readonly property var kpa500D: tabShown ? Engine.kpa500 : ({})
                    readonly property var kat500D: tabShown ? Engine.kat500 : ({})
                    readonly property var luxD: tabShown ? Engine.lux : ({})
                    spacing: Theme.spacing / 2
                    // Roadmap 313: the devices' bools, not their maps.
                    readonly property var inUse: ({
                        "4o3a": Engine.hasPgxl || Engine.hasTgxl || Engine.agAddressSet,
                        "elecraft": Engine.hasKpa || Engine.hasKpa500 || Engine.hasKat500,
                        "rfkit": Engine.hasAmp,
                        "km3km": Engine.hasLux
                    })
                    function shown(maker) { return ampTab.inUse[maker] || Engine.ampMakersShown.indexOf(maker) >= 0 }
                    // In use first, then the order of the row.
                    function rank(maker) {
                        const order = ["4o3a", "elecraft", "rfkit", "km3km"]
                        const sorted = order.filter(m => ampTab.inUse[m]).concat(order.filter(m => !ampTab.inUse[m]))
                        return sorted.indexOf(maker)
                    }
                    // Roadmap 425 (Kari Gustafsson SM0HRP's question in FlexRadio
                    // Enthusiasts: club members burning 2 kW into the antennas):
                    // a club station's drive limit, locked by an admin PIN
                    // (MobileEngineDriveLimit.cpp).
                    readonly property var dl: tabShown ? Engine.driveLimit : ({})
                    Heading { text: qsTr("Drive limit (club station)") }
                    OnOff {
                        objectName: "driveLimit"
                        label: qsTr("Drive limit")
                        on: ampTab.dl.on === true
                        enabled: ampTab.dl.unlocked === true
                        onToggled: (v) => Engine.setDriveLimitOn(v)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Label {
                            objectName: "driveLimitState"
                            Layout.fillWidth: true
                            text: ampTab.dl.hasPin !== true ? qsTr("No admin PIN yet")
                                  : ampTab.dl.unlocked === true ? qsTr("Unlocked") : "🔒 " + qsTr("Locked")
                            color: ampTab.dl.unlocked === true ? Theme.good : Theme.warning
                            font.pixelSize: Theme.px(14)
                            wrapMode: Text.Wrap
                        }
                        AppButton {
                            objectName: "driveLimitUnlock"
                            visible: ampTab.dl.hasPin === true && ampTab.dl.unlocked !== true
                            text: qsTr("Unlock…")
                            focusPolicy: Qt.NoFocus
                            onClicked: pinDialog.ask("unlock")
                        }
                        AppButton {
                            objectName: "driveLimitSetPin"
                            visible: ampTab.dl.hasPin !== true || ampTab.dl.unlocked === true
                            text: ampTab.dl.hasPin === true ? qsTr("Change PIN…") : qsTr("Set PIN…")
                            focusPolicy: Qt.NoFocus
                            onClicked: pinDialog.ask("set")
                        }
                        AppButton {
                            objectName: "driveLimitLock"
                            visible: ampTab.dl.hasPin === true && ampTab.dl.unlocked === true
                            text: qsTr("Lock")
                            focusPolicy: Qt.NoFocus
                            onClicked: Engine.driveLimitLock()
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("On, with the amplifier in Operate: this device and every client on the radio are held to the band's watts (the radio's Max power), and above it the amplifier goes to Standby with the reason. Changes need the admin PIN.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        objectName: "driveLimitActive"
                        Layout.fillWidth: true
                        visible: ampTab.dl.active === true
                        text: qsTr("Holding %1 at %2 W (the radio's Max power).").arg(ampTab.dl.band || "").arg(ampTab.dl.limitW || 0)
                        color: Theme.good
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        objectName: "driveLimitNote"
                        Layout.fillWidth: true
                        visible: (ampTab.dl.note || "").length > 0
                        text: ampTab.dl.note || ""
                        color: Theme.warning
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Theme.phoneLayout ? 4 : 6
                        columnSpacing: 4
                        rowSpacing: 4
                        Repeater {
                            model: (ampTab.dl.bands || []).concat(["digi"])
                            delegate: AppButton {
                                required property string modelData
                                objectName: "driveLimit_" + modelData
                                readonly property string name: modelData === "digi" ? qsTr("FT8 / RTTY") : modelData
                                text: qsTr("%1  %2 W").arg(name).arg((ampTab.dl.limits || {})[modelData] || 0)
                                Accessible.name: qsTr("Drive limit %1: %2 W").arg(name).arg((ampTab.dl.limits || {})[modelData] || 0)
                                enabled: ampTab.dl.unlocked === true
                                focusPolicy: Qt.NoFocus
                                // Even columns; the longest name shrinks to fit.
                                fitText: true
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: Theme.touchTarget
                                onClicked: wattsDialog.ask(modelData, name, (ampTab.dl.limits || {})[modelData] || 0, ampTab.dl.maxW || 100)
                            }
                        }
                    }
                    // Roadmap 397 (Larry Averbeck W9FLA): Standby at Disconnect.
                    OnOff {
                        objectName: "standbyOnDisconnect"
                        label: qsTr("Standby at Disconnect")
                        on: Engine.standbyOnDisconnect
                        onToggled: (v) => Engine.standbyOnDisconnect = v
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("On: Disconnect sets the amplifier and the tuner to Standby (Power Genius XL, Tuner Genius XL, KPA1500, KPA500, RF2K-S), with their Control on. Closing the app without Disconnect may not reach them.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Heading { text: qsTr("Rotator") }
                    RotatorSetup { Layout.fillWidth: true; textSetting: Component { TextSetting {} } }
                    Heading { text: qsTr("Manufacturer") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            // Roadmap 480: KM3KM only where there are serial ports (desktop).
                            model: [{ id: "4o3a", name: "4O3A" }, { id: "elecraft", name: "Elecraft" }, { id: "rfkit", name: "RF-KIT" }]
                                   .concat(Engine.serialSupported ? [{ id: "km3km", name: "KM3KM" }] : [])
                            delegate: AppButton {
                                required property var modelData
                                objectName: "ampMaker_" + modelData.id
                                text: ampTab.inUse[modelData.id] ? qsTr("%1 · in use").arg(modelData.name) : modelData.name
                                Accessible.name: qsTr("%1: %2").arg(qsTr("Manufacturer")).arg(text)
                                checked: ampTab.shown(modelData.id)
                                leftPadding: 12
                                rightPadding: 12
                                focusPolicy: Qt.NoFocus
                                // A maker in use stays shown (its devices are set up).
                                onClicked: if (!ampTab.inUse[modelData.id]) Engine.toggleAmpMaker(modelData.id)
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: (ampTab.shown("4o3a") || ampTab.shown("elecraft") || ampTab.shown("rfkit") || ampTab.shown("km3km")
                              ? qsTr("4O3A: Power Genius XL, Tuner Genius XL, Antenna Genius. Elecraft: KPA1500, KPA500, KAT500. RF-KIT: RF2K-S. More makers to come (SPE).")
                              : qsTr("Choose your amplifier's, tuner's or antenna switch's maker to set it up. 4O3A: Power Genius XL, Tuner Genius XL, Antenna Genius. Elecraft: KPA1500, KPA500, KAT500. RF-KIT: RF2K-S. More makers to come (SPE)."))
                              + (Engine.serialSupported ? " " + qsTr("KM3KM: Mercury LUX on this computer's USB (experimental).") : "")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    GridLayout {
                        columns: 1
                        rowSpacing: Theme.spacing / 2
                        Layout.fillWidth: true
                        ColumnLayout {
                            objectName: "ampMakerElecraft"
                            visible: ampTab.shown("elecraft")
                            Layout.row: ampTab.rank("elecraft")
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            DeviceHeading { text: qsTr("Elecraft KPA1500") }
                            TextSetting {
                                kind: "address"
                                objectName: "kpaAddress"
                                label: qsTr("Address  (%1)").arg(ampTab.kpaD.address || qsTr("not set"))
                                current: ampTab.kpaD.address || ""
                                hint: qsTr("e.g. 192.168.1.70:1500")
                                upper: false
                                onSaved: (t) => Engine.setKpaAddress(t)
                            }
                            OnOff {
                                visible: !!ampTab.kpaD.set
                                label: qsTr("Read the amplifier")
                                on: !!ampTab.kpaD.on
                                onToggled: (v) => Engine.setKpaOn(v)
                            }
                            OnOff {
                                objectName: "kpaControl"
                                visible: !!ampTab.kpaD.set
                                label: qsTr("Control the amplifier")
                                on: !!ampTab.kpaD.control
                                onToggled: (v) => Engine.setKpaControl(v)
                            }
                            Label {
                                objectName: "kpaSetupState"
                                visible: !!ampTab.kpaD.set
                                Layout.fillWidth: true
                                text: {
                                    const a = ampTab.kpaD
                                    if (!a.on) return qsTr("Off.")
                                    if (a.state === "connected")
                                        return qsTr("Connected: KPA1500%1.").arg(a.firmware ? qsTr(", firmware %1").arg(a.firmware) : "")
                                               + (!a.control ? ""
                                                  : a.link === "connected" ? " " + qsTr("Control link connected.")
                                                  : a.link === "failed" ? " " + qsTr("Control link not connected: %1 (the amplifier takes one TCP connection: Elecraft's KPA1500 Utility may hold it).").arg(a.linkError)
                                                  : " " + qsTr("Control link connecting…"))
                                    if (a.state === "failed") return qsTr("Not reached: %1.").arg(a.error)
                                    if (a.state === "connecting") return qsTr("Connecting…")
                                    return qsTr("Read while connected to a radio.")
                                }
                                color: ampTab.kpaD.state === "connected"
                                       ? (ampTab.kpaD.control && ampTab.kpaD.link === "failed" ? Theme.warning : Theme.good)
                                     : ampTab.kpaD.state === "failed" ? Theme.transmit : Theme.textDim
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.Wrap
                            }
                            AppButton {
                                visible: !!ampTab.kpaD.set
                                text: qsTr("Forget the amplifier")
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.setKpaAddress("")
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The amplifier's network address (its port 1500 unless you set another after a colon). This device reaches it directly, on the same network or over your VPN when away: not through the radio, and not over SmartLink. It is read over the amplifier's UDP server, so its one TCP connection stays free for Elecraft's own software. Once set, Controls gets an Amp tab with what the amplifier reports: forward and reflected power, SWR, drive, temperature, voltage, current, band, antenna, ATU, Operate / Standby and faults. Every meter can show the amplifier's readings too.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Control off: read only, nothing is sent that changes the amplifier. Control on: the Amp tab also gets Operate / Standby, the antenna (ANT1 / ANT2), the ATU (in line / bypass and Tune) and the fault clear, over the amplifier's one TCP connection (close Elecraft's KPA1500 Utility if it holds it). Each asks you first, none works while the radio transmits, and the tab shows only what the amplifier reads back.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }

                            // The KPA500 and KAT500: each a serial device, reached
                            // through a raw TCP serial bridge at the station (a
                            // Raspberry Pi Pico W or ser2net), one port each
                            // (MobileEngineElecraft.cpp).
                            DeviceHeading { text: qsTr("Elecraft KPA500") }
                            TextSetting {
                                kind: "address"
                                objectName: "kpa500Address"
                                label: qsTr("Address  (%1)").arg(ampTab.kpa500D.address || qsTr("not set"))
                                current: ampTab.kpa500D.address || ""
                                hint: qsTr("bridge:port, e.g. 192.168.1.194:2000")
                                upper: false
                                onSaved: (t) => Engine.setKpa500Address(t)
                            }
                            OnOff {
                                visible: !!ampTab.kpa500D.set
                                label: qsTr("Read the amplifier")
                                on: !!ampTab.kpa500D.on
                                onToggled: (v) => Engine.setKpa500On(v)
                            }
                            OnOff {
                                objectName: "kpa500Control"
                                visible: !!ampTab.kpa500D.set
                                label: qsTr("Control the amplifier")
                                on: !!ampTab.kpa500D.control
                                onToggled: (v) => Engine.setKpa500Control(v)
                            }
                            Label {
                                objectName: "kpa500SetupState"
                                visible: !!ampTab.kpa500D.set
                                Layout.fillWidth: true
                                text: {
                                    const a = ampTab.kpa500D
                                    if (!a.on) return qsTr("Off.")
                                    if (a.state === "connected")
                                        return qsTr("Connected: KPA500%1.").arg(a.firmware ? qsTr(", firmware %1").arg(a.firmware) : "")
                                    if (a.state === "failed") return qsTr("Not reached: %1.").arg(a.error)
                                    if (a.state === "connecting") return a.error ? qsTr("Connecting: %1.").arg(a.error) : qsTr("Connecting…")
                                    return qsTr("Read while connected to a radio.")
                                }
                                color: ampTab.kpa500D.state === "connected" ? Theme.good
                                     : ampTab.kpa500D.state === "failed" ? Theme.transmit : Theme.textDim
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.Wrap
                            }
                            AppButton {
                                visible: !!ampTab.kpa500D.set
                                text: qsTr("Forget the amplifier")
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.setKpa500Address("")
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The KPA500's serial port on the network: the address and port of a raw TCP serial bridge at the station (a Raspberry Pi Pico W or ser2net, 4800 baud to the amplifier). This device reaches it directly, on the same network or over your VPN when away, not over SmartLink; the bridge takes one program at a time, so AetherSDR on a PC and this app take turns. Once set, Controls gets the amplifier on the Amp tab: power, SWR, temperature, voltage, current, band, Operate / Standby and faults; every meter can show its readings.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            Label {
                                visible: !!ampTab.kpa500D.set
                                Layout.fillWidth: true
                                text: qsTr("Control off: read only, nothing is sent that changes the amplifier. Control on: Operate / Standby, the fault clear and the fan minimum on the Amp tab, and the amplifier's band following the radio's TX frequency (a Flex gives it no band data), never while transmitting. Each asks you first (the fan minimum goes at a tap), and the tab shows only what the amplifier reads back.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }

                            DeviceHeading { text: qsTr("Elecraft KAT500") }
                            TextSetting {
                                kind: "address"
                                objectName: "kat500Address"
                                label: qsTr("Address  (%1)").arg(ampTab.kat500D.address || qsTr("not set"))
                                current: ampTab.kat500D.address || ""
                                hint: qsTr("bridge:port, e.g. 192.168.1.194:2001")
                                upper: false
                                onSaved: (t) => Engine.setKat500Address(t)
                            }
                            OnOff {
                                visible: !!ampTab.kat500D.set
                                label: qsTr("Read the tuner")
                                on: !!ampTab.kat500D.on
                                onToggled: (v) => Engine.setKat500On(v)
                            }
                            OnOff {
                                objectName: "kat500Control"
                                visible: !!ampTab.kat500D.set
                                label: qsTr("Control the tuner")
                                on: !!ampTab.kat500D.control
                                onToggled: (v) => Engine.setKat500Control(v)
                            }
                            Label {
                                objectName: "kat500SetupState"
                                visible: !!ampTab.kat500D.set
                                Layout.fillWidth: true
                                text: {
                                    const a = ampTab.kat500D
                                    if (!a.on) return qsTr("Off.")
                                    if (a.state === "connected")
                                        return qsTr("Connected: KAT500%1.").arg(a.firmware ? qsTr(", firmware %1").arg(a.firmware) : "")
                                    if (a.state === "failed") return qsTr("Not reached: %1.").arg(a.error)
                                    if (a.state === "connecting") return a.error ? qsTr("Connecting: %1.").arg(a.error) : qsTr("Connecting…")
                                    return qsTr("Read while connected to a radio.")
                                }
                                color: ampTab.kat500D.state === "connected" ? Theme.good
                                     : ampTab.kat500D.state === "failed" ? Theme.transmit : Theme.textDim
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.Wrap
                            }
                            AppButton {
                                visible: !!ampTab.kat500D.set
                                text: qsTr("Forget the tuner")
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.setKat500Address("")
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The KAT500's serial port on the network, as the KPA500's: its bridge's address and port. Once set, the Amp tab shows the tuner: its mode, antenna, network in line or bypassed, SWR, band and frequency; every meter can show its SWR.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            Label {
                                visible: !!ampTab.kat500D.set
                                Layout.fillWidth: true
                                text: qsTr("Control off: read only. Control on: the mode (Auto / Manual / Bypass), the antenna (1-3), the network's bypass, the fault clear and Tune: the KPA500 to STANDBY, the radio's own ATU bypassed, the tuner set to the TX frequency, and the radio's TUNE carrier at the TX tab's Tune power (10-100 W, 20 W or more is best) until the tuner is done. Each asks you first, none works while the radio transmits.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                        }
                        // Roadmap 480 (Dan Weite; Rick N0VT's capture): a KM3KM
                        // Mercury LUX on this computer's USB serial port.
                        ColumnLayout {
                            objectName: "ampMakerKm3km"
                            visible: Engine.serialSupported && ampTab.shown("km3km")
                            Layout.row: ampTab.rank("km3km")
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            DeviceHeading { text: qsTr("KM3KM Mercury LUX (experimental)") }
                            TextSetting {
                                kind: "address"
                                objectName: "luxPort"
                                label: qsTr("Serial port  (%1)").arg(ampTab.luxD.port || qsTr("not set"))
                                current: ampTab.luxD.port || ""
                                hint: Qt.platform.os === "windows" ? qsTr("e.g. COM11") : qsTr("e.g. /dev/ttyUSB0")
                                upper: false
                                onSaved: (t) => Engine.setLuxPort(t)
                            }
                            // The serial ports found now: a tap takes one.
                            Flow {
                                Layout.fillWidth: true
                                spacing: 4
                                Repeater {
                                    model: ampTab.tabShown ? Engine.luxPorts : []
                                    delegate: AppButton {
                                        required property string modelData
                                        text: modelData
                                        checked: ampTab.luxD.port === modelData
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.setLuxPort(modelData)
                                    }
                                }
                                AppButton {
                                    text: qsTr("Look again")
                                    focusPolicy: Qt.NoFocus
                                    onClicked: Engine.refreshLuxPorts()
                                }
                            }
                            OnOff {
                                visible: !!ampTab.luxD.set
                                label: qsTr("Read the amplifier")
                                on: !!ampTab.luxD.on
                                onToggled: (v) => Engine.setLuxOn(v)
                            }
                            OnOff {
                                objectName: "luxControl"
                                visible: !!ampTab.luxD.set
                                label: qsTr("Control the amplifier")
                                on: !!ampTab.luxD.control
                                onToggled: (v) => Engine.setLuxControl(v)
                            }
                            Label {
                                objectName: "luxSetupState"
                                visible: !!ampTab.luxD.set
                                Layout.fillWidth: true
                                text: {
                                    const a = ampTab.luxD
                                    if (!a.on) return qsTr("Off.")
                                    if (a.state === "connected") return qsTr("Connected: %1 on %2.").arg(a.device).arg(a.port)
                                    if (a.state === "failed") return qsTr("Not reached: %1").arg(a.error)
                                    if (a.state === "connecting") return qsTr("Opened %1, waiting for the amplifier…").arg(a.port)
                                    return qsTr("Read while connected to a radio.")
                                }
                                color: ampTab.luxD.state === "connected" ? Theme.good
                                     : ampTab.luxD.state === "failed" ? Theme.transmit : Theme.textDim
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.Wrap
                            }
                            AppButton {
                                visible: !!ampTab.luxD.set
                                text: qsTr("Forget the amplifier")
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.setLuxPort("")
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The Mercury LUX's USB serial port on this computer (115200 baud). KM3KM publishes no protocol: this follows a capture of KM3KM's own Mercury LUX PC with an amplifier (thanks Rick N0VT), so it is experimental; close KM3KM's program first, as one port has one user. Once set, Controls gets an Amp tab with forward and reflected power, SWR, current, voltage, temperature, band segment and antenna, and the meters can show them. Control on: Operate / Standby and antennas 1-3, each asked first, none while the radio transmits.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                        }
                        ColumnLayout {
                            objectName: "ampMakerRfkit"
                            visible: ampTab.shown("rfkit")
                            Layout.row: ampTab.rank("rfkit")
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            DeviceHeading { text: qsTr("RF-KIT RF2K-S") }
                            TextSetting {
                                kind: "address"
                                objectName: "ampAddress"
                                label: qsTr("Address  (%1)").arg(ampTab.ampD.address || qsTr("not set"))
                                current: ampTab.ampD.address || ""
                                hint: qsTr("e.g. 192.168.1.60:8080")
                                upper: false
                                onSaved: (t) => Engine.setAmpAddress(t)
                            }
                            OnOff {
                                visible: !!ampTab.ampD.set
                                label: qsTr("Read the amplifier")
                                on: !!ampTab.ampD.on
                                onToggled: (v) => Engine.setAmpOn(v)
                            }
                            OnOff {
                                objectName: "ampControl"
                                visible: !!ampTab.ampD.set
                                label: qsTr("Control the amplifier")
                                on: !!ampTab.ampD.control
                                onToggled: (v) => Engine.setAmpControl(v)
                            }
                            Label {
                                objectName: "ampSetupState"
                                visible: !!ampTab.ampD.set
                                Layout.fillWidth: true
                                text: {
                                    const a = ampTab.ampD
                                    if (!a.on) return qsTr("Off.")
                                    if (a.state === "connected")
                                        return qsTr("Connected: %1%2.").arg(a.device || "RF-KIT").arg(a.name ? " " + a.name : "")
                                    if (a.state === "failed") return qsTr("Not reached: %1.").arg(a.error)
                                    if (a.state === "connecting") return qsTr("Connecting…")
                                    return qsTr("Read while connected to a radio.")
                                }
                                color: ampTab.ampD.state === "connected" ? Theme.good
                                     : ampTab.ampD.state === "failed" ? Theme.transmit : Theme.textDim
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.Wrap
                            }
                            AppButton {
                                visible: !!ampTab.ampD.set
                                text: qsTr("Forget the amplifier")
                                focusPolicy: Qt.NoFocus
                                onClicked: Engine.setAmpAddress("")
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The address of the amplifier's network port (8080 unless you set another after a colon). This device reaches it directly, on the same network or over your VPN when away: not through the radio, and not over SmartLink. Once set, Controls gets an Amp tab with what the amplifier reports: forward and reflected power, SWR, temperature, voltage, current, band, tuner and antenna. Every meter can show the amplifier's readings too.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Control off: read only, nothing is sent that changes the amplifier. Control on: the Amp tab also gets Operate / Standby, the internal antennas and the error reset. Each asks you first, none works while the radio transmits, and the tab shows only what the amplifier reads back.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                        }
                        ColumnLayout {
                            objectName: "ampMaker4o3a"
                            visible: ampTab.shown("4o3a")
                            Layout.row: ampTab.rank("4o3a")
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            // 4O3A's amplifier and tuner: found by the radio, read
                            // through it and directly (MobileEngine4o3a.cpp).
                            // A fixed model, the live state read in the delegate: with the
                            // state maps in the model every telemetry frame (4 Hz, 60 Hz
                            // keyed) rebuilt both rows, so a tap on On landed on a button
                            // already replaced and the address field lost its typing (Ben
                            // Morris, build 152: On took continuous tapping).
                            Repeater {
                                model: [{ id: "pgxl", name: qsTr("4O3A Power Genius XL"), port: 9008 },
                                        { id: "tgxl", name: qsTr("4O3A Tuner Genius XL"), port: 9010 }]
                                delegate: ColumnLayout {
                                    required property var modelData
                                    // Roadmap 313: read only while the Amp tab shows.
                                    readonly property var d: !(setup.opened && setup.section === 7) ? ({})
                                                             : modelData.id === "pgxl" ? Engine.pgxl : Engine.tgxl
                                    Layout.fillWidth: true
                                    spacing: Theme.spacing / 2
                                    DeviceHeading { text: modelData.name }
                                    Label {
                                        objectName: modelData.id + "SetupState"
                                        Layout.fillWidth: true
                                        text: !d.present ? qsTr("Not found: the radio reports none, and no address is set.")
                                            : d.direct ? (d.radio ? qsTr("Found by the radio, and read directly at %1.").arg(d.ip)
                                                                  : qsTr("Read directly at %1 (the radio does not report it).").arg(d.ip))
                                            // Which code, where it is set and why it is asked: "its
                                            // remote code" alone left testers guessing (build 152).
                                            : d.authBlocked && /rejected|Invalid/.test(d.linkError || "")
                                                ? qsTr("%1 did not accept that remote code. Enter the Authorization code set in the device's own utility (its Network settings) under Remote code below, then Save.").arg(d.ip)
                                            : d.authBlocked ? qsTr("%1 asks for a remote code: this device reaches it from outside its own network (a VPN or the internet). Enter the Authorization code set in the device's own utility (its Network settings) under Remote code below, then Save. Until then it works through the radio only.").arg(d.ip)
                                            : !d.ip ? qsTr("Through the radio only: it reports no address for it. Enter the device's own address below to read it directly too.")
                                            : d.connecting ? qsTr("Connecting to %1…").arg(d.ip)
                                            : d.linkError ? qsTr("Through the radio only: %1 not reached directly (%2). Standby / Operate, power and SWR work through the radio (over SmartLink too); the supply, temperatures, fan and relays need the station's network or a VPN.").arg(d.ip || "–").arg(d.linkError)
                                            : qsTr("Through the radio.")
                                        color: d.direct ? Theme.good : d.authBlocked ? Theme.transmit : Theme.textDim
                                        font.pixelSize: Theme.px(13)
                                        wrapMode: Text.Wrap
                                    }
                                    OnOff {
                                        objectName: modelData.id + "Control"
                                        label: modelData.id === "pgxl" ? qsTr("Control the amplifier") : qsTr("Control the tuner")
                                        on: !!d.control
                                        onToggled: (v) => Engine.setGeniusSetting(modelData.id, "control", v)
                                    }
                                    // Where the buttons are (Ben Morris, build 152: Control on, but
                                    // where does it go from Standby to Operate?).
                                    Label {
                                        visible: !!d.control && !!d.present
                                        Layout.fillWidth: true
                                        text: modelData.id === "pgxl"
                                              ? qsTr("Standby / Operate and the fan: Controls › Amp.")
                                              : qsTr("Standby / Bypass / Operate, Tune, the relays and the antenna: Controls › Amp.")
                                        color: Theme.textDim
                                        font.pixelSize: Theme.px(13)
                                        wrapMode: Text.Wrap
                                    }
                                    TextSetting {
                                        kind: "address"
                                        objectName: modelData.id + "Address"
                                        // The device's own address: the radio only reports it.
                                        label: d.manualIp ? qsTr("Address  (your own: %1)").arg(d.manualIp)
                                             : d.radioIp ? qsTr("Address  (as the radio reports it)")
                                             : qsTr("Address  (the radio reports none)")
                                        current: d.manualIp || ""
                                        // The reported address shows in the empty field; with none
                                        // reported the device can only be reached at one entered here.
                                        hint: d.radioIp ? qsTr("%1, from the radio").arg(d.radioIp)
                                                        : qsTr("The device's own address, e.g. 192.168.1.50")
                                        upper: false
                                        onSaved: (t) => Engine.setGeniusSetting(modelData.id, "address", t)
                                    }
                                    AppButton {
                                        visible: (d.manualIp || "").length > 0
                                        // Back to the reported address, or with none reported just
                                        // the entry cleared (build 152 said "Use the radio's
                                        // address", which read as the radio's own IP).
                                        text: d.radioIp ? qsTr("Use the address the radio reports (%1)").arg(d.radioIp)
                                                        : qsTr("Clear the address")
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.setGeniusSetting(modelData.id, "address", "")
                                    }
                                    TextSetting {
                                        objectName: modelData.id + "AuthCode"
                                        visible: !!d.authBlocked
                                        label: qsTr("Remote code (the device's Authorization code)")
                                        current: ""
                                        hint: qsTr("The code set in the device's utility")
                                        upper: false
                                        onSaved: (t) => Engine.setGeniusSetting(modelData.id, "authCode", t)
                                    }
                                }
                            }
                            // 4O3A's Antenna Genius: the radio does not report it, so it
                            // is read only at an address set here (TCP 9007).
                            ColumnLayout {
                                readonly property var a: Engine.ag
                                Layout.fillWidth: true
                                spacing: Theme.spacing / 2
                                DeviceHeading { text: qsTr("4O3A Antenna Genius") }
                                Label {
                                    objectName: "agSetupState"
                                    Layout.fillWidth: true
                                    text: !parent.a.ip ? qsTr("Not set: enter its address to read it (the radio does not report an Antenna Genius).")
                                        : parent.a.direct ? qsTr("Read directly at %1%2.").arg(parent.a.ip).arg(parent.a.name ? " (" + parent.a.name + (parent.a.version ? ", v" + parent.a.version : "") + ")" : "")
                                        : parent.a.authBlocked ? qsTr("%1 asks for a remote code: this device reaches it from outside its own network (a VPN or the internet). Enter the Authorization code set in its utility under Remote code below, then Save.").arg(parent.a.ip)
                                        : parent.a.connecting ? qsTr("Connecting to %1…").arg(parent.a.ip)
                                        : parent.a.linkError ? qsTr("%1 not reached (%2): it needs the station's network or a VPN.").arg(parent.a.ip).arg(parent.a.linkError)
                                        : qsTr("At %1 while connected to a radio.").arg(parent.a.ip)
                                    color: parent.a.direct ? Theme.good : parent.a.authBlocked ? Theme.transmit : Theme.textDim
                                    font.pixelSize: Theme.px(13)
                                    wrapMode: Text.Wrap
                                }
                                OnOff {
                                    objectName: "agControl"
                                    label: qsTr("Control the antenna switch")
                                    on: !!parent.a.control
                                    onToggled: (v) => Engine.setGeniusSetting("ag", "control", v)
                                }
                                TextSetting {
                                    kind: "address"
                                    objectName: "agAddress"
                                    label: qsTr("Address  (the device's own)")
                                    current: parent.a.manualIp || ""
                                    hint: qsTr("The Antenna Genius's own address, e.g. 192.168.1.60")
                                    upper: false
                                    onSaved: (t) => Engine.setGeniusSetting("ag", "address", t)
                                }
                                TextSetting {
                                    objectName: "agAuthCode"
                                    visible: !!parent.a.authBlocked
                                    label: qsTr("Remote code (the device's Authorization code)")
                                    current: ""
                                    hint: qsTr("The code set in the device's utility")
                                    upper: false
                                    onSaved: (t) => Engine.setGeniusSetting("ag", "authCode", t)
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Its two radio ports' band and RX / TX antennas show on Controls › Amp. Control on: an antenna is chosen there, asked first, never while that port or the radio transmits. OksaSDR sends nothing else to it: the Antenna Genius and a Tuner Genius keep their own antenna for each band.")
                                    color: Theme.textDim
                                    font.pixelSize: Theme.px(12)
                                    wrapMode: Text.WordWrap
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("A Power Genius XL or Tuner Genius XL connected to the radio shows on the Amp tab by itself: the radio relays its state, power and SWR and its Operate / Standby (over SmartLink too); this device also reads it directly at its address (ports 9008 and 9010; on the same network or your VPN) for its supply, temperatures, the tuner's relays and antenna switch. A remote code, when the device asks for one, is kept in this device's secure store once the device has accepted it. Control on: the Amp tab's buttons change the device, each asked first; the devices guard their own SWR, power and temperature, and the tuner's relays and antenna wait while the radio transmits.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }

                // ---- USB: serial cables in the radio's USB ports, as
                // SmartSDR's and the desktop's USB Cables (frequency or
                // band data for an amplifier, a tuner, an antenna switch) ----
                ColumnLayout {
                    spacing: Theme.spacing / 2
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("USB-serial (FTDI) cables in the radio's USB ports, as SmartSDR's USB Cables: they give an amplifier, a tuner or an antenna switch the frequency (CAT), the band (BCD, Bit) or a serial port (Passthrough). A cable shows here once plugged into the radio; its settings stay in the radio.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        objectName: "usbNone"
                        visible: setup.usbList.length === 0
                        Layout.fillWidth: true
                        text: qsTr("No USB cables: plug a USB-serial cable into one of the radio's USB ports.")
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        wrapMode: Text.Wrap
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        visible: setup.usbList.length > 1
                        columns: 2
                        columnSpacing: 4
                        rowSpacing: 4
                        Repeater {
                            model: setup.usbList
                            delegate: AppButton {
                                required property var modelData
                                required property int index
                                objectName: "usbCable" + index
                                text: modelData.label
                                Accessible.name: qsTr("%1: %2").arg(qsTr("USB cable")).arg(text)
                                checked: setup.usbSn === modelData.sn
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                onClicked: setup.usbSn = modelData.sn
                            }
                        }
                    }
                    ColumnLayout {
                        id: cableEditor
                        Layout.fillWidth: true
                        visible: setup.cable !== null
                        spacing: Theme.spacing / 2
                        readonly property var c: setup.cable || ({})
                        readonly property string family: c.type === "vbcd" || c.type === "bcd_vbcd" ? "bcd" : (c.type || "")
                        Info { label: qsTr("Serial number"); value: cableEditor.c.sn || "" }
                        Info { label: qsTr("State"); value: cableEditor.c.present ? qsTr("Plugged in") : qsTr("Not plugged in") }
                        TextSetting {
                            label: qsTr("Name  (%1)").arg(cableEditor.c.name || qsTr("none"))
                            current: cableEditor.c.name || ""
                            hint: qsTr("e.g. ACOM 2000A")
                            upper: false
                            onSaved: (t) => setup.setUsb("name", t)
                        }
                        OnOff { objectName: "usbEnable"; label: qsTr("Enabled"); on: !!cableEditor.c.enabled; onToggled: (v) => setup.setUsb("enable", v ? "1" : "0") }
                        Choice {
                            objectName: "usbType"
                            label: qsTr("Type")
                            columns: 5
                            options: [{ label: "CAT", value: "cat" }, { label: "BCD", value: "bcd" }, { label: "Bit", value: "bit" },
                                      { label: "LDPA", value: "ldpa" }, { label: qsTr("Pass"), value: "passthrough" }]
                            current: cableEditor.family
                            onChosen: (v) => setup.setUsb("type", v)
                        }

                        // CAT: the frequency as CAT text (Kenwood style), e.g. to an amplifier
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: cableEditor.family === "cat"
                            spacing: Theme.spacing / 2
                            SourceChoice { objectName: "usbCatSource"; item: cableEditor.c; onSetKey: (k, v) => setup.setUsb(k, v) }
                            OnOff { objectName: "usbAutoReport"; label: qsTr("Report the frequency by itself (auto report)"); on: !!cableEditor.c.autoReport; onToggled: (v) => setup.setUsb("auto_report", v ? "1" : "0") }
                            SerialSettings { item: cableEditor.c; onSetKey: (k, v) => setup.setUsb(k, v) }
                        }
                        // BCD: the band as BCD lines, for an amplifier's or antenna switch's band input
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: cableEditor.family === "bcd"
                            spacing: Theme.spacing / 2
                            Choice {
                                objectName: "usbBcdType"
                                label: qsTr("BCD bands")
                                columns: 3
                                options: [{ label: "HF", value: "bcd" }, { label: "VHF", value: "vbcd" }, { label: "HF + VHF", value: "bcd_vbcd" }]
                                current: cableEditor.c.type
                                onChosen: (v) => setup.setUsb("type", v)
                            }
                            Choice {
                                objectName: "usbBcdPolarity"
                                label: qsTr("Polarity")
                                columns: 2
                                options: [{ label: qsTr("Active high"), value: "active_high" }, { label: qsTr("Active low"), value: "active_low" }]
                                current: cableEditor.c.activeHigh === false ? "active_low" : "active_high"
                                onChosen: (v) => setup.setUsb("polarity", v)
                            }
                            SourceChoice { objectName: "usbBcdSource"; item: cableEditor.c; onSetKey: (k, v) => setup.setUsb(k, v) }
                        }
                        // Bit: eight lines, each on for a band or a frequency range
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: cableEditor.family === "bit"
                            spacing: Theme.spacing / 2
                            readonly property var b: (cableEditor.c.bits || [])[setup.usbBit] || ({})
                            Choice {
                                objectName: "usbBit"
                                label: qsTr("Bit")
                                columns: 8
                                options: [0, 1, 2, 3, 4, 5, 6, 7].map(i => ({ label: String(i), value: i }))
                                current: setup.usbBit
                                onChosen: (v) => setup.usbBit = v
                            }
                            OnOff { objectName: "usbBitEnable"; label: qsTr("Bit %1 enabled").arg(setup.usbBit); on: !!parent.b.enabled; onToggled: (v) => setup.setUsbBit("enable", v ? "1" : "0") }
                            SourceChoice { objectName: "usbBitSource"; item: parent.b; onSetKey: (k, v) => setup.setUsbBit(k, v) }
                            Choice {
                                objectName: "usbBitOutput"
                                label: qsTr("On for")
                                columns: 2
                                options: [{ label: qsTr("A band"), value: "band" }, { label: qsTr("A frequency range"), value: "freq_range" }]
                                current: parent.b.output || ""
                                onChosen: (v) => setup.setUsbBit("output", v)
                            }
                            Choice {
                                objectName: "usbBitBand"
                                visible: parent.b.output === "band"
                                label: qsTr("Band")
                                columns: 5
                                options: setup.txBandList.map(x => ({ label: setup.bandLabel(x.name), value: x.name }))
                                current: parent.b.band || ""
                                onChosen: (v) => setup.setUsbBit("band", v)
                            }
                            TextSetting {
                                kind: "number"
                                visible: parent.b.output === "freq_range"
                                label: qsTr("From, MHz  (%1)").arg(Number(parent.b.lowMhz || 0).toFixed(3))
                                current: Number(parent.b.lowMhz || 0).toFixed(3)
                                hint: "14.000"
                                upper: false
                                onSaved: (t) => setup.setUsbBit("low_freq", Number(t.replace(",", ".")).toFixed(3))
                            }
                            TextSetting {
                                kind: "number"
                                visible: parent.b.output === "freq_range"
                                label: qsTr("To, MHz  (%1)").arg(Number(parent.b.highMhz || 0).toFixed(3))
                                current: Number(parent.b.highMhz || 0).toFixed(3)
                                hint: "14.350"
                                upper: false
                                onSaved: (t) => setup.setUsbBit("high_freq", Number(t.replace(",", ".")).toFixed(3))
                            }
                            Choice {
                                objectName: "usbBitPolarity"
                                label: qsTr("Polarity")
                                columns: 2
                                options: [{ label: qsTr("Active high"), value: "active_high" }, { label: qsTr("Active low"), value: "active_low" }]
                                current: parent.b.activeHigh === false ? "active_low" : "active_high"
                                onChosen: (v) => setup.setUsbBit("polarity", v)
                            }
                            OnOff { objectName: "usbBitPtt"; label: qsTr("Only while transmitting (PTT dependent)"); on: !!parent.b.pttDependent; onToggled: (v) => setup.setUsbBit("ptt_dependent", v ? "1" : "0") }
                            Level {
                                visible: !!parent.b.pttDependent
                                label: qsTr("PTT delay")
                                unit: " ms"
                                to: 500
                                stepSize: 5
                                current: parent.b.pttDelay || 0
                                onCommitted: (v) => setup.setUsbBit("ptt_delay", v)
                            }
                            Level {
                                visible: !!parent.b.pttDependent
                                label: qsTr("TX delay")
                                unit: " ms"
                                to: 500
                                stepSize: 5
                                current: parent.b.txDelay || 0
                                onCommitted: (v) => setup.setUsbBit("tx_delay", v)
                            }
                        }
                        // LDPA: a FlexRadio LDPA (2 m / 4 m) amplifier's band and preamp
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: cableEditor.family === "ldpa"
                            spacing: Theme.spacing / 2
                            Choice {
                                objectName: "usbLdpaBand"
                                label: qsTr("Band")
                                columns: 2
                                options: [{ label: "2 m", value: "2" }, { label: "4 m", value: "4" }]
                                current: cableEditor.c.ldpaBand || ""
                                onChosen: (v) => setup.setUsb("band", v)
                            }
                            OnOff { objectName: "usbLdpaPreamp"; label: qsTr("Preamp"); on: !!cableEditor.c.preamp; onToggled: (v) => setup.setUsb("preamp", v ? "1" : "0") }
                            SourceChoice { objectName: "usbLdpaSource"; item: cableEditor.c; onSetKey: (k, v) => setup.setUsb(k, v) }
                        }
                        // Passthrough: a serial port through the radio
                        SerialSettings {
                            visible: cableEditor.family === "passthrough"
                            item: cableEditor.c
                            onSetKey: (k, v) => setup.setUsb(k, v)
                        }
                        AppButton {
                            objectName: "usbForget"
                            visible: !cableEditor.c.present
                            text: qsTr("Forget this cable")
                            onClicked: setup.setRisky(qsTr("Forget %1?").arg(cableEditor.c.name || cableEditor.c.sn),
                                                      qsTr("The radio drops this cable's settings; plugged in again, it starts unconfigured."),
                                                      () => Engine.removeUsbCable(setup.usbSn), qsTr("Forget"))
                        }
                    }
                }

                // ---- MIDI: a MIDI controller as a VFO knob and buttons
                // (roadmap 54: Lynovation's CTR2-MIDI), on this device ----
                ColumnLayout {
                    id: midiTab
                    readonly property var m: Engine.midi
                    // A controller switched on or paired shows while the tab is open.
                    Timer {
                        interval: 2000
                        repeat: true
                        triggeredOnStart: true
                        running: setup.opened && setup.section === 9 && !!midiTab.m.supported
                        onTriggered: Engine.midiRefresh()
                    }
                    // The functions in the engine's order, by category.
                    readonly property var groups: {
                        const out = []
                        for (const f of (m.functions || [])) {
                            if (out.length === 0 || out[out.length - 1].name !== f.category)
                                out.push({ name: f.category, items: [] })
                            out[out.length - 1].items.push(f)
                        }
                        return out
                    }
                    spacing: Theme.spacing / 2
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("A MIDI controller as a VFO knob and buttons, such as Lynovation's CTR2-MIDI, over Bluetooth or a USB cable. Choose it below, then give each function a knob or button with Learn, or import the controller's map for SmartSDR (.map) or AetherSDR (.xml).")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        objectName: "midiUnsupported"
                        visible: !midiTab.m.supported
                        Layout.fillWidth: true
                        text: qsTr("No MIDI controllers in this build.")
                        color: Theme.text
                        font.pixelSize: Theme.px(15)
                        wrapMode: Text.Wrap
                    }
                    ColumnLayout {
                        visible: !!midiTab.m.supported
                        Layout.fillWidth: true
                        spacing: Theme.spacing / 2
                        Heading { text: qsTr("Controller") }
                        Label {
                            objectName: "midiNone"
                            visible: (midiTab.m.ports || []).length === 0
                            Layout.fillWidth: true
                            text: midiTab.m.onMac ? qsTr("No MIDI controller. Pair a Bluetooth one in the Mac's Audio MIDI Setup, or plug in a USB one.")
                                  : midiTab.m.pairing ? qsTr("No MIDI controller. Pair a Bluetooth one, or plug in a USB one.")
                                  : qsTr("No MIDI controller found.")
                            color: Theme.text
                            font.pixelSize: Theme.px(15)
                            wrapMode: Text.Wrap
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 4
                            Repeater {
                                model: midiTab.m.ports || []
                                delegate: AppButton {
                                    required property string modelData
                                    required property int index
                                    objectName: "midiPort_" + modelData.split(":")[0].replace(/[^A-Za-z0-9]/g, "")
                                    // ALSA adds ":port client:port" (the desktop build).
                                    text: modelData.split(":")[0]
                                    checked: midiTab.m.port === modelData
                                    leftPadding: 12
                                    rightPadding: 12
                                    focusPolicy: Qt.NoFocus
                                    // The open one again closes it.
                                    onClicked: checked ? Engine.midiClose() : Engine.midiOpen(modelData)
                                }
                            }
                        }
                        AppButton {
                            objectName: "midiPair"
                            visible: !!midiTab.m.pairing
                            enabled: !midiTab.m.searching
                            text: qsTr("Pair a Bluetooth MIDI controller…")
                            focusPolicy: Qt.NoFocus
                            onClicked: Engine.midiPair()
                        }
                        // Android searches itself (no pairing screen of its
                        // own for Bluetooth LE MIDI); what it finds joins the
                        // list above.
                        Label {
                            objectName: "midiSearching"
                            visible: !!midiTab.m.searching
                            Layout.fillWidth: true
                            text: qsTr("Searching for Bluetooth MIDI controllers… Switch the controller on; it joins the list above, then tap it.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                        }
                        Info { label: qsTr("Last message"); value: Engine.midiActivity }
                        // Roadmap 60: a VFO knob that sends a position (a CTR2's
                        // knob modes 1-3) tunes down both ways; named here, not tuned.
                        Label {
                            objectName: "midiVfoPosition"
                            visible: !!midiTab.m.vfoPosition
                            Layout.fillWidth: true
                            text: qsTr("The VFO knob sends a position (CC %1, 0–127), not turns, so the app does not tune with it. On a CTR2 the knob is in one of its modes 1–3: long-press it until the yellow LEDs are off (its Home mode), then Learn the VFO knob again: CC 100.").arg(midiTab.m.vfoPositionCc)
                            color: Theme.warning
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                        }
                        // A Ulanzi Dial (roadmap 83): a Bluetooth keyboard, not
                        // MIDI, learned below as another controller.
                        OnOff {
                            objectName: "ulanziOn"
                            visible: !midiTab.m.onMac
                            label: qsTr("Ulanzi Dial")
                            on: !!midiTab.m.dialOn
                            onToggled: (v) => Engine.setUlanziOn(v)
                        }
                        Label {
                            objectName: "ulanziAbout"
                            Layout.fillWidth: true
                            text: midiTab.m.onMac
                                  ? qsTr("A Ulanzi Dial on a Mac: map its knob and keys to the app's keys in Ulanzi Studio (the arrows tune, F1–F12, Space for PTT).")
                                  : (midiTab.m.dialKeys === "side"
                                     ? qsTr("A Ulanzi Dial (D100H) paired as a Bluetooth keyboard: on, its four side keys are learned below as buttons, and its three top keys while the app is on the screen and plays receive (a press, no hold; until learned otherwise ⏮ and ⏭ tune a step and ⏯ is MOX). Its knob stays the iPad's volume. While on, Control is the dial's (no CW paddle), and Control+V, C, Y or Z from any keyboard counts as the dial.")
                                     : qsTr("A Ulanzi Dial (D100H) paired as a Bluetooth keyboard: on, its knob, press, top and side keys are learned below as a controller's, while the app is on the screen; the phone's own volume buttons keep theirs. Until learned otherwise the knob tunes, its press steps larger, ⏮ and ⏭ tune a step and ⏯ is MOX."))
                                  + (midiTab.m.dialDevice ? " " + qsTr("Connected: %1.").arg(midiTab.m.dialDevice) : "")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(12)
                            wrapMode: Text.WordWrap
                        }
                        // The FlexControl knob (roadmap 519, Vel Tins DJ3CW):
                        // USB serial, not MIDI; Windows and Linux only.
                        ColumnLayout {
                            objectName: "flexControlSetup"
                            visible: !!midiTab.m.fcSupported
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("FlexControl")
                                color: Theme.text
                                font.pixelSize: Theme.px(15)
                            }
                            // The serial ports found now: a tap takes one, the
                            // chosen one again lets it go.
                            Flow {
                                Layout.fillWidth: true
                                spacing: 4
                                Repeater {
                                    // The chosen port stays here while unplugged, so a tap can let it go.
                                    model: (midiTab.m.fcPorts || []).concat(midiTab.m.fcPort && (midiTab.m.fcPorts || []).indexOf(midiTab.m.fcPort) < 0 ? [midiTab.m.fcPort] : [])
                                    delegate: AppButton {
                                        required property string modelData
                                        objectName: "flexControlPort_" + modelData.replace(/[^A-Za-z0-9]/g, "")
                                        text: modelData
                                        checked: midiTab.m.fcPort === modelData
                                        leftPadding: 12
                                        rightPadding: 12
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.setFlexControlPort(checked ? "" : modelData)
                                    }
                                }
                                AppButton {
                                    objectName: "flexControlLookAgain"
                                    text: qsTr("Look again")
                                    focusPolicy: Qt.NoFocus
                                    onClicked: Engine.refreshFlexControlPorts()
                                }
                            }
                            Label {
                                objectName: "flexControlState"
                                Layout.fillWidth: true
                                text: !midiTab.m.fcPort ? qsTr("Off: tap the FlexControl's port above (Windows: a COM port; Linux: /dev/ttyUSB… or /dev/ttyACM…).")
                                      : midiTab.m.fcOpen ? qsTr("Open on %1.").arg(midiTab.m.fcPort)
                                      : qsTr("Not opened on %1: %2 Tried again every few seconds; close SmartSDR or another program that has it.").arg(midiTab.m.fcPort).arg(midiTab.m.fcError || "")
                                color: midiTab.m.fcPort && !midiTab.m.fcOpen ? Theme.warning : Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            OnOff {
                                objectName: "flexControlReverse"
                                visible: !!midiTab.m.fcPort
                                label: qsTr("Reverse the knob")
                                on: !!midiTab.m.fcReverse
                                onToggled: (v) => Engine.setFlexControlReverse(v)
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("The FlexControl knob on this computer's USB. Until learned otherwise its knob tunes the VFO by the step and its press steps larger; Learn on a function below, then turn the knob or press a button (a tap, a double tap or a hold each count as their own). Its buttons send a press without a hold, so MOX is learned instead of PTT.")
                                color: Theme.textDim
                                font.pixelSize: Theme.px(12)
                                wrapMode: Text.WordWrap
                            }
                            Label {
                                objectName: "flexControlNote"
                                visible: text.length > 0
                                Layout.fillWidth: true
                                text: midiTab.m.fcNote || ""
                                color: Theme.text
                                font.pixelSize: Theme.px(13)
                                wrapMode: Text.WordWrap
                            }
                        }
                        OnOff {
                            objectName: "midiAuto"
                            label: qsTr("Connect to it by itself")
                            on: !!midiTab.m.autoConnect
                            onToggled: (v) => Engine.setMidiAutoConnect(v)
                        }
                        OnOff {
                            objectName: "midiTransmit"
                            label: qsTr("Transmit from the controller")
                            on: !!midiTab.m.transmit
                            onToggled: (v) => v ? setup.setRisky(qsTr("Transmit from the controller?"),
                                                                 qsTr("The MIDI controller's and the Ulanzi Dial's PTT, MOX, TUNE, ATU, Tuner Genius XL Tune, CW paddle and F1–F12 macro buttons will key the radio, as the app's own buttons and keys do."),
                                                                 () => Engine.setMidiTransmit(true), qsTr("Allow"))
                                                : Engine.setMidiTransmit(false)
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Off: the controller's (and the dial's) PTT, MOX, TUNE, ATU, Tuner Genius XL Tune, CW paddles and F1–F12 macros do nothing, so an accidental press does not key the radio. On: they key as the app's own; a transmission the controller started ends when the controller goes. F1–F12 do what the keyboard's F-keys do: the voice keyer in a voice mode, the CW memories in CW, the Digi macros in RTTY and PSK.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(12)
                            wrapMode: Text.WordWrap
                        }
                        Heading { text: qsTr("Functions") }
                        RowLayout {
                            Layout.fillWidth: true
                            AppButton {
                                objectName: "midiImport"
                                text: qsTr("Import a map…")
                                focusPolicy: Qt.NoFocus
                                Layout.fillWidth: true
                                // Android: its own picker, which can give a Drive file (129).
                                onClicked: {
                                    midiImportDialog.picking = Engine.pickDocument("midiImport")
                                    if (!midiImportDialog.picking) midiImportDialog.open()
                                }
                            }
                            // Roadmap 433: a controller the app has a map for,
                            // only while it is the one here.
                            AppButton {
                                objectName: "midiReadyMap"
                                visible: midiTab.m.readyMap === "starlight"
                                text: qsTr("Starlight map")
                                focusPolicy: Qt.NoFocus
                                Layout.fillWidth: true
                                onClicked: setup.setRisky(qsTr("Use the Starlight map?"),
                                                          qsTr("The Hercules DJControl Starlight's ready map replaces the functions learned here. With it, SHIFT gives the same controls, so the jog tunes every tick while SHIFT is held."),
                                                          () => Engine.midiUseReadyMap("starlight"), qsTr("Use"))
                            }
                            AppButton {
                                objectName: "midiClearAll"
                                enabled: (midiTab.m.bound || 0) > 0
                                text: qsTr("Clear all")
                                focusPolicy: Qt.NoFocus
                                Layout.fillWidth: true
                                onClicked: setup.setRisky(qsTr("Clear every function?"),
                                                          qsTr("The controller's knobs and buttons do nothing until learned or imported again."),
                                                          () => Engine.midiClearAll(), qsTr("Clear"))
                            }
                        }
                        Label {
                            objectName: "midiImportResult"
                            readonly property var r: midiTab.m.import || ({})
                            visible: text.length > 0
                            Layout.fillWidth: true
                            text: r.error ? qsTr("Not imported: %1").arg(r.error)
                                  : r.name ? ((r.skipped || []).length > 0
                                              ? qsTr("%1: %2 functions; not here: %3").arg(r.name).arg(r.imported).arg(r.skipped.join(", "))
                                              : qsTr("%1: %2 functions").arg(r.name).arg(r.imported))
                                    + (r.alias ? ". " + qsTr("SHIFT gives the same controls; hold it for the jog to tune every tick.") : "")
                                  : ""
                            color: r.error ? Theme.warning : Theme.textDim
                            font.pixelSize: Theme.px(12)
                            wrapMode: Text.WordWrap
                        }
                        Label {
                            Layout.fillWidth: true
                            text: (midiTab.m.dialOn ? qsTr("Learn, then turn or press the control on the controller or the Ulanzi Dial, or press a key or a combination on the keyboard. A knob learned for the VFO tunes by the step; the dial's knob also runs a level (volume, AGC-T, RF power, CW speed).")
                                                    : qsTr("Learn, then turn or press the control on the controller, or press a key or a combination on the keyboard. A knob learned for the VFO tunes by the step."))
                                  + " " + qsTr("A key learned here does this instead of what it did; the app's own keys show (default). Keys act while no text field has the keyboard; Esc cancels a Learn.")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(12)
                            wrapMode: Text.WordWrap
                        }
                        Label {
                            objectName: "ulanziNote"
                            visible: !!midiTab.m.dialOn && text.length > 0
                            Layout.fillWidth: true
                            text: midiTab.m.dialNote || ""
                            color: Theme.warning
                            font.pixelSize: Theme.px(13)
                            wrapMode: Text.WordWrap
                        }
                        Repeater {
                            model: midiTab.groups
                            delegate: ColumnLayout {
                                id: midiGroup
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4
                                Heading { text: midiGroup.modelData.name }
                                Repeater {
                                    model: midiGroup.modelData.items
                                    delegate: ColumnLayout {
                                        id: midiRow
                                        required property var modelData
                                        readonly property bool learning: midiTab.m.learning === modelData.id
                                        // The learn caught another function's control
                                        // (roadmap 73): nothing changed until a choice.
                                        readonly property bool conflict: midiTab.m.conflict === modelData.id
                                        Layout.fillWidth: true
                                        spacing: 4
                                        RowLayout {
                                            Layout.fillWidth: true
                                            // The name, and under it what it answers to:
                                            // the MIDI control, the dial's, the key (a
                                            // long combination did not fit beside the
                                            // name on a 343 pt phone; roadmap 210).
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 0
                                                Label {
                                                    text: midiRow.modelData.name
                                                    color: Theme.text
                                                    font.pixelSize: Theme.px(15)
                                                    Layout.fillWidth: true
                                                    wrapMode: Text.Wrap
                                                }
                                                Label {
                                                    text: midiRow.learning ? (midiRow.modelData.keyable ? qsTr("press a key or move it…") : qsTr("move it…"))
                                                                           : (midiRow.modelData.source || "–")
                                                    color: midiRow.learning ? Theme.warning : Theme.textDim
                                                    font.pixelSize: Theme.px(13)
                                                    Layout.fillWidth: true
                                                    wrapMode: Text.Wrap
                                                }
                                            }
                                            AppButton {
                                                objectName: "midiLearn_" + midiRow.modelData.id.replace(/[^A-Za-z0-9]/g, "")
                                                text: midiRow.learning ? qsTr("Cancel") : qsTr("Learn")
                                                checked: midiRow.learning
                                                focusPolicy: Qt.NoFocus
                                                Layout.preferredWidth: 76
                                                onClicked: midiRow.learning ? Engine.midiCancelLearn() : Engine.midiLearn(midiRow.modelData.id)
                                            }
                                            AppButton {
                                                objectName: "midiUnbind_" + midiRow.modelData.id.replace(/[^A-Za-z0-9]/g, "")
                                                text: "×"
                                                Accessible.name: qsTr("Clear %1").arg(midiRow.modelData.name)
                                                // Not for the app's own default key alone (210).
                                                enabled: !!midiRow.modelData.bound
                                                focusPolicy: Qt.NoFocus
                                                Layout.preferredWidth: 44
                                                onClicked: Engine.midiUnbind(midiRow.modelData.id)
                                            }
                                        }
                                        Label {
                                            objectName: "midiConflict_" + midiRow.modelData.id.replace(/[^A-Za-z0-9]/g, "")
                                            visible: midiRow.conflict
                                            Layout.fillWidth: true
                                            text: qsTr("%1 Replace takes it over; Learn again keeps it and waits for another control.").arg(midiTab.m.conflictText || "")
                                            color: Theme.warning
                                            font.pixelSize: Theme.px(13)
                                            wrapMode: Text.Wrap
                                        }
                                        RowLayout {
                                            visible: midiRow.conflict
                                            Layout.fillWidth: true
                                            AppButton {
                                                objectName: "midiReplace_" + midiRow.modelData.id.replace(/[^A-Za-z0-9]/g, "")
                                                text: qsTr("Replace")
                                                focusPolicy: Qt.NoFocus
                                                Layout.fillWidth: true
                                                Layout.preferredWidth: 1
                                                onClicked: Engine.midiConflictReplace()
                                            }
                                            AppButton {
                                                objectName: "midiLearnAgain_" + midiRow.modelData.id.replace(/[^A-Za-z0-9]/g, "")
                                                text: qsTr("Learn again")
                                                focusPolicy: Qt.NoFocus
                                                Layout.fillWidth: true
                                                Layout.preferredWidth: 1
                                                onClicked: Engine.midiConflictLearnAgain()
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    FileDialog {
                        id: midiImportDialog
                        title: qsTr("Import a MIDI map")
                        fileMode: FileDialog.OpenFile
                        // iOS and Android: no filter (an unknown type such as
                        // .map would be greyed out in the system picker); the
                        // import tells the file by its contents.
                        nameFilters: Qt.platform.os === "ios" || Qt.platform.os === "android" ? []
                                     : [qsTr("MIDI maps (*.map *.xml)"), qsTr("All files (*)")]
                        onAccepted: Engine.midiImport(selectedFile)
                        // Android's own picker asked instead (129).
                        property bool picking: false
                    }
                    Connections {
                        target: Engine
                        function onDocumentPicked(purpose, url) {
                            if (purpose !== "midiImport" || !midiImportDialog.picking) return
                            midiImportDialog.picking = false
                            Engine.midiImport(url)
                        }
                    }
                    // Roadmap 455 (the user: "vapaasti ohjelmoitavia kuten
                    // maestrossa"): the Maestro layout's F1-F6, each any button
                    // or switch of the MIDI map's functions.
                    Heading { text: qsTr("Maestro keys (F1-F6 of the Maestro layout)") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("The Transmit keys block shows F1-F3; a hold on any of them shows F4-F6. Each does what is chosen here.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: 6
                        RowLayout {
                            id: fRow
                            required property int index
                            readonly property var fns: Engine.maestroFunctions()
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            Label { text: "F" + (fRow.index + 1); color: Theme.text; font.pixelSize: Theme.px(15); Layout.preferredWidth: 36 }
                            AppComboBox {
                                objectName: "maestroFunction" + (fRow.index + 1)
                                Layout.fillWidth: true
                                Accessible.name: qsTr("F%1's function").arg(fRow.index + 1)
                                model: [qsTr("(nothing)")].concat(fRow.fns.map(f => f.category + " · " + f.name))
                                Component.onCompleted: {
                                    const now = (Engine.maestroState().keys || [])[fRow.index] || ""
                                    const at = fRow.fns.findIndex(f => f.name === now)
                                    currentIndex = at >= 0 ? at + 1 : 0
                                }
                                onActivated: (i) => Engine.setMaestroFunction(fRow.index, i > 0 ? fRow.fns[i - 1].id : "")
                            }
                        }
                    }
                    // Roadmap 558: the KX3 layout's PF1 and PF2, likewise.
                    Heading { text: qsTr("KX3 keys (PF1 and PF2 of the KX3 layout)") }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("A press and hold on RIT is PF1 and on XIT PF2. Each does what is chosen here.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: 2
                        RowLayout {
                            id: pfRow
                            required property int index
                            readonly property var fns: Engine.maestroFunctions()
                            Layout.fillWidth: true
                            spacing: Theme.spacing / 2
                            Label { text: "PF" + (pfRow.index + 1); color: Theme.text; font.pixelSize: Theme.px(15); Layout.preferredWidth: 36 }
                            AppComboBox {
                                objectName: "kx3Function" + (pfRow.index + 1)
                                Layout.fillWidth: true
                                Accessible.name: qsTr("PF%1's function").arg(pfRow.index + 1)
                                model: [qsTr("(nothing)")].concat(pfRow.fns.map(f => f.category + " · " + f.name))
                                Component.onCompleted: {
                                    const now = Engine.functionKeyId(6 + pfRow.index)
                                    const at = pfRow.fns.findIndex(f => f.id === now)
                                    currentIndex = at >= 0 ? at + 1 : 0
                                }
                                onActivated: (i) => Engine.setMaestroFunction(6 + pfRow.index, i > 0 ? pfRow.fns[i - 1].id : "")
                            }
                        }
                    }
                }

                // ---- Logging: this device's logbooks and accounts (roadmap 95) ----
                LoggingSetup {}
                // ---- App, Spots, FTx: this device's own, moved from the
                // Controls tabs (roadmap 131) ----
                AppSetup {}
                SpotsSetup {}
                FtxSetup {}
                AlertSetup {}
            }
        }
    }

    // Roadmap 425: the drive limit's admin PIN, to unlock or to set.
    Dialog {
        id: pinDialog
        objectName: "driveLimitPinDialog"
        property string mode: "unlock"
        property bool wrong: false
        function ask(m) { mode = m; wrong = false; pinField.text = ""; open(); pinField.forceActiveFocus() }
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => pinTitle.text)
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(400, parent ? parent.width - 24 : 360)
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
        function accept2() {
            const ok = mode === "set" ? Engine.driveLimitSetPin(pinField.text) : Engine.driveLimitUnlock(pinField.text)
            if (ok) close(); else wrong = true
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                id: pinTitle
                Layout.fillWidth: true
                text: pinDialog.mode === "set" ? qsTr("Set the admin PIN") : qsTr("Unlock the drive limit")
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(18)
                font.bold: true
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: pinDialog.wrong ? (pinDialog.mode === "set" ? qsTr("At least 4 digits.") : qsTr("Wrong PIN."))
                      : (pinDialog.mode === "set" ? qsTr("At least 4 digits. Keep it for the club's admins: without it the limits cannot be changed or turned off.")
                                                  : qsTr("The admin PIN unlocks the limits until Lock."))
                color: pinDialog.wrong ? Theme.warning : Theme.textDim
                font.pixelSize: Theme.px(14)
                wrapMode: Text.Wrap
            }
            AppTextField {
                id: pinField
                objectName: "driveLimitPin"
                Layout.fillWidth: true
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                placeholderText: qsTr("PIN")
                Accessible.name: qsTr("Admin PIN")
                font.pixelSize: Theme.px(16)
                onAccepted: pinDialog.accept2()
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton { objectName: "driveLimitPinCancel"; text: qsTr("Cancel"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: pinDialog.close() }
                AppButton { objectName: "driveLimitPinOk"; text: pinDialog.mode === "set" ? qsTr("Set") : qsTr("Unlock"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: pinDialog.accept2() }
            }
        }
    }
    // Roadmap 425: one band's limit in watts.
    Dialog {
        id: wattsDialog
        objectName: "driveLimitWattsDialog"
        property string key
        property string name
        property int maxW: 100
        function ask(k, n, w, m) { key = k; name = n; maxW = m; wattsField.text = String(w); open(); wattsField.forceActiveFocus(); wattsField.selectAll() }
        function save() {
            const w = parseInt(wattsField.text)
            if (w >= 1 && w <= maxW) { Engine.setDriveLimitWatts(key, w); close() }
        }
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => qsTr("Drive limit %1").arg(wattsDialog.name))
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 24 : 320)
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                Layout.fillWidth: true
                text: qsTr("Drive limit %1").arg(wattsDialog.name)
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(18)
                font.bold: true
            }
            RowLayout {
                Layout.fillWidth: true
                AppTextField {
                    id: wattsField
                    objectName: "driveLimitWatts"
                    Layout.fillWidth: true
                    inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText
                    validator: IntValidator { bottom: 1; top: wattsDialog.maxW }
                    Accessible.name: qsTr("Watts")
                    font.pixelSize: Theme.px(16)
                    onAccepted: wattsDialog.save()
                }
                Label { text: qsTr("W (1-%1)").arg(wattsDialog.maxW); color: Theme.textDim; font.pixelSize: Theme.px(15) }
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton { objectName: "driveLimitWattsCancel"; text: qsTr("Cancel"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: wattsDialog.close() }
                AppButton { objectName: "driveLimitWattsSave"; text: qsTr("Save"); Layout.fillWidth: true; focusPolicy: Qt.NoFocus; onClicked: wattsDialog.save() }
            }
        }
    }

    // A setting that could key the radio by itself asks first (the app's
    // offer pattern, as the amplifier's confirmations).
    Dialog {
        id: risky
        objectName: "setupRisky"
        // Named on its item: Accessible on a Popup itself is refused ("must be
        // attached to an object deriving from Item").
        Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => risky.heading)
        property string heading
        property string text
        property string yes
        property var apply: null
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(440, parent ? parent.width - 24 : 400)
        modal: true
        padding: Theme.spacing
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.transmit; border.width: 2; RealPaint {} }
        contentItem: ColumnLayout {
            spacing: Theme.spacing
            Label {
                Layout.fillWidth: true
                text: risky.heading
                Accessible.role: Accessible.Heading
                color: Theme.text
                font.pixelSize: Theme.px(18)
                font.bold: true
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: risky.text
                color: Theme.textDim
                font.pixelSize: Theme.px(15)
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "setupRiskyNo"
                    text: qsTr("Cancel")
                    Layout.fillWidth: true
                    onClicked: risky.close()
                }
                AppButton {
                    objectName: "setupRiskyYes"
                    text: risky.yes
                    checked: true
                    primary: true
                    Layout.fillWidth: true
                    onClicked: {
                        const f = risky.apply
                        risky.close()
                        if (f) f()
                    }
                }
            }
        }
    }
}
