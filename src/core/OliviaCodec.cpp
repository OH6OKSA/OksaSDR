#include "OliviaCodec.h"

// fldigi's MFSK library warns a lot under modern compilers; it is kept
// unchanged (third_party/fldigi_mfsk/README.aethersdr.md).
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wall"
#pragma clang diagnostic ignored "-Wextra"
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang diagnostic ignored "-Wconversion"
#pragma clang diagnostic ignored "-Wsign-compare"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "../../third_party/fldigi_mfsk/pj_mfsk.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "Resampler.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace AetherSDR {

namespace {
constexpr double kInternalRate = 8000.0;  // fldigi's Olivia rate
// fldigi's start / end tones: four quarter-second steps (SCBLOCKSIZE 512
// x 16 samples at 8 kHz in all), the band's lower and upper edge in turn,
// each with raised-cosine edges an eighth of a step long.
constexpr double kToneSeconds = 512.0 * 16.0 / kInternalRate;

int clampTones(int tones)
{
    int t = 4;
    while (t < tones && t < 64) {
        t *= 2;
    }
    return t;
}

int clampBandwidth(int bw)
{
    int b = 125;
    while (b < bw && b < 2000) {
        b *= 2;
    }
    return b;
}

// fldigi's first-carrier multiplier for a centre frequency (olivia.cxx).
double firstCarrier(int tones, int bandwidth, double centreHz)
{
    const double fcOffset = bandwidth * (1.0 - 0.5 / tones) / 2.0;
    return (centreHz - fcOffset) / 500.0;
}

void appendTones(QByteArray& out, double lowHz, double highHz, double rate, double amplitude)
{
    const int quarter = static_cast<int>(std::lround(kToneSeconds / 4.0 * rate));
    const int edge = quarter / 8;
    const qsizetype at = out.size();
    out.resize(at + qsizetype(4) * quarter * qsizetype(sizeof(float)));
    auto* o = reinterpret_cast<float*>(out.data() + at);
    for (int step = 0; step < 4; ++step) {
        const double hz = (step % 2 == 0) ? lowHz : highHz;
        double phase = 0.0;
        for (int i = 0; i < quarter; ++i) {
            double shape = 1.0;
            if (i < edge) {
                shape = 0.5 * (1.0 - std::cos(M_PI * i / edge));
            } else if (i >= quarter - edge) {
                shape = 0.5 * (1.0 - std::cos(M_PI * (quarter - 1 - i) / edge));
            }
            o[step * quarter + i] = static_cast<float>(amplitude * shape * std::cos(phase));
            phase += 2.0 * M_PI * hz / rate;
        }
    }
}
} // namespace

QString OliviaCodec::sendable(const QString& text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if (u == '\n' || u == '\r' || (u >= 32 && u < 127)) {
            out.append(c);
        } else if (u == '\t') {
            out.append(QLatin1Char(' '));
        } else {
            out.append(QLatin1Char('.'));
        }
    }
    return out;
}

double OliviaCodec::seconds(const QString& text, const Params& params)
{
    const int tones = clampTones(params.tones);
    const int bw = clampBandwidth(params.bandwidth);
    const int bits = static_cast<int>(std::lround(std::log2(tones)));
    // A block of 64 symbols carries BITS characters; a symbol lasts
    // tones / bandwidth seconds.
    const double block = 64.0 * tones / bw;
    const int chars = static_cast<int>(sendable(text).size()) + 1;
    const int blocks = (chars + bits - 1) / bits + 2;  // the encoder's tail
    return blocks * block + (params.startTones ? 2.0 * kToneSeconds : 0.0);
}

