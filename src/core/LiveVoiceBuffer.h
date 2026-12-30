#pragma once
// Voice that arrives in pieces over a link (OksaSDR roadmap 531: the watch's
// microphone), played out at an even pace in the microphone's place. It waits
// until startMs has come (three pieces of 40 ms, a little over two of 100 ms),
// then plays; when the link falls behind it is silent until that much has come
// again, and what is older than kSpareMs more is dropped, so the delay never
// grows. One thread.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace AetherSDR {

class LiveVoiceBuffer {
public:
    static constexpr int kSpareMs = 200;
    static int startMs(int pieceMs) { return std::clamp(2 * pieceMs + 40, 120, 320); }

    void start(int rate)
    {
        m_rate = std::max(rate, 1);
        m_start = startMs(0);
        m_samples.clear();
        m_position = 0.0;
        m_playing = false;
        m_gaps = 0;
        m_dropped = 0;
    }
    void stop() { m_rate = 0; m_samples.clear(); m_playing = false; }
    bool on() const { return m_rate > 0; }

    void feed(const std::int16_t* mono, std::size_t count)
    {
        if (!on()) {
            return;
        }
        m_samples.insert(m_samples.end(), mono, mono + count);
        m_start = std::max(m_start, startMs(int(count * 1000 / std::size_t(m_rate))));
        const std::size_t enough = std::size_t(m_rate) * std::size_t(m_start) / 1000;
        if (m_samples.size() > enough + std::size_t(m_rate) * kSpareMs / 1000) {
            const std::size_t old = m_samples.size() - enough;
            m_samples.erase(m_samples.begin(), m_samples.begin() + std::ptrdiff_t(old));
            m_dropped += old;
            m_position = 0.0;
        }
        if (!m_playing && m_samples.size() >= enough) {
            m_playing = true;
        }
    }

    // The next sample (-1 to 1) for an output at OUTRATE.
    float next(int outRate)
    {
        if (!m_playing) {
            return 0.0f;
        }
        while (m_position >= 1.0 && !m_samples.empty()) {
            m_samples.pop_front();
            m_position -= 1.0;
        }
        if (m_samples.size() < 2) {
            m_playing = false;   // the link fell behind
            ++m_gaps;
            return 0.0f;
        }
        const float a = m_samples[0] / 32768.0f, b = m_samples[1] / 32768.0f;
        const float value = a + (b - a) * float(m_position);
        m_position += double(m_rate) / std::max(outRate, 1);
        return value;
    }

    int waitingMs() const { return on() ? int(m_samples.size() * 1000 / std::size_t(m_rate)) : 0; }
    int gaps() const { return m_gaps; }
    int droppedMs() const { return on() ? int(m_dropped * 1000 / std::size_t(m_rate)) : 0; }

private:
    int m_rate = 0, m_start = 0, m_gaps = 0;
    std::size_t m_dropped = 0;
    double m_position = 0.0;
    bool m_playing = false;
    std::deque<std::int16_t> m_samples;
};

} // namespace AetherSDR
