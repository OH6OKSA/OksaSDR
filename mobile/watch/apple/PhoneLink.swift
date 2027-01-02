// The watch's side of the link: the same small messages as on Wear OS (they
// are listed in WatchTalk.h of the iPhone's app), over WatchConnectivity.
// A message from the watch wakes the iPhone's app behind other apps; the
// iPhone's reach the watch only while this app is in view.
//
// Nothing goes on transmitting unless this app is on the watch's screen. Hold
// to talk ends as soon as the app is not active. An over tapped on goes on when
// the wrist goes down, as long as the dimmed screen still shows it (Always On)
// and the system lets the app run: it does while the app records, that is when
// one talks into the watch; with another microphone it may put the app to sleep,
// and the iPhone lets the radio go when it has heard nothing for a second and a half.
import Foundation
import SwiftUI
import WatchConnectivity
import WatchKit

struct RadioState {
    var connected = false, radio = "", hz = 0, mode = "", band = "", s = "", dbm = -127.0, mute = false, tx = false
    var n: Int64 = 0, over: Int64 = 0, mine = false, mic = "", why = "", tap = false, left = -1, late = 0, ear = false, txHz = 0, watts = 0.0, swr = 0.0
    var bands: [String] = [], modes: [String] = []
    init() {}
    init(_ m: [String: Any]) {
        connected = m["connected"] as? Bool ?? false
        radio = m["radio"] as? String ?? ""
        hz = (m["hz"] as? NSNumber)?.intValue ?? 0
        mode = m["mode"] as? String ?? ""
        band = m["band"] as? String ?? ""
        s = m["s"] as? String ?? ""
        dbm = (m["dbm"] as? NSNumber)?.doubleValue ?? -127
        mute = m["mute"] as? Bool ?? false
        tx = m["tx"] as? Bool ?? false
        n = (m["n"] as? NSNumber)?.int64Value ?? 0
        over = (m["over"] as? NSNumber)?.int64Value ?? 0
        mine = m["mine"] as? Bool ?? false
        mic = m["mic"] as? String ?? ""
        why = m["why"] as? String ?? ""
        tap = m["tap"] as? Bool ?? false
        left = (m["left"] as? NSNumber)?.intValue ?? -1
        ear = m["ear"] as? Bool ?? false
        late = (m["late"] as? NSNumber)?.intValue ?? 0
        txHz = (m["txhz"] as? NSNumber)?.intValue ?? 0
        watts = (m["w"] as? NSNumber)?.doubleValue ?? 0
        swr = (m["swr"] as? NSNumber)?.doubleValue ?? 0
        bands = m["bands"] as? [String] ?? []
        modes = m["modes"] as? [String] ?? []
    }
}

@MainActor
final class PhoneLink: NSObject, ObservableObject {
    @Published private(set) var state = RadioState()
    @Published private(set) var phoneThere = false
    @Published private(set) var quiet = false       // nothing heard for a second and a half
    @Published private(set) var resting = false     // the wrist turned away, or just back and nothing heard yet
    @Published private(set) var held = false        // PTT, by the finger or a tap; on the air is state.tx, the radio's word
    @Published private(set) var locked = false      // by a tap: the next touch anywhere ends it
    @Published private(set) var dim = false         // the wrist is down, the over tapped on goes on
    @Published private(set) var note = ""           // the watch's own words in the PTT area
    @Published private(set) var onAirSince: Date?
    @Published var showBands = false                // pictures of the lists, in the simulator
    @Published var showModes = false
    @Published var hz = 0                           // shown: the crown is ahead of the iPhone
    private var turnedAt = Date.distantPast, noteAt = Date.distantPast
    private var heardAt: Date?
    private var timer: Timer?
    private var hereAt = Date.distantPast
    private var live = false, startedAt = Date.distantPast
    private var active = false, reduced = false     // the app is; the screen's light is
    private var lookedAt = Date()
    private var tuneWaiting = false
    private var beats: Timer?
    private let voice = VoiceSender()
    private nonisolated let ear = Ear()             // the radio's sound from this watch
    private var voiceRun = 0                        // which press the microphone runs for
    private var ending: Int64 = -1                  // the over whose last words are still on their way
    fileprivate lazy var talk = Talk { [weak self] on, over, seen, tap in
        var m: [String: Any] = ["ptt": on, "over": over]
        if on { m["seen"] = seen }
        if tap > 0 { m["tap"] = tap }
        self?.send(m)
    }

