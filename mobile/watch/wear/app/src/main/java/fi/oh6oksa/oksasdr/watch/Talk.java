package fi.oh6oksa.oksasdr.watch;

/**
 * PTT on the watch: what is said to the phone while PTT is on. The phone
 * decides (WatchPtt.h in its app): it numbers each transmission ("over") and
 * each of its states ("n"); the watch repeats both, every 200 ms while PTT is
 * on. One press uses one number, once: when the phone ends the transmission,
 * nothing but a new press begins the next one. No Android in here, so that a
 * test can go through it (wear/try/TalkTry.java).
 *
 * Hold to talk: press and release, by the finger. Tap on / off: tap, which
 * begins the over and ends it. No finger is down then, so two things are looked
 * after here: a tap whose over has not begun in START_MS is given up, and a
 * tap within REST_MS of the end does nothing, for it was meant to end an over
 * that had just ended by itself.
 */
final class Talk {
    interface Out {
        /** TAP: the state shown when PTT was tapped on; 0 = a finger holds it. */
        void ptt(boolean on, long over, long seen, long tap);
    }

    static final long BEAT_MS = 200, START_MS = 1500, REST_MS = 1000;
    private static final int UPS = 10;      // "let go" is repeated until the phone has answered, at most this often

    private final Out out;
    private long seen, over;                // the newest from the phone
    private long used = -1, mine = -1;      // the last number taken; this press's own
    private boolean down, spent;            // PTT is on; the phone has ended it
    private boolean tapped, taken;          // on by a tap; the phone has said that it transmits for it
    private long tappedAt, tapSeen, restUntil;
    private long letGo = -1;                // the number whose end the phone has not told yet
    private int ups;
    private long nextAt;

    Talk(Out o) {
        out = o;
    }

    void press(long now) {
        begin(now, false);
    }

    /** @return whether it did anything */
    boolean tap(long now) {
        if (locked()) {
            release(now);
            return true;
        }
        if (now < restUntil || over <= 0) {
            return false;
        }
        begin(now, true);
        return true;
    }

    private void begin(long now, boolean byTap) {
        down = true;
        spent = false;
        tapped = byTap;
        taken = false;
        tappedAt = now;
        tapSeen = seen;
        mine = -1;
        if (over > 0 && over == used) {
            // Nothing of the last press has got through, or its end has not
            // been told yet: let go again, the answer brings a new number.
            letGo = used;
            ups = UPS;
        }
        take(now);
    }

    void release(long now) {
        if (down && mine >= 0 && !spent) {
            letGo = mine;
            ups = UPS;
            nextAt = now;
        }
        off(now);
        mine = -1;
        beat(now);
    }

    private void off(long now) {
        if (tapped && down) {
            restUntil = now + REST_MS;
        }
        down = false;
    }

    /** The link dropped or the page left the front: nothing more of this press goes out, on this link or the next. */
    void linkGone(long now) {
        end(now);
        letGo = -1;
        seen = 0;
        over = 0;
    }

    // Not by the finger: a finger has to rise first, a tap is over.
    private void end(long now) {
        spent = true;
        mine = -1;
        if (tapped) {
            off(now);
        }
    }

    /** A state from the phone; over 0 = PTT is off in its Setup. HAS: the phone transmits for this over. */
    void state(long n, long newOver, boolean has, long now) {
        final boolean fresh = n != seen;
        seen = n;
        over = newOver;
        if (mine >= 0 && over != mine) {
            end(now);                       // the phone has ended it
        }
        taken |= has && mine >= 0;
        if (letGo >= 0 && over != letGo) {
            letGo = -1;
        }
        take(now);
        // Only the answer to a new state proves anything: it goes at once.
        if (fresh && down && mine >= 0) {
            nextAt = now;
            beat(now);
        }
    }

    /** Called at least every 50 ms while busy(). */
    void beat(long now) {
        if (down && tapped && !taken && now - tappedAt > START_MS) {
            release(now);
            return;
        }
        if (now < nextAt) {
            return;
        }
        if (down && mine >= 0) {
            out.ptt(true, mine, seen, tapped ? tapSeen : 0);
        } else if (letGo >= 0 && ups-- > 0) {
            out.ptt(false, letGo, seen, 0);
        } else {
            return;
        }
        nextAt = now + BEAT_MS;
    }

    // A press right after the last one waits for its number (a round trip).
    private void take(long now) {
        if (down && !spent && mine < 0 && over > 0 && over != used) {
            mine = used = over;
            nextAt = now;
            beat(now);
        }
    }

    boolean busy() {
        return down || letGo >= 0 && ups > 0;
    }

    /** PTT is on, by the finger or by a tap, and the phone has not ended it. */
    boolean held() {
        return down && !spent;
    }

    /** On by a tap: no finger is needed. */
    boolean locked() {
        return tapped && held();
    }

    long over() {
        return mine;
    }
}
