// RSID, ported from fldigi's src/rsid/rsid.cxx and rsid_defs.cxx
// (Copyright (C) 2008-2012 Dave Freese W1HKJ, 2009-2012 Stelios Bounanos
// M0GLD, 2012 John Douyere VK2ETA; GNU GPL v3 or later, as OksaSDR). The
// encoder, the tone plan, the search and the codes are fldigi's; the FFT,
// the resampling and the framing around them are OksaSDR's (roadmap 467).

#include "RsidCodec.h"

#include "DecoderPcmAdapter.h"
#include "Resampler.h"

#include <QLoggingCategory>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace AetherSDR {

namespace {

// fldigi's GF(16) multiplication table and the code's generator indices.
constexpr int kSquares[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    0, 2, 4, 6, 8, 10, 12, 14, 9, 11, 13, 15, 1, 3, 5, 7,
    0, 3, 6, 5, 12, 15, 10, 9, 1, 2, 7, 4, 13, 14, 11, 8,
    0, 4, 8, 12, 9, 13, 1, 5, 11, 15, 3, 7, 2, 6, 10, 14,
    0, 5, 10, 15, 13, 8, 7, 2, 3, 6, 9, 12, 14, 11, 4, 1,
    0, 6, 12, 10, 1, 7, 13, 11, 2, 4, 14, 8, 3, 5, 15, 9,
    0, 7, 14, 9, 5, 2, 11, 12, 10, 13, 4, 3, 15, 8, 1, 6,
    0, 8, 9, 1, 11, 3, 2, 10, 15, 7, 6, 14, 4, 12, 13, 5,
    0, 9, 11, 2, 15, 6, 4, 13, 7, 14, 12, 5, 8, 1, 3, 10,
    0, 10, 13, 7, 3, 9, 14, 4, 6, 12, 11, 1, 5, 15, 8, 2,
    0, 11, 15, 4, 7, 12, 8, 3, 14, 5, 1, 10, 9, 2, 6, 13,
    0, 12, 1, 13, 2, 14, 3, 15, 4, 8, 5, 9, 6, 10, 7, 11,
    0, 13, 3, 14, 6, 11, 5, 8, 12, 1, 15, 2, 10, 7, 9, 4,
    0, 14, 5, 11, 10, 4, 15, 1, 13, 3, 8, 6, 7, 9, 2, 12,
    0, 15, 7, 8, 14, 1, 9, 6, 5, 10, 2, 13, 11, 4, 12, 3};
constexpr int kIndices[12] = {2, 4, 8, 9, 11, 15, 7, 14, 5, 10, 13, 3};

// A symbol: 1024 samples at 11025 Hz (fldigi's RSID_SYMLEN).
constexpr double kSymbolSeconds = 1024.0 / RsidCodec::kSampleRate;
// fldigi's medium detector setting (RsID_label_type 1).
constexpr int kHammingResolution = 1;
// The passband searched: 200-3000 Hz (fldigi's wide search, kept to the
// slice's filter).
constexpr double kLowHz = 200.0;
constexpr double kHighHz = 3000.0;

void fftInPlace(QVector<std::complex<double>>& a)
{
    const int n = a.size();
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * M_PI / len;
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (int i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (int k = 0; k < len / 2; ++k) {
                const std::complex<double> u = a[i + k];
                const std::complex<double> v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

} // namespace

const QVector<RsidCodec::Mode>& RsidCodec::modes()
{
    // fldigi's codes (rsid_defs.cxx) for the modes the Digi tab has.
    static const QVector<Mode> kModes{
        {1, "PSK31"}, {2, "PSK63"},
        {39, "RTTY 45"}, {40, "RTTY 50"}, {41, "RTTY 75"},
        {203, "Olivia 4/125"}, {75, "Olivia 4/250"}, {74, "Olivia 4/500"}, {229, "Olivia 4/1000"}, {238, "Olivia 4/2000"},
        {163, "Olivia 8/125"}, {69, "Olivia 8/250"}, {72, "Olivia 8/500"}, {116, "Olivia 8/1000"}, {214, "Olivia 8/2000"},
        {70, "Olivia 16/500"}, {73, "Olivia 16/1000"}, {234, "Olivia 16/2000"},
        {71, "Olivia 32/1000"}, {221, "Olivia 32/2000"}, {211, "Olivia 64/2000"}};
    return kModes;
}

int RsidCodec::codeFor(const QString& name)
{
    for (const Mode& m : modes()) {
        if (name == QLatin1String(m.name)) {
            return m.code;
        }
    }
    return -1;
}

QString RsidCodec::nameFor(int code)
{
    for (const Mode& m : modes()) {
        if (m.code == code) {
            return QString::fromLatin1(m.name);
        }
    }
    return QString();
}

void RsidCodec::encode(int code, unsigned char rsid[kSymbols])
{
    rsid[0] = static_cast<unsigned char>(code >> 8);
    rsid[1] = static_cast<unsigned char>((code >> 4) & 0x0f);
    rsid[2] = static_cast<unsigned char>(code & 0x0f);
    for (int i = 3; i < kSymbols; ++i) {
        rsid[i] = 0;
    }
    for (int i = 0; i < 12; ++i) {
        for (int j = kSymbols - 1; j > 0; --j) {
            rsid[j] = static_cast<unsigned char>(rsid[j - 1] ^ kSquares[(rsid[j] << 4) + kIndices[i]]);
        }
        rsid[0] = static_cast<unsigned char>(kSquares[(rsid[0] << 4) + kIndices[i]]);
    }
}

QByteArray RsidCodec::burst(int code, double centreHz, double sampleRate, double amplitude, bool reverse)
{
    unsigned char rsid[kSymbols];
    encode(code, rsid);
    const int symlen = static_cast<int>(std::floor(kSymbolSeconds * sampleRate));
    QByteArray out;
    out.resize(static_cast<int>((5 + kSymbols + 5) * symlen * sizeof(float)));
    out.fill('\0');
    auto* f = reinterpret_cast<float*>(out.data());
    // As fldigi: the lowest tone 7 tone spacings below the centre.
    const double fr = centreHz - kSampleRate * 7.0 / 1024.0;
    double phase = 0.0;
    int at = 5 * symlen;
    for (int i = 0; i < kSymbols; ++i) {
        const int tone = reverse ? 15 - rsid[i] : rsid[i];
        const double freq = fr + tone * kSampleRate / 1024.0;
        const double incr = 2.0 * M_PI * freq / sampleRate;
        for (int j = 0; j < symlen; ++j) {
            phase += incr;
            if (phase > 2.0 * M_PI) {
                phase -= 2.0 * M_PI;
            }
            f[at++] = static_cast<float>(amplitude * std::sin(phase));
        }
    }
    return out;
}

RsidDetector::RsidDetector(QObject* parent)
    : QObject(parent)
{
    m_input.fill(0.0f, kBufferSize);
    m_window.resize(kArraySize);
    for (int i = 0; i < kArraySize; ++i) {
        // fldigi's hamming(x): 0.54 - 0.46 cos(2 pi x).
        m_window[i] = 0.54 - 0.46 * std::cos(2.0 * M_PI * i / kArraySize);
    }
    m_fft.resize(kArraySize);
    m_ampl.fill(0.0, kFftSize);
    m_buckets.fill(0, kTimes * kFftSize);
    const QVector<RsidCodec::Mode>& ms = RsidCodec::modes();
    m_codes.resize(ms.size() * RsidCodec::kSymbols);
    for (int i = 0; i < ms.size(); ++i) {
        RsidCodec::encode(ms[i].code, m_codes.data() + i * RsidCodec::kSymbols);
    }
}

RsidDetector::~RsidDetector() = default;

void RsidDetector::setEnabled(bool on)
{
    if (on == m_enabled) {
        return;
    }
    m_enabled = on;
    reset();
}

void RsidDetector::reset()
{
    std::fill(m_input.begin(), m_input.end(), 0.0f);
    std::fill(m_ampl.begin(), m_ampl.end(), 0.0);
    std::fill(m_buckets.begin(), m_buckets.end(), 0);
    m_inptr = kFftSize;
}

void RsidDetector::feedPcmBlock(const DecoderPcmBlock& block)
{
    if (!m_enabled || block.samples.isEmpty()) {
        return;
    }
    if (block.discontinuity) {
        reset();
    }
    feedMono(block.samples.constData(), block.samples.size(), DecoderPcmBlock::kSampleRateHz);
}

void RsidDetector::feedMono(const float* samples, int count, double sampleRate)
{
    if (!m_enabled || count <= 0) {
        return;
    }
    if (std::abs(sampleRate - m_inputRate) > 0.5 || !m_down) {
        m_inputRate = sampleRate;
        m_down = std::make_unique<Resampler>(sampleRate, RsidCodec::kSampleRate, std::max(4096, count));
    }
    // In blocks the resampler takes.
    constexpr int kChunk = 4096;
    for (int at = 0; at < count; at += kChunk) {
        const int n = std::min(kChunk, count - at);
        const QByteArray out = m_down->process(samples + at, n);
        process11025(reinterpret_cast<const float*>(out.constData()), static_cast<int>(out.size() / sizeof(float)));
    }
}

void RsidDetector::process11025(const float* samples, int count)
{
    while (count > 0) {
        const int n = std::min(count, kBufferSize - m_inptr);
        std::memcpy(m_input.data() + m_inptr, samples, n * sizeof(float));
        m_inptr += n;
        samples += n;
        count -= n;
        while (m_inptr >= kArraySize) {
            // A find resets the buffer (as fldigi does): the rest comes anew.
            if (search()) {
                break;
            }
            std::memmove(m_input.data(), m_input.data() + kFftSamples, (kBufferSize - kFftSamples) * sizeof(float));
            m_inptr -= kFftSamples;
        }
    }
}

void RsidDetector::calculateBuckets(int begin, int end)
{
    // fldigi's CalculateBuckets: for each bin (every other one), which of
    // the next kTimes bins is the strongest, in tone steps.
    double ampMax = 0.0;
    int bucketMax = begin - 2;
    int* row = m_buckets.data() + (kTimes - 1) * kFftSize;
    for (int i = begin; i < end; i += 2) {
        if (bucketMax == i - 2) {
            ampMax = m_ampl[i];
            bucketMax = i;
            for (int j = i + 2; j < i + kTimes + 2; j += 2) {
                if (m_ampl[j] > ampMax) {
                    ampMax = m_ampl[j];
                    bucketMax = j;
                }
            }
        } else {
            const int j = i + kTimes;
            if (m_ampl[j] > ampMax) {
                ampMax = m_ampl[j];
                bucketMax = j;
            }
        }
        row[i] = (bucketMax - i) >> 1;
    }
}

int RsidDetector::hammingDistance(int bucket, const unsigned char* code) const
{
    int dist = 0;
    for (int i = 0, j = 1; i < RsidCodec::kSymbols; ++i, j += 2) {
        if (m_buckets[j * kFftSize + bucket] != code[i]) {
            if (++dist > kHammingResolution) {
                break;
            }
        }
    }
    return dist;
}

bool RsidDetector::search()
{
    const double bpf = kArraySize / RsidCodec::kSampleRate;
    int binLow = std::max(3, static_cast<int>(kLowHz * bpf) - RsidCodec::kSymbols);
    int binHigh = std::min(kFftSize - 32, static_cast<int>(kHighHz * bpf) + RsidCodec::kSymbols);
    if (m_reverse) {
        const int lo = kFftSize - binHigh;
        binHigh = kFftSize - binLow;
        binLow = lo;
    }
    for (int i = 0; i < kArraySize; ++i) {
        m_fft[i] = std::complex<double>(m_input[i] * m_window[i], 0.0);
    }
    fftInPlace(m_fft);
    constexpr double pscale = 4.0 / (double(kFftSize) * kFftSize);
    for (int i = 0; i < kFftSize; ++i) {
        const double p = std::norm(m_fft[i]) * pscale;
        m_ampl[m_reverse ? kFftSize - 1 - i : i] = p;
    }
    // The buckets' rows move on by one FFT.
    std::memmove(m_buckets.data(), m_buckets.data() + kFftSize, (kTimes - 1) * kFftSize * sizeof(int));
    std::fill(m_buckets.begin() + (kTimes - 1) * kFftSize, m_buckets.end(), 0);
    int bucketLow = 3;
    int bucketHigh = kFftSize - 32;
    if (m_reverse) {
        const int lo = kFftSize - bucketHigh;
        bucketHigh = kFftSize - bucketLow;
        bucketLow = lo;
    }
    calculateBuckets(bucketLow, bucketHigh - kTimes);
    calculateBuckets(bucketLow + 1, bucketHigh - kTimes);

    // fldigi's search_amp over the codes OksaSDR knows.
    int best = 1000;
    int bestBin = -1;
    int bestCode = -1;
    const QVector<RsidCodec::Mode>& ms = RsidCodec::modes();
    for (int c = 0; c < ms.size() && best > 0; ++c) {
        const unsigned char* code = m_codes.constData() + c * RsidCodec::kSymbols;
        for (int j = binLow; j < binHigh - kTimes; ++j) {
            const int d = hammingDistance(j, code);
            if (d < best) {
                best = d;
                bestCode = ms[c].code;
                bestBin = j;
                if (best == 0) {
                    break;
                }
            }
        }
    }
    if (best > kHammingResolution || bestCode < 0) {
        return false;
    }
    if (m_reverse) {
        bestBin = 1024 - bestBin - 31;
    }
    // fldigi's apply(): the burst's centre in the audio.
    const double centreHz = (bestBin + RsidCodec::kSymbols - 0.5) * RsidCodec::kSampleRate / kArraySize;
    reset();
    emit detected(bestCode, centreHz);
    return true;
}

} // namespace AetherSDR
