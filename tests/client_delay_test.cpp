// Standalone test harness for ClientDelay DSP ("Delay W2IHY EQ plus":
// setting 2 one echo, setting 1 four, the echo low-passed).
// Build: CMake target `client_delay_test`.  Exit 0 = pass.

#include "core/ClientDelay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using AetherSDR::ClientDelay;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int    kBlockSize  = 128;

int g_failed = 0;

void report(const char* name, bool ok, const std::string& detail = {})
{
    std::printf("%s %-58s %s\n",
                ok ? "[ OK ]" : "[FAIL]",
                name,
                detail.c_str());
    if (!ok) ++g_failed;
}

std::vector<float> makeImpulse(int frames, float amplitude = 0.8f)
{
    std::vector<float> buf(frames * 2, 0.0f);
    buf[0] = amplitude;
    buf[1] = amplitude;
    return buf;
}

void processBlocks(ClientDelay& d, std::vector<float>& buf, int channels = 2)
{
    const int frames = static_cast<int>(buf.size() / channels);
    for (int off = 0; off < frames; off += kBlockSize) {
        const int n = std::min(kBlockSize, frames - off);
        d.process(buf.data() + off * channels, n, channels);
    }
}

// Sum of the left channel over [from, to): the filter has unity gain at DC,
// so a filtered impulse echo still sums to the echo's level.
float sumLeft(const std::vector<float>& buf, int from, int to)
{
    float s = 0.0f;
    for (int i = from; i < to && i < static_cast<int>(buf.size() / 2); ++i) s += buf[i * 2];
    return s;
}

float maxAbsLeft(const std::vector<float>& buf, int from, int to)
{
    float m = 0.0f;
    for (int i = from; i < to && i < static_cast<int>(buf.size() / 2); ++i)
        m = std::max(m, std::fabs(buf[i * 2]));
    return m;
}

int peakFrame(const std::vector<float>& buf, int from, int to)
{
    int best = from;
    for (int i = from; i < to && i < static_cast<int>(buf.size() / 2); ++i) {
        if (std::fabs(buf[i * 2]) > std::fabs(buf[best * 2])) best = i;
    }
    return best;
}

void testDefaults()
{
    ClientDelay d;
    report("defaults: 25 ms, 25 %, setting 2, 3.5 kHz, off",
           d.timeMs() == 25.0f && d.mix() == 0.25f
               && d.mode() == ClientDelay::Mode::Single
               && d.filterHz() == 3500.0f && !d.isEnabled());
}

void testDisabledIsBitExact()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    auto buf = makeImpulse(4800);
    const auto ref = buf;
    processBlocks(d, buf);
    report("disabled stage leaves audio untouched", buf == ref);
}

void testOffIsBitExact()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setMode(ClientDelay::Mode::Off);
    auto buf = makeImpulse(4800);
    const auto ref = buf;
    processBlocks(d, buf);
    report("switch at OFF leaves audio untouched", buf == ref);
}

void testSingleEcho()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    auto buf = makeImpulse(9600);
    processBlocks(d, buf);

    const int at = static_cast<int>(std::lround(0.025 * kSampleRate));
    const float dry = buf[0];
    const float echo = sumLeft(buf, at - 2, at + 240);
    const int peak = peakFrame(buf, 10, 4800);
    char detail[112];
    std::snprintf(detail, sizeof detail, "dry %.4f echo %.4f peak at %d (echo from %d)",
                  dry, echo, peak, at);
    report("setting 2: one echo at 25 ms, 25 % under a trimmed voice",
           std::fabs(dry - 0.8f * 0.875f) < 1e-5f
               && std::fabs(echo - 0.8f * 0.25f) < 2e-3f
               && peak >= at && peak <= at + 8,
           detail);
    const float before = maxAbsLeft(buf, 1, at - 2);
    const float tail = maxAbsLeft(buf, at + 480, 9600);
    std::snprintf(detail, sizeof detail, "before %.2e tail %.2e", before, tail);
    report("setting 2: nothing before the echo, no repeat after it",
           before < 1e-6f && tail < 1e-4f, detail);
}

void testMultipleEchoes()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setMode(ClientDelay::Mode::Multiple);
    d.setTimeMs(20.0f);
    d.setMix(0.5f);
    auto buf = makeImpulse(9600);
    processBlocks(d, buf);

    const int step = static_cast<int>(std::lround(0.020 * kSampleRate));
    const float want[4] = {1.0f, 0.55f, 0.30f, 0.17f};
    bool ok = true;
    std::string detail;
    for (int t = 0; t < 4; ++t) {
        const int at = step * (t + 1);
        const float e = sumLeft(buf, at - 2, at + 240);
        const float expect = 0.8f * 0.5f * want[t];
        char one[40];
        std::snprintf(one, sizeof one, "%.3f/%.3f ", e, expect);
        detail += one;
        if (std::fabs(e - expect) > 3e-3f) ok = false;
    }
    report("setting 1: four echoes, each quieter", ok, detail);
    const float tail = maxAbsLeft(buf, step * 5 + 480, 9600);
    report("setting 1: nothing after the fourth (no feedback)", tail < 1e-4f);
}

