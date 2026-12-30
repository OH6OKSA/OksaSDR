// The watch's speaker and its microphone take turns on one audio session
// (Ear.swift, VoiceSender.swift), against the made-up AVFoundation in audio/.
import AVFoundation

@main struct AudioTry {
    static func main() {
        var bad = 0, done = 0
        func check(_ ok: Bool, _ what: String) {
            done += 1
            if !ok { bad += 1; print("FAIL", what, "  faults:", Rig.faults) }
            Rig.faults = []
        }
        func pause(_ s: Double) { Thread.sleep(forTimeInterval: s) }
        let ear = Ear(), voice = VoiceSender()
        let piece = Data([0, 0, 0, 0] + [UInt8](repeating: 0x17, count: 400))
        // As PhoneLink does: asks four times a second while it listens; a piece ten times a second.
        func listen(_ s: Double) -> Int {
            nonisolated(unsafe) var answers = 0
            let before = Rig.played
            for i in 0..<Int(s * 10) {
                if i % 2 == 0 { ear.ask { _ in answers += 1 } }
                ear.take(Int64(i + 2), piece)
                pause(0.1)
            }
            return answers > 0 ? Rig.played - before : 0
        }
        ear.want(.play)
        check(listen(1) >= 6 && Rig.faults.isEmpty, "the sound plays")
        for i in 0..<3 {
            ear.want(.off); voice.start { _ in }
            pause(0.2)
            check(Rig.recording && !Rig.playing && Rig.category == "record" && Rig.faults.isEmpty, "press \(i): the microphone records, the speaker is silent")
            voice.stop(); ear.want(.play)
            check(listen(1) >= 5 && !Rig.recording && Rig.faults.isEmpty, "let go \(i): the sound is back")
        }
        // The iPhone ends the over: the speaker is wanted before the microphone has been stopped.
        ear.want(.off); voice.start { _ in }; pause(0.2)
        ear.want(.play); voice.stop()
        check(listen(1) >= 4 && Rig.faults.isEmpty, "wanted before the microphone was stopped: it waits, then plays")
        // Pressed while the system still gets the speaker ready.
        ear.want(.off); pause(0.1)
        Rig.activationTakes = 0.4
        ear.want(.play); pause(0.1)
        ear.want(.off); voice.start { _ in }; pause(0.1)
        voice.stop(); ear.want(.play); pause(0.1)
        ear.want(.off); voice.start { _ in }; pause(1)
        check(Rig.recording && !Rig.playing && Rig.faults.isEmpty, "pressed while the speaker was getting ready: the microphone keeps the session")
        voice.stop(); ear.want(.play)
        check(listen(1.5) >= 5 && Rig.faults.isEmpty, "and the sound comes after it")
        // Refused by the system: the ordinary session.
        ear.want(.off); pause(0.1)
        Rig.activationTakes = 0.05; Rig.refuseLong = true
        ear.want(.play)
        check(listen(1) >= 5 && Rig.faults.isEmpty, "the long-form kind refused: the ordinary one plays")
        let asked = Rig.activations
        ear.want(.off); voice.start { _ in }; pause(0.2); voice.stop(); ear.want(.play)
        check(listen(1) >= 5 && Rig.activations == asked && Rig.faults.isEmpty, "and the system is not asked again")
        ear.want(.silent)
        check(listen(0.5) == 0, "silent while transmitting")
        ear.want(.off); pause(0.2)
        check(!Rig.active && !Rig.playing, "off: the session is given back")
        print("the watch's speaker and microphone: \(done) checks, \(bad) failures")
        exit(bad == 0 ? 0 : 1)
    }
}
