import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// eSSB: AetherSDR's client-side TX chain (the desktop's Aetherial TX
// chain), this device's microphone processed on the phone or tablet before
// it is sent: gate, EQ (low cut, bass, presence), compressor, de-esser,
// tube, the EVO exciter, Delay W2IHY EQ plus and reverb, in an order of one's own. A tab of
// its own, as on the desktop; the radio's own audio settings (its
// equalizer, PROC, the TX filter) stay in Audio and TX.
// Shared by the tablet side panel and the controls drawer.
ColumnLayout {
    id: essb
    spacing: Theme.spacing / 2
    // Never ask for more width than the column gives; rows share what is there.
    implicitWidth: 200
    readonly property bool acts: !Engine.cwMode && Engine.transmitAvailable
    // Roadmap 375 (Ian Gilchrist VK1HF): two of a kind in a row, this
    // device's Comp after the radio's PROC (double compression). Its Gate and
    // the radio's DEXP are no pair (roadmap 477, measured on the FLEX
    // 2026-12-21): the radio's DEXP acts on its own microphone inputs only,
    // never on this device's audio, which eSSB always uses.
    readonly property bool doubleComp: !!Engine.txChain.compOn && Engine.procEnabled
    // Roadmap 469 (Ian Gilchrist VK1HF; the user chose the note, 2026-12-21):
    // this device's EQ with the radio's 8-band TX EQ, which shapes the
    // audio again after the chain. A TX EQ on but flat changes nothing.
    readonly property bool radioEqShapes: Engine.eqTxEnabled
        && Engine.eqTxBands.some(function(b) { return Number(b) !== 0 })
    readonly property bool doubleEq: !!Engine.txChain.eqOn && radioEqShapes
    // The radio's parts doubled, in the buttons' order.
    readonly property var doubled: (doubleComp ? [qsTr("PROC")] : []).concat(doubleEq ? [qsTr("TX EQ")] : [])

    component ChainSlider: RowLayout {
        id: cs
        property string key: ""
        property string toggleKey: ""
        property string title: ""
        property real from: 0
        property real to: 100
        property real step: 1
        property string unit: " dB"
        property int decimals: 0
        // What a screen reader calls the slider: the title, or more where
        // two would sound alike (EQ's Bass and EVO's).
        property string spokenTitle: title
        // Roadmap 364 (Ian Gilchrist VK1HF; the user's B, 2026-12-14): the
        // stage this setting belongs to; while it is off the setting is
        // dimmed (still adjustable, to be set before it is turned on). Its
        // on / off button stays bright.
        property string stageKey: toggleKey
        readonly property real dim: stageKey.length > 0 && !Engine.txChain[stageKey] ? 0.45 : 1
        Layout.fillWidth: true
        AppButton {
            objectName: "essb_" + cs.toggleKey
            visible: cs.toggleKey.length > 0
            text: cs.title
            checked: !!Engine.txChain[cs.toggleKey]
            Layout.preferredWidth: 64
            Accessible.description: qsTr("Hold for help and the defaults")
            onClicked: Engine.setTxChain(cs.toggleKey, !checked)
            // Roadmap 365: a hold explains the stage and offers its defaults.
            onPressAndHold: essb.openHelp("stage:" + cs.toggleKey.replace(/On$/, ""))
        }
        Label {
            visible: cs.toggleKey.length === 0
            text: cs.title
            color: Theme.textDim
            opacity: cs.dim
            font.pixelSize: Theme.px(13)
            elide: Text.ElideRight
            Layout.preferredWidth: Theme.px(64)
            Layout.fillHeight: true
            verticalAlignment: Text.AlignVCenter
            Accessible.role: Accessible.Button
            objectName: "essbName_" + cs.key
            Accessible.name: qsTr("%1: help").arg(cs.spokenTitle)
            Accessible.onPressAction: essb.openHelp(cs.key)
            TapHandler { onLongPressed: essb.openHelp(cs.key) }
        }
        FineSlider {
            id: csSlider
            // essb_bass, essb_bassDown, essb_bassUp ...: for the render tool
            // (roadmap 363's Bass that crept back).
            objectName: "essb_" + cs.key
            // With an on / off button beside it named the title, the
            // slider is the stage's level, not a second "Gate".
            accessibleName: cs.toggleKey.length > 0 ? qsTr("%1 level").arg(cs.spokenTitle) : cs.spokenTitle
            valueText: (csSlider.shown > 0 && cs.from < 0 ? "+" : "") + csSlider.shown.toFixed(cs.decimals) + cs.unit
            Layout.fillWidth: true
            opacity: cs.dim
            from: cs.from; to: cs.to; stepSize: cs.step
            value: Engine.txChain[cs.key] || 0
            onMoved: (v) => Engine.setTxChain(cs.key, v)
        }
        Label {
            text: (csSlider.shown > 0 && cs.from < 0 ? "+" : "") + csSlider.shown.toFixed(cs.decimals) + cs.unit
            color: Theme.textDim
            opacity: cs.dim
            font.pixelSize: Theme.px(13)
            Layout.preferredWidth: Theme.px(52)
            horizontalAlignment: Text.AlignRight
        }
    }
    // A row of choices for one setting: a title, then the values.
    component ChainChoice: RowLayout {
        id: cc
        property string key: ""
        property string title: ""
        property var values: []
        property var labels: []
        property string stageKey: ""
        Layout.fillWidth: true
        opacity: stageKey.length > 0 && !Engine.txChain[stageKey] ? 0.45 : 1
        Label {
            text: cc.title; color: Theme.textDim; font.pixelSize: Theme.px(13); Layout.preferredWidth: Theme.px(64)
            Layout.fillHeight: true
            verticalAlignment: Text.AlignVCenter
            Accessible.role: Accessible.Button
            objectName: "essbName_" + cc.key
            Accessible.name: qsTr("%1: help").arg(cc.title)
            Accessible.onPressAction: essb.openHelp(cc.key)
            TapHandler { onLongPressed: essb.openHelp(cc.key) }
        }
        Repeater {
            model: cc.values.length
            delegate: AppButton {
                required property int index
                objectName: "essb_" + cc.key + "_" + cc.values[index]
                Accessible.name: qsTr("%1: %2").arg(cc.title).arg(text)
                text: cc.labels[index]
                checked: Math.round(Engine.txChain[cc.key] || 0) === cc.values[index]
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                leftPadding: 2
                rightPadding: 2
                onClicked: Engine.setTxChain(cc.key, cc.values[index])
            }
        }
    }
    // Roadmap 364 (Ian Gilchrist VK1HF: "are bass and presence settings for
    // EQ or for compressor?"; the user's B on the pictures, 2026-12-14): a
    // stage's rows in a box of their own, a small gap between boxes, and no
    // heading row: the stage's button stays on its first setting's row, so
    // the tab keeps its 18 rows.
    component StageBox: Rectangle {
        id: sbox
        property string name: ""
        default property alias content: sboxCol.data
        Layout.fillWidth: true
        implicitHeight: sboxCol.implicitHeight + 8
        color: "transparent"
        radius: Theme.radius
        // Ian, beta 144: the theme's raised surface was hard to see in dark
        // mode; the dimmed text colour at half strength reads in both themes.
        border.width: 1
        border.color: Qt.rgba(Theme.textDim.r, Theme.textDim.g, Theme.textDim.b, 0.5)
        Accessible.role: Accessible.Grouping
        Accessible.name: sbox.name
        ColumnLayout {
            id: sboxCol
            anchors.fill: parent
            anchors.margins: 4
            spacing: Theme.spacing / 2
        }
    }
    // Roadmap 365 (Ian Gilchrist VK1HF: "a long press on something ... take
    // it back to the defaults ... a little tool tip that shows you what that
    // actually does, because not everyone's an audio engineer"; the user's A
    // on the pictures, 2026-12-14): a hold on a stage's button explains the
    // stage and offers all its defaults, a hold on a setting's name that
    // setting alone. The defaults are a new installation's (AudioEngine's
    // load*Settings fallbacks; the EQ flat with no low cut).
    readonly property var defaults: ({
        gateThreshold: -40, lowCut: 0, bass: 0, presence: 0,
        compThreshold: -18, compRatio: 3, compMakeup: 0,
        deessThreshold: -30, deessFreq: 6000,
        tubeDrive: 0, tubeModel: 0, tubeMix: 100,
        excAir: 6, excBass: 6, excMode: 0,
        reverbMix: 15, reverbDecay: 1.2,
        delayTime: 25, delayLevel: 25, delayMode: 2, delayFilter: 3500
    })
    readonly property var stageKeys: ({
        gate: ["gateThreshold"], eq: ["lowCut", "bass", "presence"],
        comp: ["compThreshold", "compRatio", "compMakeup"], deess: ["deessThreshold", "deessFreq"],
        tube: ["tubeDrive", "tubeModel", "tubeMix"], exc: ["excAir", "excBass", "excMode"],
        reverb: ["reverbMix", "reverbDecay"],
        delay: ["delayTime", "delayLevel", "delayMode", "delayFilter"]
    })
    readonly property var helps: ({
        "stage:gate": [qsTr("Gate"), qsTr("Mutes the background between your words: below the threshold the microphone is turned down, so fans, traffic and room noise stay off the air. For a voice: start at −40 dB and raise it until the noise between words goes while the ends of words still come through.")],
        "stage:eq": [qsTr("EQ"), qsTr("Shapes your voice. Low cut takes away low noise and breath below the chosen frequency, Bass adds body, Presence adds clarity. For a voice: low cut 100 or 150 Hz, Bass 0 dB, Presence +2 to +4 dB.")],
        "stage:comp": [qsTr("Comp (compressor)"), qsTr("Evens out the loud and quiet parts of your voice, so it stays at one level and carries further. Threshold is where it starts: lower squeezes more. Ratio is how hard. Makeup brings the level back up. For a voice: start at −18 dB and 3:1, then add Makeup until the level matches with Comp off.")],
        "stage:deess": [qsTr("De-ess"), qsTr("Softens the sharp S and SH sounds that the EQ and the compressor bring forward. Band is where it listens for them. For a voice: −30 dB at 6k; lower the threshold if the S sounds still hiss.")],
        "stage:tube": [qsTr("Tube"), qsTr("Warm saturation, as a valve stage gives: a little edge and density. Drive is how hard, Model one of three characters, Mix how much of it is heard. For a voice: a few dB of Drive at most; more distorts.")],
        "stage:exc": [qsTr("EVO (exciter)"), qsTr("Adds harmonics. Air adds high ones for brightness, Bass low ones for weight; Even sounds smoother, Odd brighter. For a voice: 3 to 6 dB of Air, and Bass low on HF, where it takes power from the speech.")],
        "stage:reverb": [qsTr("Reverb"), qsTr("Room sound behind your voice: Mix is how much, Decay how long it rings. On the air keep it small or off: it makes a weak signal harder to copy.")],
        lowCut: [qsTr("Low cut (EQ)"), qsTr("Takes away everything below the chosen frequency: low noise, handling noise and breath pops. 100 or 150 Hz suits most voices; Off keeps it all.")],
        bass: [qsTr("Bass (EQ)"), qsTr("More or less of the low end. A little adds body; too much bass makes a voice unclear and spends power on sound that carries little.")],
        presence: [qsTr("Presence (EQ)"), qsTr("Lifts the band around 2 to 5 kHz, where the consonants are, for a clearer voice on a busy band. Too much sounds harsh. For a voice: +2 to +4 dB.")],
        compRatio: [qsTr("Ratio (compressor)"), qsTr("How hard the compressor turns the loud parts down above the threshold: 2:1 is gentle, 3:1 natural for speech, 8:1 close to a limiter.")],
        compMakeup: [qsTr("Makeup (compressor)"), qsTr("Brings the level back up after the compressor has turned it down. Set it so the level is about the same with Comp on and off.")],
        deessFreq: [qsTr("Band (de-esser)"), qsTr("Where the de-esser listens for the S sounds: for most voices 5 to 7 kHz, lower for a low voice.")],
        tubeModel: [qsTr("Model (tube)"), qsTr("Three characters of saturation. Try each with your own voice at a low Drive and keep the one that sounds best.")],
        tubeMix: [qsTr("Mix (tube)"), qsTr("How much of the saturated sound is heard against the clean one: 100 % is all tube, lower blends it in.")],
        excBass: [qsTr("Bass (EVO)"), qsTr("Low harmonics that make a voice sound fuller on small speakers. On HF keep it low: it takes power from the speech.")],
        excMode: [qsTr("Mode (EVO)"), qsTr("Even harmonics sound smoother, odd ones brighter and more forward.")],
        "stage:delay": [qsTr("Delay W2IHY EQ plus"), qsTr("A classic short delay, as in the effects section of the W2IHY EQplus: a copy of your voice mixed in a little behind it. At 10 to 40 ms it is not heard as an echo; it makes the voice fuller and adds presence, while the words stay clear (reverb smears them). Setting 2 is one echo, setting 1 a few, each quieter. For a voice: setting 2, 25 ms, Level 25 %. Julius W2IHY advised on it; it is not endorsed or tested by him.")],
        delayTime: [qsTr("Delay (time)"), qsTr("How far the echo trails your voice. 10 to 30 ms thickens it; longer starts to be heard as a slap.")],
        delayLevel: [qsTr("Level (delay)"), qsTr("How loud the echo is under your voice: 25 % sits about 12 dB below it. Keep it low: it should add life, not be heard as an echo.")],
        delayMode: [qsTr("Effect (delay)"), qsTr("The EQplus's 1 / OFF / 2 switch. 2: one echo (single reflection). 1: a few echoes at 1, 2, 3 and 4 times the delay, each quieter (multiple reflections). OFF: no echo.")],
        delayFilter: [qsTr("Filter (delay)"), qsTr("Softens the echo's top end, as the anti-aliasing filter after the EQplus's delay chip does, so the echo is a little duller than your voice. Only the echo is filtered. Lower is softer.")],
        reverbDecay: [qsTr("Decay (reverb)"), qsTr("How long the reverb rings after a word. Short, under a second, keeps speech clear.")]
    })
    function shown(key, v) {
        if (key === "lowCut") return v === 0 ? qsTr("Off") : v + " Hz"
        if (key === "compRatio") return v + ":1"
        if (key === "deessFreq") return (v / 1000) + "k"
        if (key === "tubeModel") return ["A", "B", "C"][v] || ""
        if (key === "excMode") return v === 0 ? qsTr("Even") : qsTr("Odd")
        if (key === "tubeMix" || key === "reverbMix") return v + " %"
        if (key === "reverbDecay") return v.toFixed(1) + " s"
        if (key === "delayTime") return v + " ms"
        if (key === "delayLevel") return v + " %"
        if (key === "delayMode") return v === 0 ? qsTr("OFF") : String(v)
        if (key === "delayFilter") return (v / 1000).toFixed(1) + " kHz"
        return (v > 0 && (key === "bass" || key === "presence") ? "+" : "") + String(v).replace("-", "−") + " dB"
    }
    function openHelp(id) {
        const h = helps[id]
        if (!h) return
        helpPanel.keys = id.startsWith("stage:") ? stageKeys[id.slice(6)] : [id]
        helpPanel.title = h[0]
        helpPanel.text = h[1]
        helpPanel.open()
    }
    Popup {
        id: helpPanel
        objectName: "essbHelpPanel"
        property var keys: []
        property string title: ""
        property string text: ""
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        dim: false
        padding: Theme.spacing
        width: Math.min(400, Theme.windowWidth - 2 * Theme.spacing)
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        contentItem: PanelContent {
            title: helpPanel.title
            panel: helpPanel
            Label {
                Layout.fillWidth: true
                text: helpPanel.text
                color: Theme.text
                font.pixelSize: Theme.px(15)
                wrapMode: Text.Wrap
            }
            // All the stage's defaults, or the one setting's; greyed while
            // they are what is set.
            AppButton {
                objectName: "essbHelpDefault"
                Layout.fillWidth: true
                readonly property bool atDefault: helpPanel.keys.every(k => Math.abs((Engine.txChain[k] || 0) - essb.defaults[k]) < 0.05)
                text: qsTr("Default: %1").arg(helpPanel.keys.map(k => essb.shown(k, essb.defaults[k])).join(" · "))
                enabled: !atDefault
                onClicked: {
                    for (const k of helpPanel.keys) {
                        Engine.setTxChain(k, essb.defaults[k])
                    }
                    helpPanel.close()
                }
            }
        }
    }
    readonly property var stageNames: ({
        gate: qsTr("Gate"), eq: qsTr("EQ"), comp: qsTr("Comp"), deess: qsTr("De-ess"),
        tube: qsTr("Tube"), exc: qsTr("EVO"), reverb: qsTr("Reverb"),
        delay: qsTr("Delay W2IHY EQ plus")
    })

    // Where it does not act, why (an empty tab said nothing), and since
    // roadmap 461 (Joe N9VX: "I can not find the eSSB Recordings ... all I
    // see is" this line) the way on: the reason transmit is not from here
    // (the radio's own microphone input, no transmit slice ...), and with
    // the radio's microphone in use a button for this device's.
    Label {
        visible: !essb.acts
        Layout.fillWidth: true
        text: Engine.cwMode ? qsTr("eSSB processes speech from this device's microphone; CW does not use it.")
              : Engine.essbRadioSource
                ? (Engine.essbRecZeroW
                   ? qsTr("eSSB processes this device's microphone. With the radio's microphone, Rec keys the radio at 0 W while you speak and saves what the radio recorded (a FLEX-6000 records only silence). The button before Rec sets the power: a tap for the RF power, into a dummy load.")
                   : qsTr("eSSB processes this device's microphone. With the radio's microphone, Rec keys the radio at the RF power set (%1 W): use a dummy load. A tap on the button before Rec goes back to 0 W.").arg(Engine.rfPower))
                : qsTr("eSSB and its Recordings work on this device's microphone while it transmits.")
                  + (Engine.transmitUnavailableReason.length > 0 ? " " + Engine.transmitUnavailableReason : "")
        color: Theme.textDim
        font.pixelSize: Theme.px(15)
        wrapMode: Text.WordWrap
    }
    AppButton {
        objectName: "essbUseDeviceMic"
        visible: !essb.acts && !Engine.cwMode && Engine.connectionState === "connected" && !Engine.usingDeviceMicrophone
        text: qsTr("Use this device's microphone")
        focusPolicy: Qt.NoFocus
        onClicked: Engine.useDeviceMicrophone()
    }
    // The chain with this device's microphone; with the radio's own
    // microphone only its Recordings (462).
    ColumnLayout {
        visible: essb.acts || Engine.essbRadioSource
        Layout.fillWidth: true
        spacing: Theme.spacing / 2
        // The heading, or in its place while a pair doubles up (375): what
        // is doubled and a button for either side; nothing changes by
        // itself. Agreed on pictures 2026-12-13. With both pairs on, the
        // compressors' buttons first, the gate's when those are settled.
        RowLayout {
            visible: essb.acts
            Layout.fillWidth: true
            // 470 C: eSSB runs on this device, as the Chain… view says.
            ChainTag {
                objectName: "essbThisDeviceTag"
                text: qsTr("THIS DEVICE")
                tint: Theme.accent
                Layout.alignment: Qt.AlignTop
            }
            Label {
                Layout.fillWidth: true
                text: essb.doubled.length === 2 ? qsTr("Double processing: the radio's %1 and %2 are on too").arg(essb.doubled[0]).arg(essb.doubled[1])
                      : essb.doubleComp ? qsTr("Double compression: the radio's PROC is on too")
                      : essb.doubleEq ? qsTr("Double EQ: the radio's TX EQ is on too")
                      : qsTr("This device's microphone: processing before it is sent")
                color: essb.doubled.length > 0 ? Theme.warning : Theme.textDim
                font.pixelSize: Theme.px(15)
                wrapMode: Text.WordWrap
            }
            AppButton {
                objectName: "essbProcOff"
                visible: essb.doubleComp
                text: qsTr("PROC off")
                Accessible.name: qsTr("Turn the radio's speech processor off")
                leftPadding: 8
                rightPadding: 8
                focusPolicy: Qt.NoFocus
                onClicked: Engine.procEnabled = false
            }
            AppButton {
                objectName: "essbCompOff"
                visible: essb.doubleComp
                text: qsTr("Comp off")
                Accessible.name: qsTr("Turn this device's compressor off")
                leftPadding: 8
                rightPadding: 8
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setTxChain("compOn", false)
            }
            // 469: the EQs' pair once the compressors are settled.
            AppButton {
                objectName: "essbTxEqOff"
                visible: essb.doubleEq && !essb.doubleComp
                text: qsTr("TX EQ off")
                Accessible.name: qsTr("Turn the radio's transmit EQ off")
                leftPadding: 8
                rightPadding: 8
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setEqEnabled(true, false)
            }
            AppButton {
                objectName: "essbEqOff"
                visible: essb.doubleEq && !essb.doubleComp
                text: qsTr("EQ off")
                Accessible.name: qsTr("Turn this device's EQ off")
                leftPadding: 8
                rightPadding: 8
                focusPolicy: Qt.NoFocus
                onClicked: Engine.setTxChain("eqOn", false)
            }
        }
        // Roadmap 450 (Joe Word; the user's B on the pictures, 2026-12-20):
        // recordings of what the chain sends, made and heard on this device
        // without transmitting. Rec records into the slot with the red dot
        // (up to 30 s); a tap plays a slot (another switches at the same
        // point, ▶ the one playing); a hold renames, brings back the
        // settings it was made with, or clears it. As recorded / Current
        // settings: the recording as it was, or its speech through the
        // chain as it is set now.
        StageBox {
            id: recBox
            objectName: "essbRecordings"
            name: qsTr("Recordings")
            // Seconds left while recording, in the Rec button itself.
            Timer {
                id: essbRecClock
                property real startedAt: 0
                property int left: 30
                interval: 250
                repeat: true
                triggeredOnStart: true
                running: Engine.essbRecording
                onRunningChanged: if (!running) { startedAt = 0; left = 30 }
                onTriggered: {
                    if (startedAt === 0) startedAt = Date.now()
                    left = Math.max(0, Math.ceil(30 - (Date.now() - startedAt) / 1000))
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                // Roadmap 490 (Joe Word N9VX, the user): the power Rec keys
                // the radio at with its own microphone, in the button.
                AppButton {
                    objectName: "essbRecPower"
                    visible: Engine.essbRadioSource
                    text: Engine.essbRecZeroW ? qsTr("0 W") : qsTr("%1 W").arg(Engine.rfPower)
                    Accessible.name: Engine.essbRecZeroW ? qsTr("Rec power: 0 W") : qsTr("Rec power: %1 W, into a dummy load").arg(Engine.rfPower)
                    checked: !Engine.essbRecZeroW
                    enabled: !Engine.essbRecording && !Engine.essbRadioSaving
                    Layout.preferredWidth: implicitWidth
                    implicitHeight: Theme.touchTarget
                    focusPolicy: Qt.NoFocus
                    onClicked: Engine.essbRecZeroW = !Engine.essbRecZeroW
                }
                AppButton {
                    id: essbRecButton
                    objectName: "essbRecord"
                    Layout.preferredWidth: 1
                    Layout.fillWidth: true
                    implicitHeight: Theme.touchTarget
                    focusPolicy: Qt.NoFocus
                    checked: Engine.essbRecording
                    enabled: !Engine.essbRadioSaving
                    text: Engine.essbRadioSaving ? qsTr("Saving…")
                          : Engine.essbRecording ? "\u25A0 " + qsTr("%1 s").arg(essbRecClock.left) : "\u25CF " + qsTr("Rec")
                    Accessible.name: Engine.essbRecording
                                     ? qsTr("Stop recording, %1 seconds left").arg(essbRecClock.left)
                                     : qsTr("Record into %1").arg(String.fromCharCode(65 + Engine.essbTarget))
                    contentItem: Text {
                        text: Engine.essbRadioSaving ? qsTr("Saving…")
                              : Engine.essbRecording
                              ? "\u25A0 " + qsTr("%1 s").arg(essbRecClock.left)
                              : "<font color='" + Theme.transmit + "'>\u25CF</font> " + qsTr("Rec")
                        textFormat: Text.StyledText
                        font: essbRecButton.font
                        color: essbRecButton.checked ? essbRecButton.textOn : Theme.buttonText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: Engine.essbRecord()
                }
                Repeater {
                    model: Engine.essbSlots
                    delegate: AppButton {
                        id: slotButton
                        required property var modelData
                        readonly property bool playing: Engine.essbPlaying === modelData.index
                        readonly property bool target: Engine.essbTarget === modelData.index
                        objectName: "essbSlot" + modelData.letter
                        Layout.preferredWidth: 1
                        Layout.fillWidth: true
                        implicitHeight: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        checked: playing
                        enabled: !Engine.essbRecording || !target
                        Accessible.name: (modelData.has
                                          ? qsTr("Recording %1, %2 seconds").arg(modelData.name.length > 0 ? modelData.name : modelData.letter).arg(modelData.seconds)
                                          : qsTr("Recording %1, empty").arg(modelData.letter))
                                         + (target ? qsTr(", Rec records here") : "")
                                         + (playing ? qsTr(", playing") : "")
                        contentItem: Column {
                            anchors.centerIn: parent
                            spacing: -2
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                textFormat: Text.StyledText
                                text: (slotButton.playing ? "\u25B6 " : "")
                                      + (slotButton.target ? "<font color='" + Theme.transmit + "'>\u25CF</font> " : "")
                                      + slotButton.modelData.letter
                                font.pixelSize: Theme.buttonFont
                                font.bold: true
                                color: slotButton.checked ? slotButton.textOn : Theme.buttonText
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: Math.min(implicitWidth, slotButton.width - 4)
                                elide: Text.ElideRight
                                text: !slotButton.modelData.has ? qsTr("empty")
                                      : slotButton.modelData.name.length > 0 ? slotButton.modelData.name
                                      : qsTr("%1 s").arg(slotButton.modelData.seconds)
                                font.pixelSize: Math.round(Theme.buttonFont * 0.85)
                                color: slotButton.checked ? slotButton.textOn : Theme.textDim
                            }
                        }
                        onClicked: Engine.essbTap(modelData.index)
                        onPressAndHold: if (modelData.has) essbSlotMenu.openFor(modelData)
                    }
                }
            }
            RowLayout {
                // A recording of the radio's microphone plays as recorded.
                visible: !Engine.essbRadioSource
                Layout.fillWidth: true
                spacing: 4
                AppButton {
                    objectName: "essbAsRecorded"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: Theme.touchTarget
                    focusPolicy: Qt.NoFocus
                    text: qsTr("As recorded")
                    checked: !Engine.essbPlayCurrent
                    onClicked: Engine.essbPlayCurrent = false
                }
                AppButton {
                    objectName: "essbCurrentSettings"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: Theme.touchTarget
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Current settings")
                    checked: Engine.essbPlayCurrent
                    onClicked: Engine.essbPlayCurrent = true
                }
                // Roadmap 489 (Joe Word N9VX): the recordings saved from A-D.
                AppButton {
                    objectName: "essbSavedButton"
                    Layout.preferredWidth: implicitWidth
                    implicitHeight: Theme.touchTarget
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Saved %1").arg(Engine.essbSaved.length)
                    onClicked: essbSavedList.open()
                }
            }
            EssbSlotMenu { id: essbSlotMenu }
            Popup {
                id: essbSavedList
                objectName: "essbSavedList"
                parent: Overlay.overlay
                anchors.centerIn: parent
                width: Math.min(420, Theme.windowWidth - 2 * Theme.spacing)
                modal: true
                padding: Theme.spacing
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.surfaceRaised; RealPaint {} }
                contentItem: ColumnLayout {
                    spacing: Theme.spacing / 2
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Saved recordings"); color: Theme.text; font.pixelSize: Theme.px(18); font.bold: true; Layout.fillWidth: true }
                        AppButton { text: qsTr("Close"); focusPolicy: Qt.NoFocus; onClicked: essbSavedList.close() }
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(savedColumn.implicitHeight, Theme.windowHeight * 0.55)
                        contentHeight: savedColumn.implicitHeight
                        clip: true
                        ColumnLayout {
                            id: savedColumn
                            width: parent.width
                            spacing: Theme.spacing / 2
                            Repeater {
                                model: Engine.essbSaved
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 4
                                    AppButton {
                                        objectName: "essbSavedPlay_" + modelData.id
                                        text: Engine.essbSavedPlaying === modelData.id ? "\u25A0" : "\u25B6"
                                        Accessible.name: (Engine.essbSavedPlaying === modelData.id ? qsTr("Stop %1") : qsTr("Play %1")).arg(modelData.name)
                                        implicitHeight: Theme.touchTarget
                                        Layout.preferredWidth: Theme.touchTarget
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.essbPlaySaved(modelData.id)
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 0
                                        Label { text: modelData.name; color: Theme.text; font.pixelSize: Theme.px(15); elide: Text.ElideRight; Layout.fillWidth: true }
                                        Label { text: modelData.date + " · " + qsTr("%1 s").arg(modelData.seconds); color: Theme.textDim; font.pixelSize: Theme.px(12) }
                                    }
                                    AppButton {
                                        text: qsTr("Send")
                                        Accessible.name: qsTr("Send %1 (WAV)").arg(modelData.name)
                                        implicitHeight: Theme.touchTarget
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.essbShareSaved(modelData.id)
                                    }
                                    AppButton {
                                        text: "\u2715"
                                        Accessible.name: qsTr("Delete %1").arg(modelData.name)
                                        implicitHeight: Theme.touchTarget
                                        Layout.preferredWidth: Theme.touchTarget
                                        focusPolicy: Qt.NoFocus
                                        onClicked: Engine.essbDeleteSaved(modelData.id)
                                    }
                                }
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: Engine.essbSaved.length === 0
                              ? qsTr("Nothing saved yet. A press and hold on A to D, then Save to Saved recordings, keeps that recording here under its name.")
                              : qsTr("A press and hold on A to D, then Save to Saved recordings, keeps that recording here under its name. ▶ plays it as recorded; Send shares the file (WAV).")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(12)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.gate
            ChainSlider { title: qsTr("Gate"); toggleKey: "gateOn"; key: "gateThreshold"; from: -80; to: 0 }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.eq
            RowLayout {
                Layout.fillWidth: true
                AppButton {
                    objectName: "essb_eqOn"
                    text: qsTr("EQ")
                    checked: !!Engine.txChain.eqOn
                    Layout.preferredWidth: 64
                    Accessible.description: qsTr("Hold for help and the defaults")
                    onClicked: Engine.setTxChain("eqOn", !checked)
                    onPressAndHold: essb.openHelp("stage:eq")
                }
                Label {
                    text: qsTr("Low cut"); color: Theme.textDim; font.pixelSize: Theme.px(13); opacity: Engine.txChain.eqOn ? 1 : 0.45
                    Layout.fillHeight: true
                    verticalAlignment: Text.AlignVCenter
                    Accessible.role: Accessible.Button
                    objectName: "essbName_lowCut"
                    Accessible.name: qsTr("%1: help").arg(qsTr("Low cut"))
                    Accessible.onPressAction: essb.openHelp("lowCut")
                    TapHandler { onLongPressed: essb.openHelp("lowCut") }
                }
                Repeater {
                    model: [0, 100, 150, 200, 300]
                    delegate: AppButton {
                        required property int modelData
                        opacity: Engine.txChain.eqOn ? 1 : 0.45
                        Accessible.name: qsTr("%1: %2").arg(qsTr("Low cut")).arg(modelData === 0 ? text : qsTr("%1 Hz").arg(modelData))
                        text: modelData === 0 ? qsTr("Off") : modelData
                        checked: (Engine.txChain.lowCut || 0) === modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        leftPadding: 2
                        rightPadding: 2
                        onClicked: Engine.setTxChain("lowCut", modelData)
                    }
                }
            }
            ChainSlider { title: qsTr("Bass"); spokenTitle: qsTr("EQ bass"); key: "bass"; stageKey: "eqOn"; from: -12; to: 12 }
            ChainSlider { title: qsTr("Presence"); key: "presence"; stageKey: "eqOn"; from: -12; to: 12 }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.comp
            ChainSlider { title: qsTr("Comp"); toggleKey: "compOn"; key: "compThreshold"; from: -60; to: 0 }
            RowLayout {
                Layout.fillWidth: true
                opacity: Engine.txChain.compOn ? 1 : 0.45
                Label {
                    text: qsTr("Ratio"); color: Theme.textDim; font.pixelSize: Theme.px(13); Layout.preferredWidth: Theme.px(64)
                    Layout.fillHeight: true
                    verticalAlignment: Text.AlignVCenter
                    Accessible.role: Accessible.Button
                    objectName: "essbName_compRatio"
                    Accessible.name: qsTr("%1: help").arg(qsTr("Ratio"))
                    Accessible.onPressAction: essb.openHelp("compRatio")
                    TapHandler { onLongPressed: essb.openHelp("compRatio") }
                }
                Repeater {
                    model: [2, 3, 4, 8]
                    delegate: AppButton {
                        required property int modelData
                        // "2:1" read as a time or "2 colon 1": "Ratio: 2 to 1".
                        Accessible.name: qsTr("%1: %2").arg(qsTr("Ratio")).arg(qsTr("%1 to 1").arg(modelData))
                        text: modelData + ":1"
                        checked: Math.round(Engine.txChain.compRatio || 0) === modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        onClicked: Engine.setTxChain("compRatio", modelData)
                    }
                }
                // The compressor's work while on the air.
                Label {
                    text: Engine.radioTransmitting && Engine.txChain.compOn
                          ? Engine.compReductionDb.toFixed(0) + " dB" : ""
                    color: Theme.warning
                    font.pixelSize: Theme.px(13)
                    Layout.preferredWidth: Theme.px(52)
                    horizontalAlignment: Text.AlignRight
                }
            }
            ChainSlider { title: qsTr("Makeup"); key: "compMakeup"; stageKey: "compOn"; from: 0; to: 18 }
        }
        // The desktop's other stages: off until turned on.
        StageBox {
            visible: essb.acts
            name: essb.stageNames.deess
            ChainSlider { title: qsTr("De-ess"); toggleKey: "deessOn"; key: "deessThreshold"; from: -60; to: 0 }
            ChainChoice { title: qsTr("Band"); key: "deessFreq"; stageKey: "deessOn"; values: [4000, 5000, 6000, 7000]; labels: ["4k", "5k", "6k", "7k"] }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.tube
            ChainSlider { title: qsTr("Tube"); toggleKey: "tubeOn"; key: "tubeDrive"; from: 0; to: 24 }
            ChainChoice { title: qsTr("Model"); key: "tubeModel"; stageKey: "tubeOn"; values: [0, 1, 2]; labels: ["A", "B", "C"] }
            ChainSlider { title: qsTr("Mix"); key: "tubeMix"; stageKey: "tubeOn"; from: 0; to: 100; unit: " %" }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.exc
            ChainSlider { title: qsTr("EVO"); toggleKey: "excOn"; key: "excAir"; from: 0; to: 24 }
            ChainSlider { title: qsTr("Bass"); spokenTitle: qsTr("EVO bass"); key: "excBass"; stageKey: "excOn"; from: 0; to: 24 }
            ChainChoice { title: qsTr("Mode"); key: "excMode"; stageKey: "excOn"; values: [0, 1]; labels: [qsTr("Even"), qsTr("Odd")] }
        }
        // Delay W2IHY EQ plus (Ian Gilchrist VK1HF): the EQplus's DELAY,
        // LEVEL and 1 / OFF / 2, and its anti-aliasing filter on the echo.
        StageBox {
            visible: essb.acts
            name: essb.stageNames.delay
            ChainSlider { title: qsTr("Delay"); spokenTitle: qsTr("Delay W2IHY EQ plus"); toggleKey: "delayOn"; key: "delayTime"; from: 0; to: 80; unit: " ms" }
            ChainSlider { title: qsTr("Level"); spokenTitle: qsTr("Delay level"); key: "delayLevel"; stageKey: "delayOn"; from: 0; to: 100; unit: " %" }
            ChainChoice { title: qsTr("Effect"); key: "delayMode"; stageKey: "delayOn"; values: [1, 0, 2]; labels: ["1", qsTr("OFF"), "2"] }
            ChainSlider { title: qsTr("Filter"); spokenTitle: qsTr("Delay filter"); key: "delayFilter"; stageKey: "delayOn"; from: 1500; to: 8000; step: 100; unit: " Hz" }
        }
        StageBox {
            visible: essb.acts
            name: essb.stageNames.reverb
            ChainSlider { title: qsTr("Reverb"); toggleKey: "reverbOn"; key: "reverbMix"; from: 0; to: 100; unit: " %" }
            ChainSlider { title: qsTr("Decay"); key: "reverbDecay"; stageKey: "reverbOn"; from: 0.3; to: 5; step: 0.1; unit: " s"; decimals: 1 }
        }
        // The order the stages run in, and a way to change it.
        RowLayout {
            visible: essb.acts
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Order: %1").arg((Engine.txChain.order || []).map(k => essb.stageNames[k] || k).join(" › "))
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            AppButton {
                objectName: "essbOrder"
                text: qsTr("Change")
                focusPolicy: Qt.NoFocus
                onClicked: orderPanel.open()
            }
            // Roadmap 473 (Ian Gilchrist VK1HF, PR #29): the whole way to the
            // air, in the row that already speaks of the chain (no row more).
            AppButton {
                objectName: "essbShowChain"
                text: qsTr("Chain…")
                // As wide as its word (the Change beside it is too): never cut.
                Layout.preferredWidth: Math.max(Theme.buttonWidth, implicitWidth)
                Accessible.name: qsTr("Show the whole TX audio chain")
                focusPolicy: Qt.NoFocus
                onClicked: essbChainView.open()
            }
        }
    }

    // The whole way to the air, this device's stages and the radio's, and
    // where MON is taken (473; opened from the Order row's Chain…).
    TxChainView { id: essbChainView }

    // The chain's order: each stage with ▲ / ▼ (the desktop drags its boxes).
    Popup {
        id: orderPanel
        objectName: "essbOrderPanel"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        dim: false
        padding: Theme.spacing
        width: Math.min(360, Theme.windowWidth - 2 * Theme.spacing)
        background: Rectangle { color: Theme.surface; border.color: Theme.surfaceRaised; radius: Theme.radius; RealPaint {} }
        function move(index, by) {
            const order = (Engine.txChain.order || []).slice()
            const to = index + by
            if (to < 0 || to >= order.length) return
            const k = order[index]
            order[index] = order[to]
            order[to] = k
            Engine.setTxChain("order", order)
        }
        contentItem: PanelContent {
            title: qsTr("Order")
            panel: orderPanel
            Label {
                Layout.fillWidth: true
                text: qsTr("The microphone goes through the stages from the top down; a stage that is off is passed by.")
                color: Theme.textDim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.Wrap
            }
            Repeater {
                model: Engine.txChain.order || []
                delegate: RowLayout {
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    Label {
                        text: (index + 1) + ".  " + (essb.stageNames[modelData] || modelData)
                              + (Engine.txChain[modelData + "On"] ? "" : qsTr("  (off)"))
                        color: Engine.txChain[modelData + "On"] ? Theme.text : Theme.textDim
                        font.pixelSize: Theme.px(16)
                        Layout.fillWidth: true
                    }
                    AppButton {
                        objectName: "essbUp_" + modelData
                        text: "▲"
                        enabled: index > 0
                        Layout.preferredWidth: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        Accessible.name: qsTr("Move %1 up").arg(essb.stageNames[modelData] || modelData)
                        onClicked: orderPanel.move(index, -1)
                    }
                    AppButton {
                        objectName: "essbDown_" + modelData
                        text: "▼"
                        enabled: index + 1 < (Engine.txChain.order || []).length
                        Layout.preferredWidth: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        Accessible.name: qsTr("Move %1 down").arg(essb.stageNames[modelData] || modelData)
                        onClicked: orderPanel.move(index, 1)
                    }
                }
            }
        }
    }

    // While this tab shows and the app is in front, the microphone stays
    // open so the Mic meter moves while the gate and compressor are set (as
    // on the TX tab).
    readonly property bool micCheckShown: visible && acts && Qt.application.state === Qt.ApplicationActive
    onMicCheckShownChanged: Engine.holdMicCheck(essb, micCheckShown)
    Component.onCompleted: Engine.holdMicCheck(essb, micCheckShown)
    Component.onDestruction: Engine.holdMicCheck(essb, false)
}
