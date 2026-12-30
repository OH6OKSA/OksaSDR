// The watch's microphone while PTT is held (roadmap 531).
// Compiled by GitHub's Mac since 2026-12-30 (mobile-watch.yml, run 52751141911);
// its sound is still to be heard from a real watch.
// AVAudioEngine gives a block of about 100 ms; it goes out as one message.
// Starting the microphone may take some hundred ms: on a thread of its own, or
// the "held" messages would wait for it and the iPhone let the radio go.
import AVFoundation

final class VoiceSender: @unchecked Sendable {
    static let work = DispatchQueue(label: "voice", qos: .userInitiated)     // the speaker's too (Ear.swift): one audio session
    private let work = VoiceSender.work                                      // everything below is touched only here
    /// The microphone has the audio session: the speaker waits (Ear.swift). Touched only in `work`.
    private(set) nonisolated(unsafe) static var recording = false
    private var engine = AVAudioEngine()
    private var voice = Voice()
    private var running = false

    static func allowed() -> Bool { AVAudioApplication.shared.recordPermission == .granted }
    static func ask() { AVAudioApplication.requestRecordPermission { _ in } }

    /// `out` comes on the audio engine's own thread.
    func start(_ out: @escaping (Data) -> Void) { work.async { self.begin(out) } }
    func stop() { work.async { self.end() } }

    private func begin(_ out: @escaping (Data) -> Void) {
        guard !running else { return }
        do {
            let session = AVAudioSession.sharedInstance()
            try session.setCategory(.record, mode: .default)
            try session.setActive(true)
            // A new one each time: after the speaker has had the session, an
            // old one may still know that sound format, and a tap with the
            // wrong format stops the app.
            engine = AVAudioEngine()
            let input = engine.inputNode, from = input.outputFormat(forBus: 0)
            guard from.sampleRate > 0,
                  let to = AVAudioFormat(commonFormat: .pcmFormatInt16, sampleRate: Voice.rate, channels: 1, interleaved: true),
                  let converter = AVAudioConverter(from: from, to: to) else { return }
            voice = Voice()
            input.installTap(onBus: 0, bufferSize: AVAudioFrameCount(from.sampleRate / 25), format: from) { [weak self] buffer, _ in
                let room = AVAudioFrameCount(Double(buffer.frameLength) * Voice.rate / from.sampleRate) + 16
                guard let self, let made = AVAudioPCMBuffer(pcmFormat: to, frameCapacity: room) else { return }
                var given = false
                converter.convert(to: made, error: nil) { _, status in
                    status.pointee = given ? .noDataNow : .haveData
                    given = true
                    return buffer
                }
                guard made.frameLength > 1, let samples = made.int16ChannelData?[0] else { return }
                let all = Array(UnsafeBufferPointer(start: samples, count: Int(made.frameLength)))
                out(self.voice.block(all[...]))
            }
            engine.prepare()
            try engine.start()
            running = true
            VoiceSender.recording = true
        } catch {
            engine.inputNode.removeTap(onBus: 0)
        }
    }

    private func end() {
        guard running else { return }
        running = false
        VoiceSender.recording = false
        engine.inputNode.removeTap(onBus: 0)
        engine.stop()
        try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
    }
}
