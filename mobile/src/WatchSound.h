#pragma once
// The receive sound for the watch's own speaker (roadmap 531): what the phone's
// speaker would play, made small enough for the watch's link, and which of the
// two plays. No clock, link or radio in here (mobile/tests/watch_test.cpp).

#include <QByteArray>

#include <cstdint>
#include <functional>
#include <vector>

namespace AetherSDR::mobile {

// 8 kHz, 4 bits, the watch's microphone's codec turned round: a tenth of a
// second is 404 bytes, 4 kB a second. Every piece can be played without the
// ones before it. One thread at a time.
class WatchSound {
public:
    static constexpr int kRate = 8000, kPiece = kRate / 10;
    // STEREO: float pairs at RATE. OUT gets each piece as it is full.
    void feed(const float* stereo, std::int64_t frames, int rate, const std::function<void(const QByteArray&)>& out);

private:
    void setRate(int rate);
    int m_rate = 0;
    std::vector<float> m_filter, m_line;        // the low pass; the sound not yet used
    double m_at = 0;                            // where in m_line the next sample is taken
    std::vector<std::int16_t> m_piece;
    int m_value = 0, m_index = 0;
};

// The watch says all the time that it plays and which piece came last. The
// sound moves to it when it has said so for a second, and back to the phone
// when nothing is heard of it for kGoneMs or the pieces do not get through. A
// wrist down for a moment moves nothing.
class WatchEar {
public:
    static constexpr std::int64_t kGoneMs = 1800, kSteadyMs = 1000, kStuckMs = 10000;
    static constexpr int kMostAhead = 8;        // pieces on the way: a slow link must not pile them up in front of PTT

    void heard(std::int64_t got, std::int64_t nowMs);
    void tick(std::int64_t nowMs);
    void hold(std::int64_t nowMs);              // while transmitting nothing is asked of it
    void off();
    bool onWatch() const { return m_on; }
    std::int64_t next(std::int64_t nowMs);      // the next piece's number; 0 = leave it out

private:
    bool m_on = false;
    std::int64_t m_at = -1000000, m_since = 0, m_notBefore = 0, m_moved = 0;
    std::int64_t m_sent = 1, m_got = 1;
};

} // namespace AetherSDR::mobile