    override init() {
        super.init()
        guard WCSession.isSupported() else { return }
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    // MARK: in view or not

    func follow(active now: Bool) {
        active = now
        follow()
    }

    func follow(reduced now: Bool) {
        reduced = now
        follow()
    }

    private func follow() {
        dim = reduced && (talk.locked || live && state.ear)
        if active || dim {
            if !live { start() } else if active { here() }
            if !active, talk.held, !talk.locked { release() }       // a finger's PTT ends with the app's turn
        } else if live, talk.locked {
            // The wrist went down, or something else came in front? The system
            // tells of the dimmed screen a moment after the other.
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [weak self] in
                if let self, self.live, !self.active, !self.reduced { self.leave() }
            }
        } else if live {
            leave()
        }
    }

    // Behind another app the radio's sound may go on, as a music app's does; PTT may not.
    private func leave() {
        guard state.ear, !quiet else { return stop() }
        if talk.held { release() }
    }

    private func hear() {
        let mic = state.mic == "watch" && (talk.held || state.mine)     // it needs the audio session for itself
        ear.want(!live || quiet || mic || !state.ear ? .off : talk.held || state.tx ? .silent : .play)
    }

    private func start() {
        live = true
        startedAt = Date()
        lookedAt = startedAt
        noteAt = startedAt              // why an over ended in the dark is still to be read
#if targetEnvironment(simulator)
        if let show = UserDefaults.standard.string(forKey: "demo") { return demo(show) }
#endif
        timer?.invalidate()
        timer = every(0.25) { $0.look() }
        here()
    }

    private func stop() {
        release()
        live = false
        dim = false
        resting = state.connected
        endVoice()
        talk.linkGone(at: PhoneLink.ms())
        show()
        beats?.invalidate()
        timer?.invalidate()
        timer = nil
        heardAt = nil
        quiet = false
    }

    // A timer that goes on while a finger is on the screen.
    private func every(_ seconds: TimeInterval, _ what: @escaping @MainActor (PhoneLink) -> Void) -> Timer {
        let t = Timer(timeInterval: seconds, repeats: true) { [weak self] _ in
            MainActor.assumeIsolated { if let self { what(self) } }
        }
        RunLoop.main.add(t, forMode: .common)
        return t
    }

    // From another thread, in the order it came (tasks promise no order).
    nonisolated private static func inTurn(_ what: @escaping @MainActor () -> Void) {
        DispatchQueue.main.async { MainActor.assumeIsolated(what) }
    }

    private func here() {
        hereAt = Date()
        send(["here": true])
    }

    private func look() {
        let now = Date(), slept = now.timeIntervalSince(lookedAt) > 1.5
        lookedAt = now
        if now.timeIntervalSince(hereAt) >= 2, !talk.held { here() }     // "held" says it too
        if state.ear, !talk.held {
            ear.ask { [weak self] came in
                PhoneLink.inTurn {
                    guard let self, self.live, !self.talk.held else { return }
                    self.hereAt = Date()
                    self.send(["here": true, "ear": came])
                }
            }
        }
        if slept, talk.locked {         // the system had stopped this app: the iPhone has heard nothing
            WKInterfaceDevice.current().play(.failure)
            talk.release(at: PhoneLink.ms())
            cut("The watch put OksaSDR to sleep: the transmission ended.")
            return
        }
        if !note.isEmpty, !quiet, now.timeIntervalSince(noteAt) > 6 { note = "" }
        if resting, now.timeIntervalSince(startedAt) > 3 {      // what was last heard is no longer true
            resting = false
            state = RadioState()
        }
        guard let heardAt else { return }
        let silent = now.timeIntervalSince(heardAt)
        if silent > 6 {
            self.heardAt = nil
            quiet = false
            state = RadioState()
            show()
            if !active { follow() }
        } else if silent > 1.5, !quiet {
            quiet = true
            if talk.held {
                WKInterfaceDevice.current().play(.failure)
                cut("Link lost: the iPhone ended the transmission.")
            } else {
                talk.linkGone(at: PhoneLink.ms())
                hear()
                if !active { follow() }
            }
        }
    }

