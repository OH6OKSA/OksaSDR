#pragma once
// PTT from the watch (roadmap 531): when the radio is keyed and, above all,
// when it is let go. No clock, link or radio in here, so that a test can go
// through every way a message can be lost, late, repeated or out of order.
//
// The phone numbers two things and the watch repeats them:
//   over   the number the next transmission must carry. It is used up the
//          moment a transmission ends or is refused, for whatever reason, so
//          no message of an old one can key again or hold on.
//   n      the number of the state message, sent to the watch 4-5 times a
//          second. The watch returns the newest one it has seen. The phone
//          knows when it sent it, so it knows how old the watch's word is by
//          its own clock: a heap of heartbeats that a stalled link delivers
//          late proves nothing, and neither does a watch that no longer hears.
//
// The watch says "held" as soon as it has seen a new state, and every kBeatMs;
// each piece of its voice says it too. The radio is let go kSilentMs after
// the newest state that a "held" has answered was sent, at once when the watch
// says "let go", the link drops or the watch's app leaves the front, and at
// the latest after kLongestMs.
//
// With Tap on / off no finger is down: a tap begins the over and another ends
// it. Everything above holds for it as it is: the "held" is then the word of
// the watch's app that it is in view and the over still on. The press also
// tells which state the watch showed when it was tapped, so that a tap stuck on
// the way does not key the radio when nobody expects it any more.

#include <algorithm>
#include <array>
#include <cstdint>

namespace AetherSDR::mobile {

class WatchPtt {
public:
    enum class Order { None, Key, Unkey };
    enum class End { None, Released, Silent, LinkGone, TooLong, Ended, LateTap };

    static constexpr std::int64_t kBeatMs = 200;       // the watch's "held", and the phone's state on the air
    // Overs with real Apple Watches had words up to 849 ms old, and one was cut
    // at 1000 (30 Dec 2026). The watch itself gives up at the same 1.5 s.
    static constexpr std::int64_t kSilentMs = 1500;
    static constexpr std::int64_t kPressMs = 1000;     // an older press keys nothing
    static constexpr std::int64_t kLongestMs = 180000; // as the app's PTT with Tap on / off
    static constexpr std::int64_t kWarnMs = 30000;     // the watch is told this long before it
    static constexpr std::int64_t kTapMs = 1500;       // an older tap begins nothing

    // SEED: a random start for both numbers, so that nothing said to an
    // earlier run of the app fits this one.
    explicit WatchPtt(std::uint32_t seed);

    std::int64_t stamp(std::int64_t nowMs);   // a state goes to the watch now: its n
    std::int64_t over() const { return m_over; }
    bool keyed() const { return m_keyed; }

    // TAP: the state the watch showed when PTT was tapped on; 0 = a finger holds it.
    Order heard(bool held, std::int64_t over, std::int64_t seen, std::int64_t nowMs, std::int64_t tap = 0);
    // Said with a piece of the watch's voice: holds the over that is on, never begins one.
    Order heardVoice(std::int64_t over, std::int64_t seen, std::int64_t nowMs);
    Order tick(std::int64_t nowMs);           // often while keyed
    Order linkGone();
    void ended();                             // the radio refused it, or it was ended on the phone

    End lastEnd() const { return m_end; }
    std::int64_t longestGapMs() const { return m_gap; }   // of the over now or last: for the log
    std::int64_t keyedAt() const { return m_keyedAt; }
    std::int64_t proofAgeMs(std::int64_t nowMs) const { return m_keyed ? nowMs - m_proof : 0; }
    bool tapped() const { return m_tapped; }              // the over now or last was tapped on, not held
    // How long it may go on if nothing more is heard (negative: it is over).
    std::int64_t goodForMs(std::int64_t nowMs) const { return std::min(m_proof + kSilentMs, m_keyedAt + kLongestMs) - nowMs; }
    std::int64_t leftMs(std::int64_t nowMs) const { return m_keyed ? m_keyedAt + kLongestMs - nowMs : kLongestMs; }

private:
    Order close(End why);
    std::int64_t sentAt(std::int64_t seen) const;   // -1: not one of ours, or too old to know

    std::int64_t m_over, m_stamp;
    std::array<std::int64_t, 64> m_sent{};
    std::int64_t m_count = 0;
    bool m_keyed = false, m_tapped = false;
    End m_end = End::None;
    std::int64_t m_keyedAt = 0, m_proof = 0, m_gap = 0;
};

} // namespace AetherSDR::mobile
