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
        return new Talk((held, over, seen) -> said.add((held ? "held " : "up ") + over + " " + seen));
    }

    private static void run(Talk t, long from, long to) {
        for (long n = from; n < to; n += 50) {
            t.beat(n);
        }
    }

    public static void main(String[] a) {
        Talk t = talk();
        t.press(0);
        run(t, 0, 1000);
        is(said.isEmpty() && t.held(), "no number from the phone (PTT off in its Setup): nothing is said");
        t.release(1000);
        is(said.isEmpty(), "nor at the release");

        t = talk();
        t.state(50, 7, 0);
        t.press(10);
        is(said.equals(List.of("held 7 50")), "the press goes at once, with the newest state");
        t.state(51, 7, 100);
        run(t, 100, 611);
        is(said.equals(List.of("held 7 50", "held 7 51", "held 7 51")), "again every 200 ms, with the newest state each time");
        t.release(620);
        is(said.get(3).startsWith("up 7") && !t.held() && t.busy(), "let go at once");
        run(t, 650, 5000);
        is(said.size() == 13, "repeated ten times without an answer, then no more: " + said.size());
        is(!t.busy(), "and then quiet");

        t = talk();
        t.state(50, 7, 0);
        t.press(0);
        t.release(100);
        t.press(150);
        run(t, 150, 300);
        is(said.stream().noneMatch(s -> s.startsWith("held 7") && said.indexOf(s) > 1), "pressed again at once: the old number is not used again");
        t.state(52, 8, 300);
        is(said.get(said.size() - 1).equals("held 8 52"), "it goes with the new number as soon as that comes");
        t.release(400);
        t.state(53, 9, 450);
        said.clear();
        run(t, 450, 2000);
        is(said.isEmpty() && !t.busy(), "let go, answered: nothing more");

        t = talk();
        t.state(50, 7, 0);
        t.press(0);
        t.state(51, 8, 100);
        is(!t.held(), "the phone ended it");
        said.clear();
        run(t, 100, 3000);
        t.state(52, 9, 3000);
        run(t, 3000, 4000);
        is(said.isEmpty(), "the finger still down says no more, whatever number comes");
        t.release(4000);
        is(said.isEmpty(), "nor at its release");
        t.press(4100);
        is(said.equals(List.of("held 9 52")), "the next press is a new one");

        t = talk();
        t.state(50, 7, 0);
        t.press(0);
        said.clear();
        t.linkGone();
        t.state(1, 30, 500);
        run(t, 0, 2000);
        t.release(2000);
        is(said.isEmpty(), "the link dropped: nothing of that press on the next link");
        t.press(2100);
        is(said.equals(List.of("held 30 1")), "a new press on the next link");

        // The codec's bytes must be those of Voice.swift: printed for a compare.
        final Voice v = new Voice();
        long sum = 1469598103934665603L;
        for (int b = 0; b < 20; ++b) {
            final short[] in = new short[640];
            for (int i = 0; i < 640; ++i) {
                in[i] = (short) (((b * 640 + i) * 7919) % 24001 - 12000);
            }
            for (byte x : v.block(in, 640)) {
                sum = (sum ^ (x & 255)) * 1099511628211L;
            }
        }
        System.out.println("codec " + Long.toUnsignedString(sum));
        t = talk();
        t.state(50, 7, 0);
        t.press(0);
        t.release(100);
        run(t, 100, 5000);
        said.clear();
        t.state(60, 7, 5000);
        t.press(5000);
        run(t, 5000, 5100);
        is(said.equals(List.of("up 7 60")), "nothing of the last press got through: let go again first");
        t.state(61, 8, 5100);
        is(said.get(1).equals("held 8 61"), "and the press goes with the new number");

        System.out.println("the watch's PTT: " + done + " checks, " + bad + " failures");
        System.exit(bad == 0 ? 0 : 1);
    }
}
