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
// The watch says "held" every kBeatMs. The radio is let go kSilentMs after
// the newest state that a "held" has answered was sent, at once when the watch
// says "let go", the link drops or the watch's app leaves the front, and at
// the latest after kLongestMs.

#include <array>
#include <cstdint>

namespace AetherSDR::mobile {

class WatchPtt {
public:
    enum class Order { None, Key, Unkey };
    enum class End { None, Released, Silent, LinkGone, TooLong, Ended };

    static constexpr std::int64_t kBeatMs = 200;       // the watch's "held", and the phone's state on the air
    static constexpr std::int64_t kSilentMs = 1000;    // four beats may be lost, a fifth may not
    static constexpr std::int64_t kLongestMs = 180000; // as the app's PTT with Tap on / off

    // SEED: a random start for both numbers, so that nothing said to an
    // earlier run of the app fits this one.
    explicit WatchPtt(std::uint32_t seed);

    std::int64_t stamp(std::int64_t nowMs);   // a state goes to the watch now: its n
    std::int64_t over() const { return m_over; }
    bool keyed() const { return m_keyed; }

    Order heard(bool held, std::int64_t over, std::int64_t seen, std::int64_t nowMs);
    Order tick(std::int64_t nowMs);           // often while keyed
    Order linkGone();
    void ended();                             // the radio refused it, or it was ended on the phone

    End lastEnd() const { return m_end; }
    std::int64_t longestGapMs() const { return m_gap; }   // of the over now or last: for the log
    std::int64_t keyedAt() const { return m_keyedAt; }

private:
    Order close(End why);
    std::int64_t sentAt(std::int64_t seen) const;   // -1: not one of ours, or too old to know

    std::int64_t m_over, m_stamp;
    std::array<std::int64_t, 64> m_sent{};
    std::int64_t m_count = 0;
    bool m_keyed = false;
    End m_end = End::None;
    std::int64_t m_keyedAt = 0, m_proof = 0, m_gap = 0;
};

} // namespace AetherSDR::mobile
