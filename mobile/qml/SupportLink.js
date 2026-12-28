.pragma library

// The support page's address with the app's state after the # (the user,
// 2026-12-28: the bot could not know that PTT was away because of DIGU).
// A browser does not send that part when it opens the page: the page shows
// it as a line the visitor can take away, and it goes along only with a
// question. Never a call, an address, a frequency or a serial number.
// What is at its default is left out, so that the line stays short.
function url(engine, log, page, phone) {
    const s = {}
    const say = (key, value, usual) => { if (value !== usual) s[key] = value }
    const on = (v) => v ? "on" : "off"
    const build = /\((\d+)\)/.exec(engine.appVersion)
    if (build) s.build = build[1]
    s.platform = log.deviceKind
    s.link = !engine.connected ? "none" : engine.remoteSession ? "smartlink" : "local"
    if (engine.connected) {
        // The model only, never the radio's name.
        if (/^(FLEX|AU)-[0-9]{3,4}[A-Z]{0,2}$/.test(engine.radioModelText)) s.radio = engine.radioModelText
        s.mode = engine.mode
        const tx = engine.slices.find(v => v.tx)
        if (tx && tx.mode) say("txmode", tx.mode, engine.mode)
        const data = ["DIGU", "DIGL"].indexOf(s.txmode || s.mode) >= 0
        say("rade", on(engine.rade), data ? "" : "off")
        say("ftx", on(engine.digiRunning), "off")
        say("cwdecoder", on(engine.cwDecoderEnabled), "off")
        say("page", engine.bigButtons ? "big" : page, phone ? "phone" : "classic")
        if (phone) say("ptt", String(engine.pttPlace).toLowerCase(), "right")
        say("mic", engine.usingDeviceMicrophone ? "device" : "radio", "device")
        say("vox", on((engine.phone || {}).voxOn), "off")
        say("mute", on(engine.muted), "off")
        say("lock", on(engine.locked), "off")
        say("spots", on(engine.showSpots), "on")
        say("tx", engine.txLock ? "off" : "ok", "ok")
    }
    say("look", engine.realLook ? "real" : "simple", "simple")
    say("output", String(engine.audioOutput).toLowerCase(), "auto")
    say("cluster", on((engine.dxCluster || {}).state === "connected"), "off")
    const alerts = engine.spotAlertSettings || {}
    say("alerts", !alerts.active ? "off" : alerts.notify === "closed" ? "closed" : "open", "off")
    return "https://oksasdr.oksa.fi/support/#" + Object.keys(s).map(k => k + "=" + encodeURIComponent(s[k])).join("&")
}
