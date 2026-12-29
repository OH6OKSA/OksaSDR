#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

namespace AetherSDR {

// Client-side TX delay ("Delay W2IHY EQ plus"): a classic short delay mixed
// under the dry voice, after the effects section of the W2IHY EQplus. Julius
// W2IHY advised on it; it is not endorsed or tested by him.
//
// The effect switch is the EQplus's 1 / OFF / 2:
//   2 (Single)   one echo, the classic slapback / doubling (the default;
//                at 10-40 ms it is not heard as a repeat, it thickens the
//                voice and adds presence);
//   1 (Multiple) a few echoes at 1, 2, 3 and 4 times the delay, each quieter;
//   Off          the voice passes through untouched.
// As in the EQplus, the delay itself only delays: the echo is mixed outside
// it, and then low-passed (the EQplus's anti-aliasing filter after its delay
// chip), so the echo is a little softer than a clean digital copy. The
// filter acts on the echo only; the dry voice is neither delayed nor
// filtered, so the stage adds no TX latency. No feedback path: it never
// rings.
//
// UI thread writes atomics + bumps a version; the audio thread recaches per
// block; no locks or allocations in process(). Time changes glide (one-pole
// smoothed, linearly interpolated read) so turning the knob does not click.
class ClientDelay {
public:
    enum class Mode : int { Off = 0, Multiple = 1, Single = 2 };

    static constexpr float kMaxTimeMs       = 80.0f;
    static constexpr float kDefaultTimeMs   = 25.0f;
    static constexpr float kDefaultMix      = 0.25f;   // echo ~12 dB under the voice
    static constexpr Mode  kDefaultMode     = Mode::Single;
    static constexpr float kMinFilterHz     = 1500.0f;
    static constexpr float kMaxFilterHz     = 8000.0f;
    static constexpr float kDefaultFilterHz = 3500.0f;
    static constexpr int   kMultipleTaps    = 4;

    ClientDelay();
    ~ClientDelay() = default;

    ClientDelay(const ClientDelay&)            = delete;
    ClientDelay& operator=(const ClientDelay&) = delete;

    // Main thread — call before first process() and on sample-rate change.
    void prepare(double sampleRate);

    void  setEnabled(bool on) noexcept;
    bool  isEnabled() const noexcept;

    void  setTimeMs(float ms) noexcept;     float timeMs() const noexcept;     // 0..80
    void  setMix(float m) noexcept;         float mix() const noexcept;        // 0..1
    void  setMode(Mode m) noexcept;         Mode  mode() const noexcept;
    void  setFilterHz(float hz) noexcept;   float filterHz() const noexcept;   // 1500..8000

    // Audio thread — process in place.  channels must be 1 or 2.
    void process(float* interleaved, int frames, int channels) noexcept;
    void reset() noexcept;

    // UI-thread meter snapshots.
    float inputPeakDb() const noexcept;
    float outputPeakDb() const noexcept;

    double sampleRate() const noexcept { return m_sampleRate; }

private:
    struct Atomics {
        std::atomic<bool>     enabled{false};
        std::atomic<float>    timeMs{kDefaultTimeMs};
        std::atomic<float>    mix{kDefaultMix};
        std::atomic<int>      mode{static_cast<int>(kDefaultMode)};
        std::atomic<float>    filterHz{kDefaultFilterHz};
        std::atomic<uint64_t> version{0};
    };

    // RBJ biquad low-pass (Butterworth Q), one state pair per channel.
    struct Biquad {
        float b0{1.0f}, b1{0.0f}, b2{0.0f}, a1{0.0f}, a2{0.0f};
        float z1[2]{0.0f, 0.0f};
        float z2[2]{0.0f, 0.0f};
        float run(float x, int ch) noexcept
        {
            const float y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
        void clear() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
    };

    void recacheIfDirty() noexcept;
    float readTap(float d, int ch) const noexcept;

    double  m_sampleRate{48000.0};
    Atomics m_atomics;

    // Recached per block.
    float m_targetDelaySamples{0.0f};
    float m_dryGain{1.0f};
    float m_wetGain{0.0f};
    int   m_mode{static_cast<int>(kDefaultMode)};
    Biquad m_filter;

    // Audio-thread state.
    float m_delaySamples{0.0f};   // smoothed toward m_targetDelaySamples
    float m_smoothCoef{0.0f};     // per-sample one-pole coefficient
    bool  m_primed{false};        // first block snaps instead of gliding
    bool  m_wasActive{false};     // to start clean after off / bypass

    // Stereo-interleaved ring buffer sized for kMultipleTaps × kMaxTimeMs
    // (+ interpolation).
    std::vector<float> m_ring;    // frames × 2
    int m_ringCap{0};             // capacity in frames
    int m_ringWrite{0};

    uint64_t m_lastVersion{0};

    std::atomic<float> m_inputPeakDb{-120.0f};
    std::atomic<float> m_outputPeakDb{-120.0f};
};

} // namespace AetherSDR
