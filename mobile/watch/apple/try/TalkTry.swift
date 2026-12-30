// What the watch says while PTT is held, the same checks as wear/try/TalkTry.java. Run: try/talk.sh
import Foundation

@main
struct TalkTry {
    nonisolated(unsafe) static var said: [String] = []
    nonisolated(unsafe) static var bad = 0
    nonisolated(unsafe) static var done = 0

    static func talk() -> Talk {
        said = []
        return Talk { held, over, seen in said.append("\(held ? "held" : "up") \(over) \(seen)") }
    }
    static func run(_ t: inout Talk, _ from: Int64, _ to: Int64) { for n in stride(from: from, to: to, by: 50) { t.beat(at: n) } }
    static func check(_ ok: Bool, _ what: String) {
        done += 1
        if !ok { bad += 1; print("FAIL \(what)   said: \(said)") }
    }

    static func main() {
        var t = talk()
        t.press(at: 0); run(&t, 0, 1000)
        check(said.isEmpty && t.held, "no number from the iPhone: nothing is said")
        t.release(at: 1000)
        check(said.isEmpty, "nor at the release")

        t = talk()
        t.state(n: 50, over: 7, at: 0); t.press(at: 10)
        check(said == ["held 7 50"], "the press goes at once, with the newest state")
        t.state(n: 51, over: 7, at: 100); run(&t, 100, 611)
        check(said == ["held 7 50", "held 7 51", "held 7 51"], "again every 200 ms, with the newest state each time")
        t.release(at: 620)
        check(said[3].hasPrefix("up 7") && !t.held && t.busy, "let go at once")
        run(&t, 650, 5000)
        check(said.count == 13 && !t.busy, "repeated ten times without an answer, then no more")

        t = talk()
        t.state(n: 50, over: 7, at: 0); t.press(at: 0); t.release(at: 100); t.press(at: 150); run(&t, 150, 300)
        check(!said.dropFirst(2).contains { $0.hasPrefix("held 7") }, "pressed again at once: the old number is not used again")
        t.state(n: 52, over: 8, at: 300)
        check(said.last == "held 8 52", "it goes with the new number as soon as that comes")
        t.release(at: 400); t.state(n: 53, over: 9, at: 450); said = []; run(&t, 450, 2000)
        check(said.isEmpty && !t.busy, "let go, answered: nothing more")

        t = talk()
        t.state(n: 50, over: 7, at: 0); t.press(at: 0); t.state(n: 51, over: 8, at: 100)
        check(!t.held, "the iPhone ended it")
        said = []; run(&t, 100, 3000); t.state(n: 52, over: 9, at: 3000); run(&t, 3000, 4000)
        check(said.isEmpty, "the finger still down says no more, whatever number comes")
        t.release(at: 4000)
        check(said.isEmpty, "nor at its release")
        t.press(at: 4100)
        check(said == ["held 9 52"], "the next press is a new one")

        t = talk()
        t.state(n: 50, over: 7, at: 0); t.press(at: 0); said = []; t.linkGone(); t.state(n: 1, over: 30, at: 500); run(&t, 0, 2000); t.release(at: 2000)
        check(said.isEmpty, "the link dropped: nothing of that press on the next link")
        t.press(at: 2100)
        check(said == ["held 30 1"], "a new press on the next link")

        t = talk()
        t.state(n: 50, over: 7, at: 0); t.press(at: 0); t.release(at: 100); run(&t, 100, 5000); said = []
        t.state(n: 60, over: 7, at: 5000); t.press(at: 5000); run(&t, 5000, 5100)
        check(said == ["up 7 60"], "nothing of the last press got through: let go again first")
        t.state(n: 61, over: 8, at: 5100)
        check(said.last == "held 8 61", "and the press goes with the new number")

        // The codec's bytes must be those of Voice.java: printed for a compare.
        var v = Voice()
        var sum: UInt64 = 1469598103934665603
        for b in 0..<20 {
            let samples = (0..<640).map { i -> Int16 in Int16(truncatingIfNeeded: ((b * 640 + i) * 7919) % 24001 - 12000) }
            for byte in v.block(samples[...]) { sum = (sum ^ UInt64(byte)) &* 1099511628211 }
        }
        print("codec \(sum)")
        print("the watch's PTT (Swift): \(done) checks, \(bad) failures")
        exit(bad == 0 ? 0 : 1)
    }
}
