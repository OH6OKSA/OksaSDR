package fi.oh6oksa.oksasdr.watch;

import java.util.ArrayList;
import java.util.List;

/** What the watch says while PTT is held. Run: ./talk.sh */
public class TalkTry {
    private static int bad, done;
    private static final List<String> said = new ArrayList<>();

    private static void is(boolean ok, String what) {
        ++done;
        if (!ok) {
            ++bad;
            System.out.println("FAIL " + what + "   said: " + said);
        }
    }

    private static Talk talk() {
        said.clear();
        return new Talk((on, over, seen, tap) -> said.add((on ? "held " : "up ") + over + " " + seen + (tap > 0 ? " tap " + tap : "")));
    }

    private static void run(Talk t, long from, long to) {
        for (long n = from; n < to; n += 50) {
            t.beat(n);
        }
    }

    private static boolean none(String word) {
        return said.stream().noneMatch(x -> x.startsWith(word));
    }

    /** Tap on / off: no finger is down, so nothing but a new tap may begin an over. */
    private static void taps() {
        Talk t = talk();
        is(!t.tap(0) && !t.held() && said.isEmpty(), "a tap before the phone has given a number does nothing");
        t.state(1, 7, false, 100);
        run(t, 100, 3000);
        is(said.isEmpty(), "nor later, when the number comes");

        t = talk();
        t.state(50, 7, false, 0);
        is(t.tap(10) && t.locked() && said.equals(List.of("held 7 50 tap 50")), "a tap begins it, and says when it was");
        t.state(51, 7, true, 200);
        for (long now = 210; now < 60000; now += 50) {
            t.beat(now);
        }
        is(t.locked() && said.size() > 290 && said.get(said.size() - 1).equals("held 7 51 tap 50"), "it goes on without a finger: " + said.size());
        said.clear();
        is(t.tap(60000) && !t.held() && said.equals(List.of("up 7 51")), "the next tap ends it at once");
        is(!t.tap(60200) && !t.held(), "a third one right after it does nothing");
        t.state(60, 8, false, 60300);
        said.clear();
        run(t, 60300, 70000);
        is(said.isEmpty() && !t.busy(), "and nothing begins by itself");
        is(t.tap(70000) && said.equals(List.of("held 8 60 tap 60")), "a tap later begins the next");

        t = talk();
        t.state(50, 7, false, 0);
        t.tap(0);
        t.state(51, 7, true, 200);
        run(t, 200, 5000);
        t.state(52, 8, false, 5000);
        said.clear();
        is(!t.held() && !t.tap(5400) && !t.held(), "ended by the phone; the tap that was meant to end it begins nothing");
        run(t, 5400, 9000);
        t.state(53, 9, false, 9000);
        run(t, 9000, 12000);
        is(said.isEmpty() && !t.busy(), "nor does anything else, whatever number comes");
        is(t.tap(12000) && t.locked(), "a new tap does");

        t = talk();
        t.state(50, 7, false, 0);
        t.tap(0);
        run(t, 0, 1501);
        is(t.locked(), "no answer yet");
        said.clear();
        run(t, 1501, 1600);
        is(!t.held() && said.equals(List.of("up 7 50")), "the phone has not taken it in 1.5 s: given up, and said so");
        t.state(51, 7, true, 1700);
        is(!t.held(), "a late yes does not bring it back");
        run(t, 1700, 2200);
        is(none("held"), "nor any beat");

        t = talk();
        t.state(50, 7, false, 0);
        t.tap(0);
        t.state(51, 7, true, 200);
        run(t, 200, 3000);
        said.clear();
        t.linkGone(3000);
        t.state(1, 30, false, 3500);
        run(t, 3000, 8000);
        is(said.isEmpty() && !t.held(), "the link dropped, or the page left the front: nothing on the next link");
        is(!t.tap(3900) && t.tap(8000) && said.equals(List.of("held 30 1 tap 1")), "but a new tap");

        t = talk();
        t.state(50, 7, false, 0);
        t.tap(0);
        t.tap(100);
        said.clear();
        run(t, 1200, 1250);
        is(t.tap(1300) && none("held"), "tapped on again before the end of the last one is told: waits for its number");
        run(t, 1300, 3000);
        is(!t.held() && none("held"), "and is given up when that does not come");
        t.state(60, 8, false, 3100);
        run(t, 3100, 5000);
        is(none("held"), "nor does it begin when it comes at last");
    }

