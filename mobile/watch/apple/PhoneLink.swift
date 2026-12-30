// The watch's side of the link: the same small messages as on Wear OS (they
// are listed in WatchTalk.h of the iPhone's app), over WatchConnectivity.
// A message from the watch wakes the iPhone's app behind other apps; the
// iPhone's reach the watch only while this app is in view.
import Foundation
import SwiftUI
import WatchConnectivity
import WatchKit

struct RadioState {
    var connected = false, radio = "", hz = 0, mode = "", band = "", s = "", dbm = -127.0, mute = false, tx = false
    var n: Int64 = 0, over: Int64 = 0, mine = false, mic = "", why = "", txHz = 0, watts = 0.0, swr = 0.0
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
    @Published private(set) var held = false        // PTT, by the finger; on the air is state.tx, the radio's word
    @Published private(set) var note = ""           // the watch's own words in the PTT area
    @Published private(set) var onAirSince: Date?
    @Published var showBands = false                // a picture of the list, in the simulator
    @Published var hz = 0                           // shown: the crown is ahead of the iPhone
    private var turnedAt = Date.distantPast, noteAt = Date.distantPast
    private var heardAt: Date?
    private var timer: Timer?
    private var hereAt = Date.distantPast
    private var live = false, startedAt = Date.distantPast
    private var tuneWaiting = false
    private var beats: Timer?
    private let voice = VoiceSender()
    private var voiceRun = 0                        // which press the microphone runs for
    private var ending: Int64 = -1                  // the over whose last words are still on their way
    fileprivate lazy var talk = Talk { [weak self] held, over, seen in
        self?.send(held ? ["ptt": true, "over": over, "seen": seen] : ["ptt": false, "over": over])
    }

    override init() {
        super.init()
        guard WCSession.isSupported() else { return }
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    func start() {
        live = true
        startedAt = Date()
#if targetEnvironment(simulator)
        if let show = UserDefaults.standard.string(forKey: "demo") { return demo(show) }
#endif
        timer?.invalidate()
        timer = every(0.25) { $0.look() }
        here()
    }

    func stop() {
        release()
        live = false
        resting = state.connected
        endVoice()
        talk.linkGone()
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
        let now = Date()
        if now.timeIntervalSince(hereAt) >= 2 { here() }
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
        } else if silent > 1.5, !quiet {
            quiet = true
            if talk.held {
                say("Link lost: the iPhone ended the transmission.")
                WKInterfaceDevice.current().play(.failure)
            }
            talk.linkGone()
            endVoice()
            held = false
        }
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

    private static func ms() -> Int64 { Int64(ProcessInfo.processInfo.systemUptime * 1000) }

    func press() {
        guard !quiet, state.over > 0, !state.tx || state.mine else { return }
        if state.mic == "watch", !VoiceSender.allowed() {
            say("Allow the microphone, then hold again.")
            VoiceSender.ask()
            return
        }
        note = ""
        talk.press(at: PhoneLink.ms())
        held = talk.held
        WKInterfaceDevice.current().play(.click)
        if state.mic == "watch" {
            voiceRun += 1
            ending = -1
            voice.start { [weak self] block in
                PhoneLink.inTurn {
                    guard let self else { return }
                    let over = self.talk.over >= 0 ? self.talk.over : self.ending
                    if over >= 0 { self.send(["voice": block.base64EncodedString(), "over": over]) }
                }
            }
        }
        beats?.invalidate()
        beats = every(0.05) {
            $0.talk.beat(at: PhoneLink.ms())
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
        held = false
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
        talk.state(n: now.n, over: now.over, at: PhoneLink.ms())
        held = talk.held
        let onAir = now.tx && now.mine
        if onAir, onAirSince == nil {
            onAirSince = Date()
            WKInterfaceDevice.current().play(.start)
        } else if !onAir {
            onAirSince = nil
        }
        if wasHeld, !talk.held {                    // refused, or ended without the finger
            endVoice()
            if before.tx { WKInterfaceDevice.current().play(.failure) }
        }
        if Date().timeIntervalSince(turnedAt) > 0.7 { hz = state.hz }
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
        take(m)
        if show == "keying" { talk.press(at: PhoneLink.ms()); held = true }
        if show == "onair" { onAirSince = Date().addingTimeInterval(-12) }
        if show == "lost" { quiet = true }
        if show == "bands" { showBands = true }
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
        PhoneLink.inTurn { self.take(message) }
    }
}