QByteArray OliviaCodec::encode(const QString& text, const Params& params, QString* sent)
{
    const int tones = clampTones(params.tones);
    const int bw = clampBandwidth(params.bandwidth);
    MFSK_Transmitter<double> tx;
    tx.Tones = static_cast<size_t>(tones);
    tx.Bandwidth = static_cast<size_t>(bw);
    tx.SampleRate = kInternalRate;
    // The library's own rate converter left a 24 kHz stream undecodable;
    // r8brain (Resampler) takes the 8 kHz audio to the output's rate.
    tx.OutputSampleRate = kInternalRate;
    tx.FirstCarrierMultiplier = static_cast<float>(firstCarrier(tones, bw, params.centreHz));
    tx.Reverse = 0;
    if (tx.Preset() < 0) {
        return {};
    }
    QString body = sendable(text);
    // Lines end CR LF on the air, as fldigi sends them.
    body.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    body.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    body.replace(QLatin1String("\n"), QLatin1String("\r\n"));
    if (sent) {
        *sent = sendable(text);
    }
    QByteArray out;
    const double low = params.centreHz - bw / 2.0;
    const double high = params.centreHz + bw / 2.0;
    if (params.startTones) {
        appendTones(out, low, high, params.sampleRate, params.amplitude);
    }
    tx.Start();
    tx.PutChar(0);  // the transmitter needs a character to start with
    std::vector<double> buffer(tx.MaxOutputLen + 16);
    std::vector<float> block(tx.MaxOutputLen + 16);
    const bool convert = std::abs(params.sampleRate - kInternalRate) > 0.5;
    Resampler up(kInternalRate, params.sampleRate, static_cast<int>(tx.MaxOutputLen + 16));
    qsizetype next = 0;
    bool stopping = false;
    bool endTones = false;
    const QByteArray ascii = body.toLatin1();
    // At most the length a long text could take, as a guard.
    const qsizetype limit = qsizetype(params.sampleRate * (seconds(text, params) + 30.0));
    for (;;) {
        if (!stopping && tx.GetReadReady() < tx.BitsPerSymbol) {
            if (next < ascii.size()) {
                tx.PutChar(static_cast<uint8_t>(ascii.at(next++)));
            } else {
                tx.Stop();
                stopping = true;
            }
        }
        const int len = tx.Output(buffer.data());
        if (len > 0) {
            for (int i = 0; i < len; ++i) {
                block[static_cast<size_t>(i)] = static_cast<float>(buffer[static_cast<size_t>(i)] * params.amplitude);
            }
            if (convert) {
                out.append(up.process(block.data(), len));
            } else {
                out.append(reinterpret_cast<const char*>(block.data()), qsizetype(len) * qsizetype(sizeof(float)));
            }
        }
        if (stopping && !endTones && tx.DoPostambleYet() == 1) {
            endTones = true;
            if (params.startTones) {
                appendTones(out, low, high, params.sampleRate, params.amplitude);
            }
        }
        if (!tx.Running() || out.size() / qsizetype(sizeof(float)) > limit) {
            break;
        }
    }
    return out;
}

struct OliviaCodec::Receiver::Impl {
    MFSK_Receiver<double> rx;
    std::unique_ptr<Resampler> down;  // the input's rate to 8 kHz
    double inputRate{0.0};
    std::vector<double> input;
    QString text;
    bool ready{false};
};

OliviaCodec::Receiver::Receiver()
    : d(std::make_unique<Impl>())
{
}

OliviaCodec::Receiver::~Receiver() = default;

void OliviaCodec::Receiver::setParams(int tones, int bandwidth, double centreHz, double sampleRate, int syncMargin)
{
    const int t = clampTones(tones);
    const int bw = clampBandwidth(bandwidth);
    MFSK_Receiver<double>& rx = d->rx;
    rx.Tones = static_cast<size_t>(t);
    rx.Bandwidth = static_cast<size_t>(bw);
    rx.SyncMargin = static_cast<size_t>(std::clamp(syncMargin, 2, 64));  // fldigi's olivia smargin (8) and sinteg
    rx.SyncIntegLen = 4;
    rx.SampleRate = kInternalRate;
    rx.InputSampleRate = kInternalRate;  // r8brain brings the input here
    if (std::abs(sampleRate - d->inputRate) > 0.5 || !d->down) {
        d->inputRate = sampleRate;
        d->down = std::abs(sampleRate - kInternalRate) > 0.5
                      ? std::make_unique<Resampler>(sampleRate, kInternalRate, 8192)
                      : nullptr;
    }
    rx.FirstCarrierMultiplier = static_cast<float>(firstCarrier(t, bw, centreHz));
    rx.Reverse = 0;
    d->ready = rx.Preset() >= 0;
}

void OliviaCodec::Receiver::setThreshold(double snr)
{
    d->rx.SyncThreshold = snr;
}

void OliviaCodec::Receiver::process(const float* mono, int frames)
{
    if (!d->ready || frames <= 0) {
        return;
    }
    const float* in = mono;
    int n = frames;
    QByteArray converted;
    if (d->down) {
        // At most the converter's block at a time.
        for (int at = 0; at < frames; at += 8192) {
            converted.append(d->down->process(mono + at, std::min(8192, frames - at)));
        }
        in = reinterpret_cast<const float*>(converted.constData());
        n = static_cast<int>(converted.size() / qsizetype(sizeof(float)));
    }
    if (n <= 0) {
        return;
    }
    d->input.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        d->input[static_cast<size_t>(i)] = in[i];
    }
    d->rx.Process(d->input.data(), static_cast<size_t>(n));
    uint8_t c = 0;
    while (d->rx.GetChar(c) > 0) {
        if (c == '\n' || (c >= 32 && c < 127)) {
            d->text.append(QChar(c));
        } else if (c == '\r') {
            // CR LF: the LF makes the line break.
        }
    }
}

QString OliviaCodec::Receiver::takeText()
{
    return std::exchange(d->text, QString());
}

double OliviaCodec::Receiver::signalToNoise() const
{
    return d->ready ? d->rx.SignalToNoiseRatio() : 0.0;
}

double OliviaCodec::Receiver::frequencyOffset() const
{
    return d->ready ? d->rx.FrequencyOffset() : 0.0;
}

void OliviaCodec::Receiver::reset()
{
    if (d->ready) {
        d->rx.Reset();
    }
    d->text.clear();
}

} // namespace AetherSDR