    public static void main(String[] a) {
        Talk t = talk();
        t.press(0);
        run(t, 0, 1000);
        is(said.isEmpty() && t.held(), "no number from the phone (PTT off in its Setup): nothing is said");
        t.release(1000);
        is(said.isEmpty(), "nor at the release");

        t = talk();
        t.state(50, 7, false, 0);
        t.press(10);
        is(said.equals(List.of("held 7 50")), "the press goes at once, with the newest state");
        t.state(51, 7, false, 100);
        run(t, 100, 611);
        is(said.equals(List.of("held 7 50", "held 7 51", "held 7 51", "held 7 51")), "a new state is answered at once, then again every 200 ms, with the newest state each time");
        t.release(620);
        is(said.get(4).startsWith("up 7") && !t.held() && t.busy(), "let go at once");
        run(t, 650, 5000);
        is(said.size() == 14, "repeated ten times without an answer, then no more: " + said.size());
        is(!t.busy(), "and then quiet");

        t = talk();
        t.state(50, 7, false, 0);
        t.press(0);
        t.release(100);
        t.press(150);
        run(t, 150, 300);
        is(said.stream().noneMatch(s -> s.startsWith("held 7") && said.indexOf(s) > 1), "pressed again at once: the old number is not used again");
        t.state(52, 8, false, 300);
        is(said.get(said.size() - 1).equals("held 8 52"), "it goes with the new number as soon as that comes");
        t.release(400);
        t.state(53, 9, false, 450);
        said.clear();
        run(t, 450, 2000);
        is(said.isEmpty() && !t.busy(), "let go, answered: nothing more");

        t = talk();
        t.state(50, 7, false, 0);
        t.press(0);
        t.state(51, 8, false, 100);
        is(!t.held(), "the phone ended it");
        said.clear();
        run(t, 100, 3000);
        t.state(52, 9, false, 3000);
        run(t, 3000, 4000);
        is(said.isEmpty(), "the finger still down says no more, whatever number comes");
        t.release(4000);
        is(said.isEmpty(), "nor at its release");
        t.press(4100);
        is(said.equals(List.of("held 9 52")), "the next press is a new one");

        t = talk();
        t.state(50, 7, false, 0);
        t.press(0);
        said.clear();
        t.linkGone(0);
        t.state(1, 30, false, 500);
        run(t, 0, 2000);
        t.release(2000);
        is(said.isEmpty(), "the link dropped: nothing of that press on the next link");
        t.press(2100);
        is(said.equals(List.of("held 30 1")), "a new press on the next link");

        // The codec's bytes must be those of Voice.swift: printed for a compare.
        final Voice v = new Voice();
        long sum = 1469598103934665603L;
        short[] heard = null;
        boolean same = true;
        for (int b = 0; b < 20; ++b) {
            final short[] in = new short[640];
            for (int i = 0; i < 640; ++i) {
                in[i] = (short) (((b * 640 + i) * 7919) % 24001 - 12000);
            }
            final byte[] made = v.block(in, 640);
            same &= heard == null || heard.length == 640 && heard[639] == (short) (made[0] & 255 | made[1] << 8);
            heard = Voice.samples(made);
            for (byte x : made) {
                sum = (sum ^ (x & 255)) * 1099511628211L;
            }
        }
        System.out.println("codec " + Long.toUnsignedString(sum));
        is(same, "a piece is decoded to where the next one begins");
        t = talk();
        t.state(50, 7, false, 0);
        t.press(0);
        t.release(100);
        run(t, 100, 5000);
        said.clear();
        t.state(60, 7, false, 5000);
        t.press(5000);
        run(t, 5000, 5100);
        is(said.equals(List.of("up 7 60")), "nothing of the last press got through: let go again first");
        t.state(61, 8, false, 5100);
        is(said.get(1).equals("held 8 61"), "and the press goes with the new number");

        taps();

        System.out.println("the watch's PTT: " + done + " checks, " + bad + " failures");
        System.exit(bad == 0 ? 0 : 1);
    }
}
