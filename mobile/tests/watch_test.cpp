// The watch (roadmap 531): its messages, its microphone and, above all, its
// PTT: a message lost, late, repeated or out of order must never key the radio
// again nor hold it on the air.
#include "../../src/core/LiveVoiceBuffer.h"
#include "../src/TxDeadman.h"
#include "../src/WatchPtt.h"
#include "../src/WatchSound.h"
#include "../src/WatchTalk.h"
#include "../src/WatchVoice.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <numbers>
#include <random>
#include <thread>
#include <vector>

using namespace AetherSDR::mobile;
using Order = WatchPtt::Order;
using End = WatchPtt::End;

namespace {
int bad = 0, done = 0;
void is(bool ok, const char* what)
{
    ++done;
    if (!ok) {
        ++bad;
        std::printf("FAIL %s\n", what);
    }
}

void messages()
{
    is(watchAsk("{\"here\":true}")->what == WatchAsk::What::Here, "here");
    is(watchAsk("{\"hz\":14250300}")->hz == 14250300, "a frequency");
    is(watchAsk("{\"band\":\"40m\"}")->word == "40m", "a band");
    is(watchAsk("{\"mode\":\"CW\"}")->what == WatchAsk::What::Mode, "a mode");
    is(!watchAsk("{\"mute\":false}")->on, "mute off");
    is(!watchAsk("{\"hz\":-1}") && !watchAsk("{\"hz\":1e300}") && !watchAsk("{\"hz\":\"14\"}"), "wrong frequencies");
    is(!watchAsk("") && !watchAsk("garbage") && !watchAsk("[1]") && !watchAsk(QByteArray(5000, '{')), "garbage");
    is(!watchAsk("{\"band\":\"" + QByteArray(400, 'x') + "\"}"), "a word too long");
    is(!watchAsk("{\"tx\":true}") && !watchAsk("{\"ptt\":true}") && !watchAsk("{\"ptt\":true,\"over\":4}") && !watchAsk("{\"ptt\":1,\"over\":4,\"seen\":9}")
           && !watchAsk("{\"ptt\":true,\"over\":4.5,\"seen\":9}") && !watchAsk("{\"ptt\":true,\"over\":-4,\"seen\":9}")
           && !watchAsk("{\"ptt\":true,\"over\":1e19,\"seen\":9}"),
       "PTT without good numbers is no PTT");
    const auto held = watchAsk("{\"ptt\":true,\"over\":4,\"seen\":9}");
    is(held && held->what == WatchAsk::What::Ptt && held->on && held->over == 4 && held->seen == 9, "PTT held");
    const auto up = watchAsk("{\"ptt\":false,\"over\":4}");
    is(up && !up->on && up->over == 4, "PTT let go needs no newest state");
    is(held && held->tap == 0 && watchAsk("{\"ptt\":true,\"over\":4,\"seen\":9,\"tap\":8}")->tap == 8, "PTT tapped on");
    is(!watchAsk("{\"ptt\":true,\"over\":4,\"seen\":9,\"tap\":true}") && !watchAsk("{\"ptt\":true,\"over\":4,\"seen\":9,\"tap\":0}")
           && !watchAsk("{\"ptt\":true,\"over\":4,\"seen\":9,\"tap\":-2}"),
       "a tap that does not say when is nothing, not a hold");
    WatchState s;
    s.n = 5;
    is(watchTell(s, true) == "{\"connected\":false,\"n\":5}", "not connected");
    s.connected = true;
    s.hz = 14250000;
    s.band = "20m";
    s.bands = QStringList{"20m"};
    s.dbm = -85.04;
    is(watchTell(s, false).contains("\"hz\":14250000") && !watchTell(s, false).contains("bands"), "a state, no lists");
    is(watchTell(s, true).contains("\"bands\":[\"20m\"]"), "a state with lists");
    is(!watchTell(s, false).contains("over") && !watchTell(s, false).contains("mine"), "PTT off in Setup: the watch hears nothing of it");
    s.ptt = true;
    s.over = 77;
    is(watchTell(s, false).contains("\"over\":77") && watchTell(s, false).contains("\"mine\":false") && !watchTell(s, false).contains("why"), "PTT on");
    is(!watchTell(s, false).contains("tap") && !watchTell(s, false).contains("left"), "Hold to talk, and no time limit near");
    s.tap = true;
    s.left = 28;
    is(watchTell(s, false).contains("\"tap\":true") && watchTell(s, false).contains("\"left\":28"), "Tap on / off, 28 s left");
}

// Every way by hand, times in ms.
void ptt()
{
    {
        WatchPtt p(1);
        const qint64 n = p.stamp(0), k = p.over();
        is(p.heard(true, k, n, 100) == Order::Key && p.keyed(), "a press keys");
        is(p.heard(true, k, n, 110) == Order::None && p.keyed(), "the same press again changes nothing");
        is(p.heard(true, k, p.stamp(200), 300) == Order::None && p.tick(1190) == Order::None, "held");
        is(p.heard(false, k, 0, 1195) == Order::Unkey && !p.keyed() && p.lastEnd() == End::Released, "let go");
        is(p.heard(false, k, 0, 1196) == Order::None, "let go again: nothing");
        is(p.heard(true, k, p.stamp(1200), 1210) == Order::None && !p.keyed(), "a late beat of the ended over keys nothing");
        is(p.heard(true, p.over(), p.stamp(1220), 1230) == Order::Key, "the next press has the next number");
    }
    {
        WatchPtt p(2);
        const qint64 n = p.stamp(0), k = p.over();
        p.heard(true, k, n, 50);
        is(p.tick(1500) == Order::None && p.tick(1501) == Order::Unkey && p.lastEnd() == End::Silent, "no beat: let go when 1500 ms are full");
        is(p.heard(true, k, p.stamp(1600), 1610) == Order::None && !p.keyed(), "the link is back, the finger still down: stays off the air");
    }
    {
        WatchPtt p(3);
        const qint64 n = p.stamp(0), k = p.over();
        p.heard(true, k, n, 50);
        for (int i = 1; i < 45; ++i) {
            p.heard(true, k, n, 50 + i * 30);
        }
        is(p.keyed() && p.tick(1501) == Order::Unkey, "beats that show no newer state do not hold (the watch hears nothing)");
    }
    {
        WatchPtt p(4);
        const qint64 n = p.stamp(0), k = p.over();
        p.heard(true, k, n, 50);
        const qint64 m = p.stamp(200);
        is(p.heard(true, k, m, 2000) == Order::Unkey && p.heard(true, k, m, 2000) == Order::None && !p.keyed(),
           "a heap of beats after a stall: let go, not held");
    }
    {
        // Words this old came from real Apple Watches on 30 Dec 2026, the last one cut its over then.
        WatchPtt p(6);
        bool on = true;
        for (const qint64 gap : {410, 467, 481, 501, 525, 526, 559, 562, 714, 849, 1043}) {
            const qint64 from = 100000 + gap * 100, k = p.over(), a = p.stamp(from);
            p.heard(true, k, a, from + 1);
            p.stamp(from + 200);
            for (qint64 t = from; t < from + gap; t += 50) {
                on &= p.tick(t) == Order::None && p.keyed();
            }
            on &= p.heard(true, k, a + 1, from + gap) == Order::None && p.keyed() && p.longestGapMs() == gap;
            on &= p.heard(false, k, 0, from + gap + 10) == Order::Unkey;
        }
        is(on, "the gaps of real watches end nothing");
    }
    {
        // The voice says "held" too, but only for the over that is on, and only with news.
        WatchPtt p(8);
        const qint64 n = p.stamp(0), k = p.over();
        is(p.heardVoice(k, n, 10) == Order::None && !p.keyed(), "the voice begins no over");
        p.heard(true, k, n, 20);
        is(p.heardVoice(k, p.stamp(1400), 1450) == Order::None && p.tick(2800) == Order::None && p.keyed(), "the voice holds the over");
        for (qint64 t = 2810; t < 2900; t += 10) {
            p.heardVoice(k, n + 1, t);
        }
        is(p.tick(2901) == Order::Unkey, "a voice that repeats an old state does not");
        is(p.heardVoice(k, p.stamp(2950), 2960) == Order::None && !p.keyed(), "nor does the voice of an over that has ended begin another");
    }
    {
        WatchPtt p(5);
        const qint64 n = p.stamp(0), k = p.over();
        is(p.heard(true, k, n, 1001) == Order::None && !p.keyed(), "a press more than 1000 ms late keys nothing");
        is(p.heard(false, k, 0, 1002) == Order::None && p.over() == k + 1, "its let go uses the number up");
    }
    {
        WatchPtt p(6);
        const qint64 n = p.stamp(0), k = p.over();
        p.heard(false, k, 0, 10);
        is(p.heard(true, k, n, 11) == Order::None && !p.keyed(), "let go before its press (out of order): never keys");
    }
    {
        WatchPtt p(7);
        const qint64 n = p.stamp(0), k = p.over();
        is(p.heard(true, k + 1, n, 10) == Order::None && p.heard(true, k, n + 1, 10) == Order::None && p.heard(true, k, n - 1, 10) == Order::None
               && p.heard(true, 0, 0, 10) == Order::None && !p.keyed(),
           "numbers the phone never gave");
        p.heard(true, k, n, 10);
        is(p.linkGone() == Order::Unkey && p.lastEnd() == End::LinkGone && p.linkGone() == Order::None, "the link drops: let go at once");
        is(p.heard(true, k, p.stamp(20), 30) == Order::None, "and nothing of it keys on the new link");
        p.heard(true, p.over(), p.stamp(40), 50);
        const qint64 k2 = p.over();
        p.ended();
        is(!p.keyed() && p.heard(true, k2, p.stamp(60), 70) == Order::None && !p.keyed(), "ended on the phone or refused: the held finger does not key again");
    }
    {
        WatchPtt p(8);
        const qint64 k = p.over();
        qint64 t = 0;
        p.heard(true, k, p.stamp(t), t);
        while (p.keyed() && t < 400000) {
            t += 200;
            if (p.heard(true, k, p.stamp(t), t) == Order::Unkey) {
                break;
            }
        }
        is(t > WatchPtt::kLongestMs && t <= WatchPtt::kLongestMs + 200 && p.lastEnd() == End::TooLong, "the longest over: three minutes");
        is(p.heard(true, k, p.stamp(t), t) == Order::None && !p.keyed(), "and the finger still down keys no more");
    }
    is(WatchPtt(11).over() != WatchPtt(12).over(), "another run of the app, other numbers");
}

// Tap on / off: the over goes on without a finger, so each way it can end is
// here once more, and that nothing but a new tap begins the next.
void tapped()
{
    // An over tapped on at 0 and kept up to UNTIL, a beat every 200 ms.
    struct Over {
        WatchPtt p{21};
        qint64 k = p.over(), tap = p.stamp(0), t = 0;
        Over(qint64 until)
        {
            p.heard(true, k, tap, 0, tap);
            while (t + 200 <= until) {
                t += 200;
                p.heard(true, k, p.stamp(t), t, tap);
            }
        }
        // Whatever is still said of it, for ten seconds: must key nothing.
        bool dead()
        {
            const qint64 end = t + 10000;
            bool ok = !p.keyed();
            for (; t < end; t += 200) {
                ok = ok && p.heard(true, k, p.stamp(t), t, tap) == Order::None && !p.keyed();
            }
            return ok;
        }
    };
    {
        Over o(60000);
        is(o.p.keyed() && o.p.tapped(), "tapped on: a minute without a finger");
        is(o.p.heard(false, o.k, 0, 60010) == Order::Unkey && o.p.lastEnd() == End::Released, "one tap ends it");
        is(o.dead(), "and nothing late of it begins it again");
        const qint64 n = o.p.stamp(o.t);
        is(o.p.heard(true, o.p.over(), n, o.t + 10, n) == Order::Key, "the next tap begins the next");
    }
    {
        Over o(20000);
        const qint64 last = o.t;
        qint64 off = last;
        while (o.p.keyed()) {
            o.p.tick(off += 50);
        }
        is(off - last <= WatchPtt::kSilentMs + 50 && o.p.lastEnd() == End::Silent, "the watch says nothing more (battery, its app stopped): off within 1550 ms");
        o.t = off;
        is(o.dead(), "the watch is back and still says on: stays off the air");
    }
    {
        Over o(20000);
        is(o.p.linkGone() == Order::Unkey && o.dead(), "the link drops, or its app left the front: off at once, and stays off");
    }
    {
        Over o(20000);
        o.p.ended();
        is(o.dead(), "ended on the phone, or by the radio: stays off");
    }
    {
        Over o(149800);
        is(o.p.leftMs(o.t) > WatchPtt::kWarnMs && o.p.leftMs(150000) == WatchPtt::kWarnMs, "half a minute before the time limit the watch is told");
        Over all(200000);
        is(!all.p.keyed() && all.p.lastEnd() == End::TooLong && all.dead(), "the time limit: ends, and stays off");
        qint64 off = 0;
        Over one(0);
        for (qint64 t = 0; one.p.keyed(); t += 50) {
            one.p.heard(true, one.k, one.p.stamp(t), t, one.tap);
            off = t;
        }
        is(off > WatchPtt::kLongestMs && off <= WatchPtt::kLongestMs + 50, "three minutes, not a beat more");
    }
    {
        // The tap stuck on the way: its beats are fresh again when the link is.
        WatchPtt p(22);
        const qint64 n = p.stamp(0), k = p.over();
        const qint64 m = p.stamp(1600);
        is(p.heard(true, k, m, 1601, n) == Order::None && !p.keyed() && p.lastEnd() == End::LateTap, "a tap 1.6 s old begins nothing");
        is(p.heard(true, k, p.stamp(1700), 1701, n) == Order::None && !p.keyed(), "nor do its next beats");
        WatchPtt q(23);
        const qint64 a = q.stamp(0);
        is(q.heard(true, q.over(), q.stamp(1400), 1500, a) == Order::Key, "one that is 1.5 s old does");
        WatchPtt r(24);
        r.stamp(0);
        is(r.heard(true, r.over(), r.stamp(10), 20, 3) == Order::None && !r.keyed(), "a tap at a state never sent");
    }
}

// The watch's part, as in Talk.java and Talk.swift.
struct Watch {
    bool taps = false;      // Tap on / off: "down" is then the over that is on
    qint64 seen = 0, over = 0, used = -1, mine = -1;
    bool down = false, spent = false, taken = false;
    qint64 nextBeat = 0, tap = 0, tappedAt = 0;
    int ups = 0;
    void press(qint64 now)
    {
        down = true;
        spent = taken = false;
        mine = -1;
        nextBeat = tappedAt = now;
        tap = taps ? seen : 0;
        take();
    }
    // The phone has not said that it took the tap: given up.
    bool late(qint64 now) const { return taps && down && !taken && now - tappedAt > WatchPtt::kTapMs; }
    void take()
    {
        if (down && !spent && mine < 0 && over > 0 && over != used) {
            mine = used = over;
        }
    }
    void state(qint64 n, qint64 o, bool keyed)
    {
        if (n <= seen) {
            return;
        }
        seen = n;
        over = o;
        taken = taken || (keyed && over == mine);
        nextBeat = 0;               // a new state is answered at once
        if (mine >= 0 && over != mine) {
            spent = true;
            down = down && !taps;       // no finger to rise
            ups = 0;
            mine = -1;
        }
        take();
    }
    void release(qint64 now)
    {
        down = false;
        nextBeat = now;
        ups = mine >= 0 && !spent ? 10 : 0;
    }
};

struct Message {
    qint64 at;
    bool toPhone, held;     // to the watch: keyed
    qint64 a, b, tap = 0;
};

// Random fingers and links, a thousand hours of trouble in a few seconds.
void trouble(int kind, const char* name, bool taps)
{
    std::mt19937 r(531U + unsigned(kind) + (taps ? 100U : 0U));
    const auto dice = [&r](int n) { return int(r() % unsigned(n)); };
    qint64 worstAfterUp = 0, worstCut = 0;
    qint64 keys = 0, presses = 0, wrongKeys = 0, held = 0, tooLong = 0, cutShort = 0, worstLate = 0;
    for (int run = 0; run < 400; ++run) {
        WatchPtt phone(r());
        Watch watch;
        watch.taps = taps;
        std::multimap<qint64, Message> air;
        qint64 lastUp = 0, stallUntil = 0, cutAt = -1, cutUntil = 0, wire[2] = {0, 0}, nextState = 0;
        std::map<qint64, int> keyedWith;           // the over's number: how many times it has keyed
        std::map<qint64, qint64> pressOf;          // and which press used it
        qint64 pressAt = 0;
        bool link = true;
        const auto send = [&](qint64 now, Message m) {
            if (!link) {
                return;
            }
            qint64 at = now + 15 + dice(40);
            if (kind == 1) {                       // Bluetooth serial: in order, sometimes stuck, then all at once
                at = std::max({at, stallUntil, wire[m.toPhone]});
                wire[m.toPhone] = at;
            } else if (kind == 2) {                // anything: lost, late, twice, in any order
                if (dice(100) < 25) {
                    return;
                }
                at += dice(100) < 20 ? dice(3000) : 0;
                if (dice(100) < 20) {
                    air.emplace(at + dice(4000), m);
                }
            }
            air.emplace(at, m);
        };
        for (qint64 now = 1; now < 90000; now += 5) {
            if (kind == 1 && dice(1200) == 0) {
                stallUntil = now + dice(5000);
            }
            if (kind == 3) {                       // the link cut and back again
                if (link && dice(1600) == 0) {
                    link = false;
                    cutAt = now;
                    cutUntil = now + 500 + dice(4000);
                    air.clear();                   // the phone is not told: the hardest case
                } else if (!link && now >= cutUntil) {
                    link = true;
                }
            }
            const bool late = watch.late(now);
            if (late || (watch.down ? dice(500) == 0 : dice(300) == 0)) {
                if (watch.down) {
                    watch.release(now);
                    lastUp = now;
                } else {
                    watch.press(now);
                    pressAt = now;
                    ++presses;
                }
            }
            if (watch.mine >= 0) {
                wrongKeys += pressOf.emplace(watch.mine, presses).first->second != presses && watch.down;
            }
            if (now >= watch.nextBeat && (watch.down ? watch.mine >= 0 && !watch.spent : watch.ups > 0)) {
                send(now, {0, true, watch.down, watch.mine, watch.seen, watch.down ? watch.tap : 0});
                watch.ups -= !watch.down;
                watch.nextBeat = now + WatchPtt::kBeatMs;
            }
            if (now >= nextState) {
                send(now, {0, false, phone.keyed(), phone.stamp(now), phone.over()});
                nextState = now + (phone.keyed() ? 200 : 250);
            }
            const bool was = phone.keyed();
            if (now % 50 < 5) {
                phone.tick(now);
            }
            while (!air.empty() && air.begin()->first <= now) {
                const Message m = air.begin()->second;
                air.erase(air.begin());
                if (!m.toPhone) {
                    watch.state(m.a, m.b, m.held);
                } else if (phone.heard(m.held, m.a, m.b, now, m.tap) == Order::Key) {
                    ++keys;
                    worstLate = std::max(worstLate, now - pressAt);
                    // A tap not seen to begin anything is given up, and no other finger is down.
                    wrongKeys += taps && now - pressAt > WatchPtt::kTapMs + 1000;
                    wrongKeys += ++keyedWith[m.a] > 1 || !pressOf.contains(m.a);
                }
            }
            if (was && !phone.keyed()) {
                if (!watch.down) {
                    worstAfterUp = std::max(worstAfterUp, now - lastUp);
                }
                cutShort += phone.lastEnd() != End::Released;
                if (!link) {
                    worstCut = std::max(worstCut, now - cutAt);
                }
            }
            if (phone.keyed()) {
                held += 5;
                tooLong += !watch.down && now - lastUp > WatchPtt::kSilentMs + 55;
            }
        }
    }
    std::printf("%s %-34s %6lld presses, %6lld keyed, %5.1f h on the air, cut short %5lld; after the finger rose at most %4lld ms%s", taps ? "taps  " : "finger", name,
                (long long)presses, (long long)keys, double(held) / 3.6e6, (long long)cutShort, (long long)worstAfterUp, "");
    if (kind == 3) {
        std::printf(", after the cut %lld ms", (long long)worstCut);
    }
    if (taps) {
        std::printf(", the latest key %lld ms after its tap", (long long)worstLate);
    }
    std::printf("\n");
    is(wrongKeys == 0, "one press keys once");
    is(tooLong == 0 && worstAfterUp <= WatchPtt::kSilentMs + 55 && worstCut <= WatchPtt::kSilentMs + 55, "never on the air a second and a half after the finger rose or the link was cut");
    is(keys > presses / 4, "and it does transmit");
    if (kind == 0) {
        is(cutShort == 0 && worstAfterUp <= 60, "a good link: nothing cut short, let go at once");
    }
}

// The Apple Watch's link: one message at a time each way, each takes longer the
// longer it is, and now and then it stands still for a moment. OLD: as the
// watch was on 30 Dec, "held" every 200 ms in line with the voice.
void slowLink()
{
    constexpr int kOvers = 4000;
    int cut[2][2] = {};
    std::vector<int> gaps[2];
    for (const bool now : {false, true}) {
        std::mt19937 r(5310);
        const auto dice = [&r](int n) { return int(r() % unsigned(n)); };
        for (int i = 0; i < kOvers; ++i) {
            std::multimap<qint64, qint64> toWatch;      // when: the state
            std::multimap<qint64, qint64> toPhone;      // when: the state answered, 0 = none
            std::map<qint64, qint64> sent;
            qint64 wire[2] = {0, 0}, seen = 1, proof = 0, late = 0, worst = 0, nextBeat = 0, carried = -1000, n = 1;
            const int perKb = 15 + dice(45), rest = 20 + dice(50);
            sent[1] = 0;
            const auto send = [&](bool phone, qint64 t, int bytes, qint64 what) {
                qint64& w = wire[phone];
                w = std::max(w, t) + bytes * perKb / 1000 + 8 + dice(12) + (dice(400) == 0 ? dice(800) : 0);
                (phone ? toPhone : toWatch).emplace(w + rest, what);
            };
            for (qint64 t = 0; t < 8000; t += 5) {
                if (t % 200 == 0) {
                    sent[++n] = t;
                    late = t - proof;
                    send(false, t, 280, n * 10000 + std::min<qint64>(late, 9999));
                }
                static qint64 told;
                if (t == 0) { told = 0; }
                while (!toWatch.empty() && toWatch.begin()->first <= t) {
                    seen = toWatch.begin()->second / 10000;
                    told = toWatch.begin()->second % 10000;
                    toWatch.erase(toWatch.begin());
                    if (now && t - carried > 130) { nextBeat = 0; }
                }
                if (t % 100 == 50 && t > 300) {         // the voice
                    if (!now) {
                        send(true, t, 1130, 0);
                    } else if (told < 650) {
                        send(true, t, 870, seen);
                        carried = t;
                        nextBeat = t + 200;
                    }
                }
                if (t >= nextBeat && t % (now ? 5 : 50) == 0) {
                    send(true, t, 60, seen);
                    nextBeat = t + 200;
                }
                while (!toPhone.empty() && toPhone.begin()->first <= t) {
                    if (const qint64 what = toPhone.begin()->second; what) { proof = std::max(proof, sent[what]); }
                    toPhone.erase(toPhone.begin());
                }
                worst = std::max(worst, t - proof);
            }
            gaps[now].push_back(int(worst));
            cut[now][0] += worst > 1000;
            cut[now][1] += worst > WatchPtt::kSilentMs;
        }
        std::sort(gaps[now].begin(), gaps[now].end());
        std::printf("slow link, %s: oldest word of an over %d ms (median), %d (1 of 20); %d overs: cut at 1000 ms %d, at %d ms %d\n", now ? "now" : "30 Dec",
                    gaps[now][kOvers / 2], gaps[now][kOvers * 19 / 20], kOvers, cut[now][0], int(WatchPtt::kSilentMs), cut[now][1]);
    }
    is(gaps[1][kOvers / 2] < gaps[0][kOvers / 2] && cut[1][0] < cut[0][0] * 3 / 4 && cut[1][1] * 50 < cut[0][0], "the word comes sooner than it did");
}

// The watch's encoder, as in VoiceSender.java.
QByteArray encode(const std::vector<qint16>& in, int& value, int& index)
{
    static constexpr int steps[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
                                      118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
                                      1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
                                      6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static constexpr int moves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    QByteArray out;
    out.append(char(value & 255)).append(char(value >> 8 & 255)).append(char(index)).append('\0');
    int low = 0;
    for (std::size_t i = 0; i < in.size(); ++i) {
        const int step = steps[index];
        int d = in[i] - value, c = d < 0 ? 8 : 0, delta = step >> 3;
        d = std::abs(d);
        if (d >= step) { c |= 4; d -= step; delta += step; }
        if (d >= step >> 1) { c |= 2; d -= step >> 1; delta += step >> 1; }
        if (d >= step >> 2) { c |= 1; delta += step >> 2; }
        value = std::clamp(c & 8 ? value - delta : value + delta, -32768, 32767);
        index = std::clamp(index + moves[c & 7], 0, 88);
        if (i % 2 == 0) {
            low = c;
        } else {
            out.append(char(low | c << 4));
        }
    }
    return out;
}

void voice()
{
    int value = 0, index = 0;
    double signal = 0, noise = 0;
    AetherSDR::LiveVoiceBuffer buffer;
    buffer.start(kWatchVoiceRate);
    int silentFirst = 0, ringing = 0;
    for (int b = 0; b < 50; ++b) {      // 40 ms blocks of two tones
        std::vector<qint16> in(640);
        for (int i = 0; i < 640; ++i) {
            const double t = (b * 640 + i) / 16000.0;
            in[std::size_t(i)] = qint16(9000 * std::sin(2 * M_PI * 700 * t) + 9000 * std::sin(2 * M_PI * 1900 * t));
        }
        const QByteArray block = encode(in, value, index);
        is(block.size() == 324, "40 ms are 324 bytes");
        const QByteArray out = watchVoiceDecode(block);
        is(out.size() == 1280, "a block comes back whole");
        const auto* s = reinterpret_cast<const qint16*>(out.constData());
        for (int i = 0; i < 640 && b > 1; ++i) {
            signal += double(in[std::size_t(i)]) * in[std::size_t(i)];
            noise += double(in[std::size_t(i)] - s[i]) * (in[std::size_t(i)] - s[i]);
        }
        buffer.feed(s, 640);
        for (int i = 0; i < 1920; ++i) {   // 40 ms at 48 kHz
            const float v = buffer.next(48000);
            if (std::abs(v) > 0.01f) {
                ++ringing;
            } else if (!ringing) {
                ++silentFirst;
            }
        }
    }
    const double db = 10 * std::log10(signal / noise);
    std::printf("the watch's voice: noise %.0f dB under it, first sound after %d ms, %d gaps\n", db, silentFirst / 48, buffer.gaps());
    is(db > 20, "the voice comes through");
    is(buffer.gaps() == 0 && silentFirst / 48 <= 125, "even pace: no gaps");
    std::vector<qint16> piece(1600);
    for (int i = 0; i < 25; ++i) {
        buffer.feed(piece.data(), 640);
    }
    is(buffer.waitingMs() <= 120 + AetherSDR::LiveVoiceBuffer::kSpareMs, "a second at once after a stall does not become a second's delay");
    for (int i = 0; i < 48000; ++i) {
        buffer.next(48000);
    }
    is(buffer.gaps() == 1 && buffer.next(48000) == 0.0f, "the link behind: silence");
    // The Apple Watch's pieces are 100 ms long.
    buffer.start(kWatchVoiceRate);
    int early = 0;
    for (int b = 0; b < 50; ++b) {
        std::fill(piece.begin(), piece.end(), qint16(8000));
        buffer.feed(piece.data(), piece.size());
        for (int i = 0; i < 4800; ++i) {
            early += buffer.next(48000) == 0.0f;
        }
    }
    is(buffer.gaps() == 0 && early / 48 <= 200, "pieces of 100 ms: no gaps");
    is(AetherSDR::LiveVoiceBuffer::startMs(5000) == 320, "however long a piece, the wait has its limit");
    is(watchVoiceDecode("ab").isEmpty() && watchVoiceDecode(QByteArray(9000, 'x')).isEmpty() && watchVoiceDecode(QByteArray("\0\0\x60\0abc", 7)).isEmpty(), "not a block");
}

// The other thread's end of a transmission: real time, with room for a busy computer.
// The receive sound for the watch's speaker.
void sound()
{
    for (const int rate : {24000, 44100, 48000}) {
        // 1 kHz has to come through as it is, 5.5 kHz (it would be heard as 2.5) not at all.
        double level[2] = {};
        for (const double hz : {1000.0, 5500.0}) {
            WatchSound s;
            std::vector<qint16> out;
            qsizetype bytes = 0;
            int pieces = 0;
            for (int i = 0; i < 200; ++i) {             // two seconds in 10 ms chunks
                std::vector<float> in;
                for (int k = 0; k < rate / 100; ++k) {
                    const float v = float(0.3 * std::sin(2 * std::numbers::pi * hz * (i * (rate / 100) + k) / rate));
                    in.push_back(v);
                    in.push_back(v);
                }
                s.feed(in.data(), rate / 100, rate, [&](const QByteArray& piece) {
                    const QByteArray pcm = watchVoiceDecode(piece);
                    const auto* p = reinterpret_cast<const qint16*>(pcm.constData());
                    out.insert(out.end(), p, p + pcm.size() / 2);
                    bytes += piece.size();
                    ++pieces;
                });
            }
            is(pieces >= 19 && pieces <= 20 && bytes == pieces * 404, "a tenth of a second is 404 bytes");
            double sum = 0, re = 0, im = 0;
            for (std::size_t i = 4000; i < 12000; ++i) {
                sum += double(out[i]) * out[i];
                re += out[i] * std::cos(2 * std::numbers::pi * 1000 * double(i) / 8000);
                im += out[i] * std::sin(2 * std::numbers::pi * 1000 * double(i) / 8000);
            }
            level[hz > 2000] = std::sqrt(sum / 8000) / 32767;
            if (hz < 2000) {
                const double tone = 2 * (re * re + im * im) / 8000 / sum;
                std::printf("the receive sound for the watch at %d: level %.4f of 0.2121, noise %.1f dB under it\n", rate, level[0], -10 * std::log10(1 - tone));
                is(tone > 0.99 && std::abs(level[0] - 0.2121) < 0.02, "the tone is there, and nothing else to speak of");
            }
        }
        is(level[1] < 0.01, "what is too high for the watch is not folded down");
    }
    WatchEar e;
    qint64 t = 0;
    const auto run = [&](qint64 ms, bool says, bool arrives) {
        static qint64 got = 1;
        for (const qint64 end = t + ms; t < end; t += 100) {
            if (const qint64 k = e.next(t); k > 0 && arrives) { got = k; }
            if (says && t % 300 == 0) { e.heard(got, t); }
            e.tick(t);
        }
    };
    run(900, true, true);
    is(!e.onWatch(), "the phone plays until the watch has been there for a second");
    run(600, true, true);
    is(e.onWatch(), "then the watch");
    run(1500, false, true);
    is(e.onWatch(), "a wrist down for a second and a half moves nothing");
    run(1500, true, true);
    is(e.onWatch(), "nor does its coming back");
    const qint64 gone = t;
    while (e.onWatch()) { run(100, false, true); }
    is(t - gone <= 2100, "the watch gone: the phone plays within about two seconds");
    run(600, true, true);
    is(!e.onWatch(), "a watch back for half a second changes nothing");
    run(900, true, true);
    is(e.onWatch(), "back for good: the watch again");
    for (int i = 0; i < 300; ++i, t += 100) { e.hold(t); e.tick(t); }
    is(e.onWatch(), "half a minute of transmitting: still the watch");
    run(2000, true, true);
    is(e.onWatch(), "and the sound goes on there");
    const qint64 stuck = t;
    while (e.onWatch() && t < stuck + 9000) { run(100, true, false); }
    is(t - stuck <= 3000, "it is there but the sound does not get through: the phone plays");
    run(5000, true, false);
    is(!e.onWatch(), "and does not try again every moment");
    int ahead = 0;
    WatchEar f;
    for (qint64 u = 0; u <= 1200; u += 300) { f.heard(1, u); }
    while (f.next(1200) > 0) { ++ahead; }
    is(ahead == WatchEar::kMostAhead, "never more than that many pieces on the way");
    WatchState s;
    s.connected = true;
    is(!watchTell(s, false).contains("ear"), "Listen on: Phone");
    s.ear = true;
    is(watchTell(s, false).contains("\"ear\":true") && watchSoundTell(5, "abc") == "{\"k\":5,\"sound\":\"YWJj\"}", "Listen on: Watch");
    is(watchAsk("{\"here\":true,\"ear\":57}")->ear == 57 && watchAsk("{\"here\":true}")->ear == 0, "the watch says what it has heard");
}

void deadman()
{
    using Clock = std::chrono::steady_clock;
    const auto pause = [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };
    std::atomic<int> fired{0};
    std::atomic<Clock::time_point> when{};
    const auto fire = [&] { ++fired; when = Clock::now(); };
    TxDeadman d;
    is(!d.disarm() && !d.armed(), "not armed");
    const auto t = Clock::now();
    d.arm(300, fire);
    pause(150);
    d.keep(500);
    pause(300);
    is(fired == 0, "kept in time");
    pause(1000);        // the main thread stands still
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(when.load() - t).count();
    is(fired == 1 && took >= 640 && took < 1100, "ends it in time, once");
    d.keep(500);
    pause(50);
    is(d.disarm() && fired == 1 && !d.armed(), "and tells that it did");
    d.arm(150, fire);
    is(!d.disarm(), "let go in time");
    pause(300);
    is(fired == 1, "nothing after that");
    d.arm(5000, fire);
    d.keep(100);
    pause(600);
    is(fired == 2, "a shorter time holds at once");
    d.arm(100, fire);   // the next transmission
    is(!d.disarm() && fired == 2, "armed anew");
    { TxDeadman e; e.arm(100, fire); }
    pause(250);
    is(fired == 2, "gone with its owner");

    WatchPtt p(7);
    const auto n = p.stamp(1000);
    p.heard(true, p.over(), n, 1100);
    is(p.goodForMs(1100) == 1400 && p.goodForMs(2600) == -100, "good for a second and a half from the state answered");
}
} // namespace

int main()
{
    deadman();
    messages();
    ptt();
    tapped();
    for (const bool taps : {false, true}) {
        trouble(0, "a good link", taps);
        trouble(1, "in order, stuck up to 5 s", taps);
        trouble(2, "25 % lost, late, twice, mixed", taps);
        trouble(3, "cut without a word", taps);
    }
    slowLink();
    sound();
    voice();
    std::printf("watch: %d checks, %d failures\n", done, bad);
    return bad ? 1 : 0;
}
