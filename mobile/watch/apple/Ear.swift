// The radio's sound from the watch's own speaker (roadmap 531), when the
// iPhone's Setup says Listen on: Watch. The iPhone keeps its own speaker
// silent as long as this says that it plays (ask, four times a second).
//
// Apple: a session of the long-form kind may play on with the wrist down, and
// since watchOS 11 the speaker of the newer watches will do for it, but not
// while the watch charges (AVAudioSession.activate). Headphones connected to
// the watch come first. When the system refuses that kind, an ordinary session
// plays from the speaker, but only while the app is in view.
import AVFoundation

final class Ear: @unchecked Sendable {
    enum Want { case off, silent, play }
    private static let rate = 8_000.0, most = 5     // pieces of a tenth of a second in line: more would only be late

    private let work = VoiceSender.work             // everything below is touched only here; the microphone waits its turn
    private var engine = AVAudioEngine(), player = AVAudioPlayerNode()     // new ones for each start, as the microphone's
    private let format = AVAudioFormat(standardFormatWithSampleRate: Ear.rate, channels: 1)
    private var want = Want.off
    private var ready = false, starting = false
    private var attempt = 0                         // an answer to an older one means nothing: the microphone has been there
    private var ordinary = false                    // the long-form kind was refused
    private var triedAt = Date.distantPast
    private var waiting = 0, round = 0              // pieces given to the player and not yet used; since the last stop
    private var came: Int64 = 1

    func want(_ now: Want) {
        work.async {
            guard now != self.want else { return }
            self.want = now
            switch now {
            case .off: self.end()
            case .silent: self.empty()
            case .play: self.begin()
            }
        }
    }

    /// A piece of the sound, number `k`, from the link's own thread.
    func take(_ k: Int64, _ piece: Data) {
        work.async {
            self.came = k
            guard self.want == .play, self.ready, self.waiting < Ear.most else { return }
            let sound = Voice.samples(piece)
            guard !sound.isEmpty else { return }
            if self.waiting == 0 { self.give([Float](repeating: 0, count: Int(Ear.rate * 0.15))) }     // this much late may a piece come
            self.give(sound)
        }
    }

    /// Answers only when it can play now: the newest piece that came, 1 = none yet.
    func ask(_ answer: @escaping (Int64) -> Void) {
        work.async {
            if self.ready, !self.engine.isRunning { self.ready = false }      // a call, a route that went away
            if self.want == .play, !self.ready, Date().timeIntervalSince(self.triedAt) > 2 { self.begin() }
            if self.ready { answer(self.came) }
        }
    }

    private func begin() {
        // The microphone may still have the session, when the iPhone ended the
        // over: the next ask, a quarter of a second later, comes here again.
        guard !ready, !starting, !VoiceSender.recording else { return }
        triedAt = Date()
        let session = AVAudioSession.sharedInstance()
        do {
            if ordinary {
                try session.setCategory(.playback, mode: .default)
                try session.setActive(true)
                try run()
                return
            }
            try session.setCategory(.playback, mode: .default, policy: .longFormAudio)
        } catch {
            ordinary = true
            return
        }
        starting = true
        attempt += 1
        let mine = attempt
        session.activate(options: []) { ok, _ in
            self.work.async {
                guard mine == self.attempt else { return }
                self.starting = false
                if ok, (try? self.run()) != nil { return }
                self.ordinary = true
                self.begin()
            }
        }
    }

    private func run() throws {
        engine = AVAudioEngine()
        player = AVAudioPlayerNode()
        engine.attach(player)
        engine.connect(player, to: engine.mainMixerNode, format: format)
        engine.prepare()
        try engine.start()
        came = 1
        ready = true
        empty()
    }

    private func give(_ sound: [Float]) {
        guard let format, let made = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: AVAudioFrameCount(sound.count)),
              let to = made.floatChannelData?[0] else { return }
        for i in sound.indices { to[i] = sound[i] }
        made.frameLength = AVAudioFrameCount(sound.count)
        waiting += 1
        let mine = round
        player.scheduleBuffer(made) { [weak self] in
            guard let self else { return }
            self.work.async { if self.round == mine { self.waiting -= 1 } }
        }
    }

    private func empty() {
        guard ready else { return }
        round += 1
        waiting = 0
        player.stop()
        player.play()
    }

    private func end() {
        starting = false
        attempt += 1
        triedAt = .distantPast              // wanted again, it need not wait
        guard ready else { return }
        ready = false
        round += 1
        waiting = 0
        player.stop()
        engine.stop()
        try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
    }
}
