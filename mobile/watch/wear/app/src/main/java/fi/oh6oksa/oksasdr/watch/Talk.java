package fi.oh6oksa.oksasdr.watch;

/**
 * PTT on the watch: what is said to the phone while a finger is down. The
 * phone decides (WatchPtt.h in its app): it numbers each transmission ("over")
 * and each of its states ("n"); the watch repeats both, every 200 ms while the
 * finger is down. One press uses one number, once: when the phone ends the
 * transmission, the finger has to rise before the next one. No Android in
 * here, so that a test can go through it (wear/try/TalkTry.java).
 */
final class Talk {
    interface Out {
        void ptt(boolean held, long over, long seen);
    }

    static final long BEAT_MS = 200;
    private static final int UPS = 10;      // "let go" is repeated until the phone has answered, at most this often

    private final Out out;
    private long seen, over;                // the newest from the phone
    private long used = -1, mine = -1;      // the last number taken; this press's own
    private boolean down, spent;
    private long letGo = -1;                // the number whose end the phone has not told yet
    private int ups;
    private long nextAt;

    Talk(Out o) {
        out = o;
    }

    void press(long now) {
        down = true;
        spent = false;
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
        down = false;
        mine = -1;
        beat(now);
    }

    /** The link dropped: nothing more of this press goes out, on this link or the next. */
    void linkGone() {
        spent = true;
        letGo = -1;
        mine = -1;
        seen = 0;
        over = 0;
    }

    /** A state from the phone; over 0 = PTT is off in its Setup. */
    void state(long n, long newOver, long now) {
        seen = n;
        over = newOver;
        if (mine >= 0 && over != mine) {
            spent = true;                   // the phone has ended it
            mine = -1;
        }
        if (letGo >= 0 && over != letGo) {
            letGo = -1;
        }
        take(now);
    }

    /** Called at least every 50 ms while busy(). */
    void beat(long now) {
        if (now < nextAt) {
            return;
        }
        if (down && mine >= 0) {
            out.ptt(true, mine, seen);
        } else if (letGo >= 0 && ups-- > 0) {
            out.ptt(false, letGo, seen);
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

    /** The finger is down and the phone has not ended this press. */
    boolean held() {
        return down && !spent;
    }

    long over() {
        return mine;
    }
}