    /// The over ended by something else than the finger or the tap.
    private func cut(_ why: String) {
        if !why.isEmpty { say(why) }
        talk.linkGone(at: PhoneLink.ms())
        endVoice()
        show()
        follow()            // in the dark the over was all that kept the link
    }

    private func show() {
        held = talk.held
        locked = talk.locked
        dim = reduced && (locked || live && state.ear)
        hear()
    }

    private func say(_ words: String) {
        note = words
        noteAt = Date()
    }

    func send(_ message: [String: Any]) {
        let session = WCSession.default
        phoneThere = session.activationState == .activated && session.isReachable
        guard phoneThere else { return }
        session.sendMessage(message, replyHandler: nil) { [weak self] _ in
            Task { @MainActor in self?.phoneThere = false }
        }
    }

    // MARK: PTT

    // A clock that goes on while the watch sleeps.
    private static let zero = ContinuousClock.now
    private static func ms() -> Int64 { Int64((ContinuousClock.now - zero) / .milliseconds(1)) }

    /// Hold to talk: the finger is down.
    func press() {
        guard mayTalk() else { return }
        talk.press(at: PhoneLink.ms())
        begun()
    }

    /// Tap on / off.
    func tap() {
        guard !talk.locked else { return release() }
        guard mayTalk(), talk.tap(at: PhoneLink.ms()) else { return }
        begun()
    }

    /// A touch anywhere while an over tapped on goes on.
    func endTapped() {
        guard talk.locked else { return }
        WKInterfaceDevice.current().play(.click)
        release()
        follow()
    }

    private func mayTalk() -> Bool {
        // Dimmed or behind, the app is there only for the sound: nothing begins then.
        guard active, !quiet, state.over > 0, !state.tx || state.mine else { return false }
        if state.mic == "watch", !VoiceSender.allowed() {
            say("Allow the microphone, then try again.")
            VoiceSender.ask()
            return false
        }
        return true
    }

    private func begun() {
        note = ""
        show()
        WKInterfaceDevice.current().play(.click)
        if state.mic == "watch" {
            voiceRun += 1
            ending = -1
            voice.start { [weak self] block in
                PhoneLink.inTurn {
                    guard let self else { return }
                    let over = self.talk.over >= 0 ? self.talk.over : self.ending
                    // One message at a time crosses the link, in order: when it lags,
                    // the voice makes way for "held" until it has caught up.
                    guard over >= 0, self.state.late < 650 || !self.talk.held else { return }
                    var m: [String: Any] = ["voice": block, "over": over]
                    if let seen = self.talk.carried(at: PhoneLink.ms()) { m["seen"] = seen }
                    self.send(m)
                }
            }
        }
        beats?.invalidate()
        beats = every(0.05) {
            let on = $0.talk.locked
            $0.talk.beat(at: PhoneLink.ms())
            if on, !$0.talk.locked {
                WKInterfaceDevice.current().play(.failure)
                $0.cut("The iPhone did not answer. Tap again.")
            }
            if !$0.talk.busy { $0.beats?.invalidate() }
        }
    }

