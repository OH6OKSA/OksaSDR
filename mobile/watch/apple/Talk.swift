// PTT on the watch: what is said to the iPhone while a finger is down. The
// iPhone decides (WatchPtt.h in its app): it numbers each transmission ("over")
// and each of its states ("n"); the watch repeats both, every 200 ms while the
// finger is down. One press uses one number, once: when the iPhone ends the
// transmission, the finger has to rise before the next one. The same as
// Talk.java on Wear OS; the test is try/TalkTry.swift.
import Foundation

struct Talk {
    static let beatMs: Int64 = 200
    private static let mostUps = 10      // "let go" is repeated until the iPhone has answered, at most this often

    let out: (_ held: Bool, _ over: Int64, _ seen: Int64) -> Void
    private var seen: Int64 = 0, newest: Int64 = 0      // from the iPhone
    private var used: Int64 = -1                        // the last number taken
    private(set) var over: Int64 = -1                   // this press's own
    private var down = false, spent = false
    private var letGo: Int64 = -1                       // the number whose end the iPhone has not told yet
    private var ups = 0
    private var nextAt: Int64 = 0

    init(out: @escaping (_ held: Bool, _ over: Int64, _ seen: Int64) -> Void) { self.out = out }

    mutating func press(at now: Int64) {
        down = true
        spent = false
        over = -1
        if newest > 0, newest == used {
            // Nothing of the last press has got through, or its end has not
            // been told yet: let go again, the answer brings a new number.
            letGo = used
            ups = Talk.mostUps
        }
        take(now)
    }

    mutating func release(at now: Int64) {
        if down, over >= 0, !spent {
            letGo = over
            ups = Talk.mostUps
            nextAt = now
        }
        down = false
        over = -1
        beat(at: now)
    }

    /// The link dropped or the app left the front: nothing more of this press goes out.
    mutating func linkGone() {
        spent = true
        letGo = -1
        over = -1
        seen = 0
        newest = 0
    }

    /// A state from the iPhone; `newOver` 0 = PTT is off in its Setup.
    mutating func state(n: Int64, over newOver: Int64, at now: Int64) {
        seen = n
        newest = newOver
        if over >= 0, newest != over {
            spent = true                 // the iPhone has ended it
            over = -1
        }
        if letGo >= 0, newest != letGo { letGo = -1 }
        take(now)
    }

    /// Called at least every 50 ms while `busy`.
    mutating func beat(at now: Int64) {
        guard now >= nextAt else { return }
        if down, over >= 0 {
            out(true, over, seen)
        } else if letGo >= 0, ups > 0 {
            ups -= 1
            out(false, letGo, seen)
        } else {
            return
        }
        nextAt = now + Talk.beatMs
    }

    // A press right after the last one waits for its number (a round trip).
    private mutating func take(_ now: Int64) {
        guard down, !spent, over < 0, newest > 0, newest != used else { return }
        over = newest
        used = newest
        nextAt = now
        beat(at: now)
    }

    var busy: Bool { down || (letGo >= 0 && ups > 0) }
    /// The finger is down and the iPhone has not ended this press.
    var held: Bool { down && !spent }
}
