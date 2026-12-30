#include "WatchSound.h"
#include "WatchVoice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace AetherSDR::mobile {

void WatchSound::setRate(int rate)
{
    // A windowed sinc that ends at 3.6 kHz: above it nothing may be left for 8 kHz.
    m_rate = rate;
    const int half = rate / 500;
    m_filter.resize(std::size_t(2 * half + 1));
    double sum = 0;
    for (int i = -half; i <= half; ++i) {
        const double x = 2.0 * 3400.0 / rate * i, w = 0.54 + 0.46 * std::cos(std::numbers::pi * i / half);
        const double v = w * (i == 0 ? 1.0 : std::sin(std::numbers::pi * x) / (std::numbers::pi * x));
        m_filter[std::size_t(i + half)] = float(v);
        sum += v;
    }
    for (float& v : m_filter) {
        v = float(v / sum);
    }
    m_line.clear();
    m_at = 0;
}

void WatchSound::feed(const float* stereo, std::int64_t frames, int rate, const std::function<void(const QByteArray&)>& out)
{
    if (rate < kRate || frames <= 0) {
        return;
    }
    if (rate != m_rate) {
        setRate(rate);
    }
    for (std::int64_t i = 0; i < frames; ++i) {
        m_line.push_back((stereo[2 * i] + stereo[2 * i + 1]) * 0.5F);
    }
    const double step = double(rate) / kRate;
    const auto filtered = [this](std::size_t from) {
        float v = 0;
        for (std::size_t k = 0; k < m_filter.size(); ++k) {
            v += m_filter[k] * m_line[from + k];
        }
        return double(v);
    };
    while (std::size_t(m_at) + 1 + m_filter.size() <= m_line.size()) {
        const std::size_t whole = std::size_t(m_at);
        const double part = m_at - double(whole);
        const double v = part < 1e-6 ? filtered(whole) : filtered(whole) * (1 - part) + filtered(whole + 1) * part;
        m_piece.push_back(std::int16_t(std::lround(std::clamp(v, -1.0, 1.0) * 32767)));
        m_at += step;
        if (m_piece.size() == std::size_t(kPiece)) {
            out(watchVoiceEncode(m_piece.data(), kPiece, m_value, m_index));
            m_piece.clear();
        }
    }
    const std::size_t used = std::min(std::size_t(m_at), m_line.size());
    m_line.erase(m_line.begin(), m_line.begin() + std::ptrdiff_t(used));
    m_at -= double(used);
}

void WatchEar::heard(std::int64_t got, std::int64_t nowMs)
{
    if (nowMs - m_at > kSteadyMs) {
        m_since = nowMs;
    }
    m_at = std::max(m_at, nowMs);
    if (got > m_got && got <= m_sent) {
        m_got = got;
        m_moved = nowMs;
    }
    if (!m_on && nowMs - m_since >= kSteadyMs && nowMs >= m_notBefore) {
        m_on = true;
        m_got = m_sent;
        m_moved = nowMs;
    }
}

void WatchEar::tick(std::int64_t nowMs)
{
    if (m_on && nowMs - m_at > kGoneMs) {
        m_on = false;
    } else if (m_on && m_sent - m_got >= kMostAhead && nowMs - m_moved > kGoneMs) {
        m_on = false;           // it is there, but the sound does not reach it
        m_notBefore = nowMs + kStuckMs;
    }
}

void WatchEar::hold(std::int64_t nowMs)
{
    if (m_on) {
        m_at = nowMs + 700;     // its speaker takes a moment to begin again
        m_got = m_sent;
        m_moved = m_at;
    }
}

void WatchEar::off()
{
    m_on = false;
    m_at = -1000000;
}

std::int64_t WatchEar::next(std::int64_t nowMs)
{
    if (!m_on || m_sent - m_got >= kMostAhead) {
        return 0;
    }
    if (m_sent == m_got) {
        m_moved = std::max(m_moved, nowMs);
    }
    return ++m_sent;
}

} // namespace AetherSDR::mobile