    func release() {
        // The microphone's blocks are 100 ms long: the one that holds the last
        // words comes after the finger has risen. The iPhone waits for it.
        ending = talk.over
        let run = voiceRun
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) { [weak self] in
            if let self, self.voiceRun == run { self.endVoice() }
        }
        talk.release(at: PhoneLink.ms())
        show()
    }

    private func endVoice() {
        voice.stop()
        ending = -1
    }

    // MARK: the crown

    // At most ten messages a second, however fast the crown turns.
    func tune(steps: Int, of step: Int) {
        guard state.connected, !state.tx, !quiet, !held, steps != 0 else { return }
        hz = hz / step * step + steps * step
        turnedAt = Date()
        guard !tuneWaiting else { return }
        tuneWaiting = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.1) { [weak self] in
            guard let self else { return }
            self.tuneWaiting = false
            self.send(["hz": self.hz])
        }
    }

    // MARK: the iPhone's state

    private func take(_ message: [String: Any]) {
        guard live else { return }          // on its way when the wrist turned
        resting = false
        heardAt = Date()
        phoneThere = true
        quiet = false
        // The iPhone sends the lists first and after a change, not every time.
        var now = RadioState(message)
        if now.bands.isEmpty { now.bands = state.bands }
        if now.modes.isEmpty { now.modes = state.modes }
        let before = state, wasHeld = talk.held
        state = now
        talk.state(n: now.n, over: now.over, has: now.mine, at: PhoneLink.ms())
        show()
        if !active, before.ear, !now.ear, !talk.locked { follow() }     // the sound was all that kept the link
        if talk.held, now.left >= 0, before.left < 0 || (before.left > 10 && now.left <= 10) {
            WKInterfaceDevice.current().play(.notification)     // half a minute and ten seconds before the time limit
        }
        let onAir = now.tx && now.mine
        if onAir, onAirSince == nil {
            onAirSince = Date()
            WKInterfaceDevice.current().play(.start)
        } else if !onAir {
            onAirSince = nil
        }
        if Date().timeIntervalSince(turnedAt) > 0.7 { hz = state.hz }
        if wasHeld, !talk.held {                    // refused, or ended without the finger
            endVoice()
            if before.tx { WKInterfaceDevice.current().play(.failure) }
            if reduced { say(now.why) }             // kept for when the watch is looked at
            follow()
        }
    }
}

#if targetEnvironment(simulator)
// A made-up radio for the pictures: launched with "-demo onair" and the like (.github/workflows/mobile-watch.yml).
extension PhoneLink {
    func demo(_ show: String) {
        var m: [String: Any] = ["connected": true, "radio": "FLEX-6600M", "hz": 14_250_000, "mode": "USB", "band": "20m", "s": "S7", "dbm": -85.0, "mute": false,
                                "tx": false, "n": 1, "mic": "phone",
                                "bands": ["160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m"],
                                "modes": ["LSB", "USB", "CW", "AM", "SAM", "FM", "NFM", "DIGL", "DIGU", "RTTY"]]
        if show != "pttoff" { m["over"] = 7 }
        if show == "nophone" { return }
        if show == "onair" || show == "phoneair" { m.merge(["tx": true, "mine": show == "onair", "w": 48.0, "swr": 1.2]) { $1 } }
        if show == "refused" { m["why"] = "This radio is receive-only." }
        if show == "taplimit" { m["why"] = "The transmission ended after 3 minutes." }
        if show == "strong" { m.merge(["s": "S9+30", "dbm": -43.0]) { $1 } }
        if show.hasPrefix("tap") { m["tap"] = true }
        if show == "tapwarn" { m["left"] = 28 }
        if show == "taponair" || show == "tapwarn" || show == "tapdim" { m.merge(["tx": true, "mine": true, "w": 48.0, "swr": 1.2]) { $1 } }
        take(m)
        if show == "keying" { talk.press(at: PhoneLink.ms()); held = true }
        if show == "onair" { onAirSince = Date().addingTimeInterval(-12) }
        if show == "taponair" || show == "tapwarn" || show == "tapdim" {
            talk.tap(at: PhoneLink.ms())
            onAirSince = Date().addingTimeInterval(show == "tapwarn" ? -152 : -72)
            self.show()
            dim = show == "tapdim"
        }
        if show == "lost" { quiet = true }
        if show == "bands" { showBands = true }
        if show == "modes" { showModes = true }
        if show == "tapstill" { cut("The iPhone did not answer. Tap again.") }
    }
}
#endif

extension PhoneLink: WCSessionDelegate {
    nonisolated func session(_ session: WCSession, activationDidCompleteWith state: WCSessionActivationState, error: Error?) {
        Task { @MainActor in self.here() }
    }
    nonisolated func sessionReachabilityDidChange(_ session: WCSession) {
        Task { @MainActor in self.here() }
    }
    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any]) {
        if let piece = message["sound"] as? Data {
            return ear.take((message["k"] as? NSNumber)?.int64Value ?? 1, piece)
        }
        PhoneLink.inTurn { self.take(message) }
    }
}
