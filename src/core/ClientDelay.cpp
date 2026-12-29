#include "ClientDelay.h"

#include <algorithm>
#include <cmath>

namespace AetherSDR {

namespace {

// Time-knob glide: ~30 ms time constant, fast enough to feel immediate and
// slow enough that the read pointer never jumps.
constexpr double kTimeGlideSeconds = 0.030;

// Spelled out: M_PI is not standard (MSVC wants _USE_MATH_DEFINES).
constexpr double kPi = 3.14159265358979323846;
constexpr double kInvSqrt2 = 0.70710678118654752440;

// Setting 1: the taps' levels, each echo quieter than the one before.
constexpr float kTapGain[ClientDelay::kMultipleTaps] = {1.0f, 0.55f, 0.30f, 0.17f};

float linToDb(float lin) noexcept
{
    return (lin > 1e-9f) ? 20.0f * std::log10(lin) : -180.0f;
}

} // namespace

ClientDelay::ClientDelay() = default;

void ClientDelay::prepare(double sampleRate)
{
    m_sampleRate = sampleRate;
    // Room for the furthest tap of setting 1; +2 frames: one for the current
    // write, one for the interpolation partner.
    m_ringCap = static_cast<int>(
        std::ceil(kMultipleTaps * kMaxTimeMs * 0.001 * sampleRate)) + 2;
    m_ring.assign(static_cast<size_t>(m_ringCap) * 2, 0.0f);
    m_ringWrite = 0;
    m_smoothCoef = static_cast<float>(
        1.0 - std::exp(-1.0 / (kTimeGlideSeconds * sampleRate)));
    m_primed = false;
    m_wasActive = false;
    m_filter.clear();

    m_atomics.version.fetch_add(1, std::memory_order_release);
    recacheIfDirty();
}

void ClientDelay::setEnabled(bool on) noexcept
{
    m_atomics.enabled.store(on, std::memory_order_release);
}
bool ClientDelay::isEnabled() const noexcept
{
    return m_atomics.enabled.load(std::memory_order_acquire);
}

void ClientDelay::setTimeMs(float ms) noexcept
{
    m_atomics.timeMs.store(std::clamp(ms, 0.0f, kMaxTimeMs),
                           std::memory_order_relaxed);
    m_atomics.version.fetch_add(1, std::memory_order_release);
}
float ClientDelay::timeMs() const noexcept
{ return m_atomics.timeMs.load(std::memory_order_relaxed); }

void ClientDelay::setMix(float m) noexcept
{
    m_atomics.mix.store(std::clamp(m, 0.0f, 1.0f), std::memory_order_relaxed);
    m_atomics.version.fetch_add(1, std::memory_order_release);
}
float ClientDelay::mix() const noexcept
{ return m_atomics.mix.load(std::memory_order_relaxed); }

void ClientDelay::setMode(Mode m) noexcept
{
    int v = static_cast<int>(m);
    if (v < 0 || v > 2) v = static_cast<int>(kDefaultMode);
    m_atomics.mode.store(v, std::memory_order_relaxed);
    m_atomics.version.fetch_add(1, std::memory_order_release);
}
ClientDelay::Mode ClientDelay::mode() const noexcept
{ return static_cast<Mode>(m_atomics.mode.load(std::memory_order_relaxed)); }

void ClientDelay::setFilterHz(float hz) noexcept
{
    m_atomics.filterHz.store(std::clamp(hz, kMinFilterHz, kMaxFilterHz),
                             std::memory_order_relaxed);
    m_atomics.version.fetch_add(1, std::memory_order_release);
}
float ClientDelay::filterHz() const noexcept
{ return m_atomics.filterHz.load(std::memory_order_relaxed); }

void ClientDelay::reset() noexcept
{
    std::fill(m_ring.begin(), m_ring.end(), 0.0f);
    m_ringWrite = 0;
    m_primed = false;
    m_wasActive = false;
    m_filter.clear();
}

float ClientDelay::inputPeakDb() const noexcept
{ return m_inputPeakDb.load(std::memory_order_relaxed); }
float ClientDelay::outputPeakDb() const noexcept
{ return m_outputPeakDb.load(std::memory_order_relaxed); }

void ClientDelay::recacheIfDirty() noexcept
{
    const uint64_t v = m_atomics.version.load(std::memory_order_acquire);
    if (v == m_lastVersion) return;
    m_lastVersion = v;

    const float ms  = m_atomics.timeMs.load(std::memory_order_relaxed);
    const float mix = m_atomics.mix.load(std::memory_order_relaxed);
    m_mode = m_atomics.mode.load(std::memory_order_relaxed);

    m_targetDelaySamples = std::clamp(
        static_cast<float>(ms * 0.001 * m_sampleRate),
        0.0f, static_cast<float>(m_ringCap - 2) / kMultipleTaps);
    // Same gentle blend as ClientReverb: the echo adds level, so trim the
    // dry path a little to keep peaks close to where they were.
    m_dryGain = 1.0f - 0.5f * mix;
    m_wetGain = mix;

    // The echo's low-pass: RBJ cookbook, Butterworth (Q = 1/sqrt 2).
    const double fc = std::min<double>(m_atomics.filterHz.load(std::memory_order_relaxed),
                                       0.45 * m_sampleRate);
    const double w0 = 2.0 * kPi * fc / m_sampleRate;
    const double alpha = std::sin(w0) / (2.0 * kInvSqrt2);
    const double cw = std::cos(w0);
    const double a0 = 1.0 + alpha;
    m_filter.b0 = static_cast<float>((1.0 - cw) / 2.0 / a0);
    m_filter.b1 = static_cast<float>((1.0 - cw) / a0);
    m_filter.b2 = m_filter.b0;
    m_filter.a1 = static_cast<float>(-2.0 * cw / a0);
    m_filter.a2 = static_cast<float>((1.0 - alpha) / a0);
}

float ClientDelay::readTap(float d, int ch) const noexcept
{
    // Fractional read d samples behind the write head, interpolating
    // between the two neighbouring frames.
    const int   di   = static_cast<int>(d);
    const float frac = d - static_cast<float>(di);
    int a = m_ringWrite - di;
    while (a < 0) a += m_ringCap;
    int b = a - 1;
    if (b < 0) b += m_ringCap;
    return m_ring[a * 2 + ch] + (m_ring[b * 2 + ch] - m_ring[a * 2 + ch]) * frac;
}

void ClientDelay::process(float* interleaved, int frames, int channels) noexcept
{
    if (frames <= 0) return;
    if (channels != 1 && channels != 2) return;
    if (m_ringCap <= 2) return;  // not prepared

    recacheIfDirty();
    const bool active = m_atomics.enabled.load(std::memory_order_acquire)
        && m_mode != static_cast<int>(Mode::Off);

    // Back on after off or bypass: start from silence, not from audio that
    // was left in the line when it went off.
    if (active && !m_wasActive) {
        std::fill(m_ring.begin(), m_ring.end(), 0.0f);
        m_filter.clear();
        m_primed = false;
    }
    m_wasActive = active;

    float inPeakLin  = 0.0f;
    float outPeakLin = 0.0f;

    if (!m_primed) {
        m_delaySamples = m_targetDelaySamples;
        m_primed = true;
    }

    const float dryGain = m_dryGain;
    const float wetGain = m_wetGain;
    const float target  = m_targetDelaySamples;
    const float coef    = m_smoothCoef;
    const int   taps    = (m_mode == static_cast<int>(Mode::Multiple)) ? kMultipleTaps : 1;

    for (int f = 0; f < frames; ++f) {
        const float inL = interleaved[f * channels];
        const float inR = (channels == 2) ? interleaved[f * channels + 1] : inL;

        const float inAbs = std::max(std::fabs(inL), std::fabs(inR));
        if (inAbs > inPeakLin) inPeakLin = inAbs;

        if (!active) {
            if (inAbs > outPeakLin) outPeakLin = inAbs;
            continue;
        }

        m_ring[m_ringWrite * 2]     = inL;
        m_ring[m_ringWrite * 2 + 1] = inR;

        m_delaySamples += (target - m_delaySamples) * coef;

        float echoL = 0.0f;
        float echoR = 0.0f;
        for (int t = 0; t < taps; ++t) {
            const float d = m_delaySamples * static_cast<float>(t + 1);
            echoL += kTapGain[t] * readTap(d, 0);
            echoR += kTapGain[t] * readTap(d, 1);
        }
        echoL = m_filter.run(echoL, 0);
        echoR = m_filter.run(echoR, 1);

        m_ringWrite = (m_ringWrite + 1) % m_ringCap;

        const float outL = inL * dryGain + echoL * wetGain;
        const float outR = inR * dryGain + echoR * wetGain;

        interleaved[f * channels] = outL;
        if (channels == 2) interleaved[f * channels + 1] = outR;

        const float oAbs = std::max(std::fabs(outL), std::fabs(outR));
        if (oAbs > outPeakLin) outPeakLin = oAbs;
    }

    m_inputPeakDb.store(linToDb(std::max(inPeakLin, 1e-6f)),
                        std::memory_order_relaxed);
    m_outputPeakDb.store(linToDb(std::max(outPeakLin, 1e-6f)),
                         std::memory_order_relaxed);
}

} // namespace AetherSDR