// The echo of a 6 kHz tone, with the dry part taken away (mix 1: dry × 0.5).
float echoOfTone(float filterHz)
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setMix(1.0f);
    d.setTimeMs(10.0f);
    d.setFilterHz(filterHz);
    const int frames = 9600;
    std::vector<float> buf(frames * 2);
    for (int i = 0; i < frames; ++i) {
        const float s = 0.5f * static_cast<float>(
            std::sin(6.283185307179586 * 6000.0 * i / kSampleRate));
        buf[i * 2] = buf[i * 2 + 1] = s;
    }
    const auto in = buf;
    processBlocks(d, buf);
    float peak = 0.0f;
    for (int i = 4800; i < frames; ++i)
        peak = std::max(peak, std::fabs(buf[i * 2] - 0.5f * in[i * 2]));
    return peak;
}

void testFilterSoftensTheEcho()
{
    const float dull = echoOfTone(1500.0f);
    const float clean = echoOfTone(8000.0f);
    char detail[64];
    std::snprintf(detail, sizeof detail, "6 kHz echo: %.3f at 1.5k, %.3f at 8k", dull, clean);
    // 2nd order: about -24 dB two octaves above 1.5 kHz; little loss below 8 kHz.
    report("filter: a lower setting softens the echo's top end",
           dull < 0.05f && clean > 0.25f, detail);
}

void testClamps()
{
    ClientDelay d;
    d.setTimeMs(120.0f);
    const bool t = d.timeMs() == ClientDelay::kMaxTimeMs;
    d.setMix(1.5f);
    const bool m = d.mix() == 1.0f;
    d.setFilterHz(500.0f);
    const bool lo = d.filterHz() == ClientDelay::kMinFilterHz;
    d.setFilterHz(20000.0f);
    const bool hi = d.filterHz() == ClientDelay::kMaxFilterHz;
    d.setMode(static_cast<ClientDelay::Mode>(7));
    const bool mo = d.mode() == ClientDelay::kDefaultMode;
    report("time, level, filter and switch stay in range", t && m && lo && hi && mo);
}

void testLongestFits()
{
    // Setting 1 at 80 ms reaches back 320 ms.
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setMode(ClientDelay::Mode::Multiple);
    d.setTimeMs(80.0f);
    d.setMix(1.0f);
    auto buf = makeImpulse(24000);
    processBlocks(d, buf);
    const int at = static_cast<int>(std::lround(0.320 * kSampleRate));
    const float e = sumLeft(buf, at - 2, at + 240);
    char detail[48];
    std::snprintf(detail, sizeof detail, "4th echo %.4f", e);
    report("80 ms on setting 1: the fourth echo fits the buffer",
           std::fabs(e - 0.8f * 0.17f) < 3e-3f, detail);
}

void testTimeChangeGlides()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setMix(0.5f);
    d.setTimeMs(5.0f);
    const int frames = 24000;
    std::vector<float> buf(frames * 2);
    for (int i = 0; i < frames; ++i) {
        const float s = 0.5f * static_cast<float>(
            std::sin(6.283185307179586 * 300.0 * i / kSampleRate));
        buf[i * 2] = buf[i * 2 + 1] = s;
    }
    for (int off = 0; off < frames; off += kBlockSize) {
        if (off == frames / 2) d.setTimeMs(45.0f);
        d.process(buf.data() + off * 2, std::min(kBlockSize, frames - off), 2);
    }
    float maxStep = 0.0f;
    for (int i = 1; i < frames; ++i) {
        maxStep = std::max(maxStep, std::fabs(buf[i * 2] - buf[(i - 1) * 2]));
    }
    char detail[48];
    std::snprintf(detail, sizeof detail, "max step %.4f", maxStep);
    report("time change glides without a click", maxStep < 0.05f, detail);
}

void testCleanRestart()
{
    // Audio in the line when it is switched off must not come out when it
    // is switched on again.
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    std::vector<float> buf(4800 * 2);
    for (int i = 0; i < 4800; ++i) buf[i * 2] = buf[i * 2 + 1] = (i % 7) * 0.1f - 0.3f;
    processBlocks(d, buf);
    d.setEnabled(false);
    std::vector<float> quiet(480 * 2, 0.0f);
    processBlocks(d, quiet);
    d.setEnabled(true);
    std::vector<float> after(4800 * 2, 0.0f);
    processBlocks(d, after);
    report("back on after off: no old audio comes out", maxAbsLeft(after, 0, 4800) < 1e-7f);
}

void testMono()
{
    ClientDelay d;
    d.prepare(kSampleRate);
    d.setEnabled(true);
    d.setTimeMs(10.0f);
    std::vector<float> buf(2400, 0.0f);
    buf[0] = 0.8f;
    processBlocks(d, buf, 1);
    float e = 0.0f;
    for (int i = 478; i < 720; ++i) e += buf[i];
    report("mono input gets its echo", std::fabs(e - 0.2f) < 2e-3f);
}

} // namespace

int main()
{
    testDefaults();
    testDisabledIsBitExact();
    testOffIsBitExact();
    testSingleEcho();
    testMultipleEchoes();
    testFilterSoftensTheEcho();
    testClamps();
    testLongestFits();
    testTimeChangeGlides();
    testCleanRestart();
    testMono();
    std::printf("%s\n", g_failed ? "FAILED" : "PASSED");
    return g_failed ? 1 : 0;
}
