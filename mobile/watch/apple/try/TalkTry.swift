// What the watch says while PTT is held, the same checks as wear/try/TalkTry.java. Run: try/talk.sh
import Foundation

@main
struct TalkTry {
    nonisolated(unsafe) static var said: [String] = []
    nonisolated(unsafe) static var bad = 0
    nonisolated(unsafe) static var done = 0

    static func talk() -> Talk {
        said = []
        return Talk { on, over, seen, tap in said.append("\(on ? "held" : "up") \(over) \(seen)" + (tap > 0 ? " tap \(tap)" : "")) }
    }
    static func run(_ t: inout Talk, _ from: Int64, _ to: Int64) { for n in stride(from: from, to: to, by: 50) { t.beat(at: n) } }
    static func check(_ ok: Bool, _ what: String) {
        done += 1
        if !ok { bad += 1; print("FAIL \(what)   said: \(said)") }
    }

    static func none(_ word: String) -> Bool { !said.contains { $0.hasPrefix(word) } }

    /// Tap on / off: no finger is down, so nothing but a new tap may begin an over.
    static func taps() {
        var t = talk()
        check(!t.tap(at: 0) && !t.held && said.isEmpty, "a tap before the iPhone has given a number does nothing")
        t.state(n: 1, over: 7, has: false, at: 100); run(&t, 100, 3000)
        check(said.isEmpty, "nor later, when the number comes")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0)
        check(t.tap(at: 10) && t.locked && said == ["held 7 50 tap 50"], "a tap begins it, and says when it was")
        t.state(n: 51, over: 7, has: true, at: 200); run(&t, 210, 60000)
        check(t.locked && said.count > 290 && said.last == "held 7 51 tap 50", "it goes on without a finger")
        said = []
        check(t.tap(at: 60000) && !t.held && said == ["up 7 51"], "the next tap ends it at once")
        check(!t.tap(at: 60200) && !t.held, "a third one right after it does nothing")
        t.state(n: 60, over: 8, has: false, at: 60300); said = []; run(&t, 60300, 70000)
        check(said.isEmpty && !t.busy, "and nothing begins by itself")
        check(t.tap(at: 70000) && said == ["held 8 60 tap 60"], "a tap later begins the next")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.tap(at: 0); t.state(n: 51, over: 7, has: true, at: 200); run(&t, 200, 5000)
        t.state(n: 52, over: 8, has: false, at: 5000); said = []
        check(!t.held && !t.tap(at: 5400) && !t.held, "ended by the iPhone; the tap that was meant to end it begins nothing")
        run(&t, 5400, 9000); t.state(n: 53, over: 9, has: false, at: 9000); run(&t, 9000, 12000)
        check(said.isEmpty && !t.busy, "nor does anything else, whatever number comes")
        check(t.tap(at: 12000) && t.locked, "a new tap does")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.tap(at: 0); run(&t, 0, 1501)
        check(t.locked, "no answer yet")
        said = []; run(&t, 1501, 1600)
        check(!t.held && said == ["up 7 50"], "the iPhone has not taken it in 1.5 s: given up, and said so")
        t.state(n: 51, over: 7, has: true, at: 1700)
        check(!t.held, "a late yes does not bring it back")
        run(&t, 1700, 2200)
        check(none("held"), "nor any beat")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.tap(at: 0); t.state(n: 51, over: 7, has: true, at: 200); run(&t, 200, 3000)
        said = []; t.linkGone(at: 3000); t.state(n: 1, over: 30, has: false, at: 3500); run(&t, 3000, 8000)
        check(said.isEmpty && !t.held, "the link dropped, or the app left the front: nothing on the next link")
        check(!t.tap(at: 3900) && t.tap(at: 8000) && said == ["held 30 1 tap 1"], "but a new tap")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.tap(at: 0); t.tap(at: 100); said = []; run(&t, 1200, 1250)
        check(t.tap(at: 1300) && none("held"), "tapped on again before the end of the last one is told: waits for its number")
        run(&t, 1300, 3000)
        check(!t.held && none("held"), "and is given up when that does not come")
        t.state(n: 60, over: 8, has: false, at: 3100); run(&t, 3100, 5000)
        check(none("held"), "nor does it begin when it comes at last")
    }

    static func main() {
        var t = talk()
        t.press(at: 0); run(&t, 0, 1000)
        check(said.isEmpty && t.held, "no number from the iPhone: nothing is said")
        t.release(at: 1000)
        check(said.isEmpty, "nor at the release")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 10)
        check(said == ["held 7 50"], "the press goes at once, with the newest state")
        t.state(n: 51, over: 7, has: false, at: 100); run(&t, 100, 611)
        check(said == ["held 7 50", "held 7 51", "held 7 51", "held 7 51"], "a new state is answered at once, then again every 200 ms, with the newest state each time")
        t.release(at: 620)
        check(said[4].hasPrefix("up 7") && !t.held && t.busy, "let go at once")
        run(&t, 650, 5000)
        check(said.count == 14 && !t.busy, "repeated ten times without an answer, then no more")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 10)
        check(t.carried(at: 100) == 50, "a piece of the voice takes the newest state along")
        t.state(n: 51, over: 7, has: true, at: 150)
        check(said == ["held 7 50"] && t.carried(at: 200) == 51, "and the next one, so that no message of its own is needed")
        t.state(n: 52, over: 7, has: true, at: 400)
        check(said == ["held 7 50", "held 7 52"], "a voice that has stopped is not waited for")
        t.release(at: 410)
        check(t.carried(at: 420) == nil, "after the finger the voice holds nothing")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 0); t.release(at: 100); t.press(at: 150); run(&t, 150, 300)
        check(!said.dropFirst(2).contains { $0.hasPrefix("held 7") }, "pressed again at once: the old number is not used again")
        t.state(n: 52, over: 8, has: false, at: 300)
        check(said.last == "held 8 52", "it goes with the new number as soon as that comes")
        t.release(at: 400); t.state(n: 53, over: 9, has: false, at: 450); said = []; run(&t, 450, 2000)
        check(said.isEmpty && !t.busy, "let go, answered: nothing more")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 0); t.state(n: 51, over: 8, has: false, at: 100)
        check(!t.held, "the iPhone ended it")
        said = []; run(&t, 100, 3000); t.state(n: 52, over: 9, has: false, at: 3000); run(&t, 3000, 4000)
        check(said.isEmpty, "the finger still down says no more, whatever number comes")
        t.release(at: 4000)
        check(said.isEmpty, "nor at its release")
        t.press(at: 4100)
        check(said == ["held 9 52"], "the next press is a new one")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 0); said = []; t.linkGone(at: 0); t.state(n: 1, over: 30, has: false, at: 500); run(&t, 0, 2000); t.release(at: 2000)
        check(said.isEmpty, "the link dropped: nothing of that press on the next link")
        t.press(at: 2100)
        check(said == ["held 30 1"], "a new press on the next link")

        t = talk()
        t.state(n: 50, over: 7, has: false, at: 0); t.press(at: 0); t.release(at: 100); run(&t, 100, 5000); said = []
        t.state(n: 60, over: 7, has: false, at: 5000); t.press(at: 5000); run(&t, 5000, 5100)
        check(said == ["up 7 60"], "nothing of the last press got through: let go again first")
        t.state(n: 61, over: 8, has: false, at: 5100)
        check(said.last == "held 8 61", "and the press goes with the new number")

        taps()

        // The codec's bytes must be those of Voice.java: printed for a compare.
        var v = Voice()
        var sum: UInt64 = 1469598103934665603
        var heard: [Float] = [], same = true
        for b in 0..<20 {
            let samples = (0..<640).map { i -> Int16 in Int16(truncatingIfNeeded: ((b * 640 + i) * 7919) % 24001 - 12000) }
            let made = v.block(samples[...])
            if let last = heard.last { same = same && last == Float(Int16(bitPattern: UInt16(made[0]) | UInt16(made[1]) << 8)) / 32768 }
            heard = Voice.samples(made)
            same = same && heard.count == 640
            for byte in made { sum = (sum ^ UInt64(byte)) &* 1099511628211 }
        }
        print("codec \(sum)")
        check(same, "a piece is decoded to where the next one begins")
        print("the watch's PTT (Swift): \(done) checks, \(bad) failures")
        exit(bad == 0 ? 0 : 1)
    }
}
