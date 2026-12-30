// PTT on the watch: what is said to the iPhone while PTT is on. The iPhone
// decides (WatchPtt.h in its app): it numbers each transmission ("over") and
// each of its states ("n"); the watch repeats both, at each new state and every
// 200 ms while PTT is on; its voice carries them too (carried).
// One press uses one number, once: when the iPhone ends the transmission,
// nothing but a new press begins the next one. The same as Talk.java on Wear
// OS; the test is try/TalkTry.swift.
//
// Hold to talk: press and release, by the finger. Tap on / off: tap, which
// begins the over and ends it. No finger is down then, so two things are looked
// after here: a tap whose over has not begun in startMs is given up, and a tap
// within restMs of the end does nothing, for it was meant to end an over that
// had just ended by itself.
import Foundation

struct Talk {
    static let beatMs: Int64 = 200, startMs: Int64 = 1500, restMs: Int64 = 1000
    private static let carryMs: Int64 = 130     // the microphone's pieces are about 100 ms
    private static let mostUps = 10      // "let go" is repeated until the iPhone has answered, at most this often

    /// `tap`: the state shown when PTT was tapped on; 0 = a finger holds it.
    let out: (_ on: Bool, _ over: Int64, _ seen: Int64, _ tap: Int64) -> Void
    private var seen: Int64 = 0, newest: Int64 = 0      // from the iPhone
    private var used: Int64 = -1                        // the last number taken
    private(set) var over: Int64 = -1                   // this press's own
    private var down = false, spent = false             // PTT is on; the iPhone has ended it
    private var tapped = false, taken = false           // on by a tap; the iPhone has said that it transmits for it
    private var tappedAt: Int64 = 0, tapSeen: Int64 = 0, restUntil: Int64 = 0
    private var letGo: Int64 = -1                       // the number whose end the iPhone has not told yet
    private var ups = 0
    private var nextAt: Int64 = 0
    private var carriedAt: Int64 = -1000                // the voice took the word along

    init(out: @escaping (_ on: Bool, _ over: Int64, _ seen: Int64, _ tap: Int64) -> Void) { self.out = out }

    mutating func press(at now: Int64) { begin(now, byTap: false) }

    /// Whether it did anything.
    @discardableResult mutating func tap(at now: Int64) -> Bool {
        if locked {
            release(at: now)
            return true
        }
        guard now >= restUntil, newest > 0 else { return false }
        begin(now, byTap: true)
        return true
    }

    private mutating func begin(_ now: Int64, byTap: Bool) {
        down = true
        spent = false
        tapped = byTap
        taken = false
        tappedAt = now
        tapSeen = seen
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
        off(now)
        over = -1
        beat(at: now)
    }

    private mutating func off(_ now: Int64) {
        if tapped, down { restUntil = now + Talk.restMs }
        down = false
    }

    /// The link dropped or the app left the front: nothing more of this press goes out.
    mutating func linkGone(at now: Int64) {
        end(now)
        letGo = -1
        seen = 0
        newest = 0
    }

    // Not by the finger: a finger has to rise first, a tap is over.
    private mutating func end(_ now: Int64) {
        spent = true
        over = -1
        if tapped { off(now) }
    }

    /// A state from the iPhone; `newOver` 0 = PTT is off in its Setup. `has`: it transmits for this over.
    mutating func state(n: Int64, over newOver: Int64, has: Bool, at now: Int64) {
        let new = n != seen
        seen = n
        newest = newOver
        if over >= 0, newest != over { end(now) }     // the iPhone has ended it
        if has, over >= 0 { taken = true }
        if letGo >= 0, newest != letGo { letGo = -1 }
        take(now)
        // Only the answer to a new state proves anything: it goes at once,
        // unless the next piece of the voice is about to take it.
        if new, down, over >= 0, now - carriedAt > Talk.carryMs {
            nextAt = now
            beat(at: now)
        }
    }

    /// The state to send along with a piece of the voice, if PTT is still held for its over.
    mutating func carried(at now: Int64) -> Int64? {
        guard down, !spent, over >= 0, seen > 0 else { return nil }
        carriedAt = now
        nextAt = now + Talk.beatMs
        return seen
    }

    /// Called at least every 50 ms while `busy`.
    mutating func beat(at now: Int64) {
        if down, tapped, !taken, now - tappedAt > Talk.startMs {
            release(at: now)
            return
        }
        guard now >= nextAt else { return }
        if down, over >= 0 {
            out(true, over, seen, tapped ? tapSeen : 0)
        } else if letGo >= 0, ups > 0 {
            ups -= 1
            out(false, letGo, seen, 0)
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
    /// PTT is on, by the finger or by a tap, and the iPhone has not ended it.
    var held: Bool { down && !spent }
    /// On by a tap: no finger is needed.
    var locked: Bool { tapped && held }
}
