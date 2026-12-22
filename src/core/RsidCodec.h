#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

#include <complex>
#include <memory>

namespace AetherSDR {

class Resampler;
struct DecoderPcmBlock;

// RSID (Reed-Solomon identifier), fldigi's mode identifier (OksaSDR roadmap
// 467, asked by Ian Gilchrist VK1HF): a burst of 15 tones out of 16, 10.77 Hz
// apart and 93 ms each (11025 Hz / 1024), sent before a transmission, whose
// sequence is a 12-bit mode code under a Reed-Solomon code over GF(16). A
// receiver that finds it knows the mode and where the signal sits.
// Ported from fldigi's src/rsid/rsid.cxx and rsid_defs.cxx (Dave Freese
// W1HKJ, Stelios Bounanos M0GLD, John Douyere VK2ETA; GNU GPL v3 or later,
// fldigi commit 61b97f4133c488063f3de1795c894d22d5032e8a): the same encoder,
// tone plan, FFT size and window, bucket search and Hamming-distance match
// (fldigi's medium setting: one symbol of 15 may be wrong).
class RsidCodec {
public:
    static constexpr double kSampleRate = 11025.0;
    static constexpr int kSymbols = 15;

    // The modes OksaSDR receives and sends, with fldigi's codes.
    struct Mode {
        int code;
        const char* name;  // "Olivia 8/250", "PSK31", "RTTY 45"
    };
    static const QVector<Mode>& modes();
    static int codeFor(const QString& name);  // -1 when RSID has none
    static QString nameFor(int code);

    // fldigi's cRsId::Encode: the 15 tone numbers (0-15) for a code.
    static void encode(int code, unsigned char out[kSymbols]);
    // A whole burst as fldigi sends it: 5 symbols of silence, the 15 tones
    // centred on centreHz (reverse: the tone order turned for a lower
    // sideband), 5 symbols of silence; float mono at sampleRate.
    static QByteArray burst(int code, double centreHz, double sampleRate, double amplitude, bool reverse = false);
};

// The receiver: a slice's receive audio in, a found mode out. Light enough
// to run on the thread that feeds it (an FFT of 2048 every 46 ms and a
// search of the codes over the passband).
class RsidDetector : public QObject {
    Q_OBJECT
public:
    explicit RsidDetector(QObject* parent = nullptr);
    ~RsidDetector() override;

    void setEnabled(bool on);
    bool isEnabled() const { return m_enabled; }
    // The slice on a lower sideband: the audio's tones run the other way.
    void setReverse(bool reverse) { m_reverse = reverse; }
    void reset();

    void feedPcmBlock(const AetherSDR::DecoderPcmBlock& block);
    // Test feed: float mono at sampleRate.
    void feedMono(const float* samples, int count, double sampleRate);

signals:
    // centreHz: the middle of the burst's tones in the audio, as fldigi
    // puts its modem there.
    void detected(int code, double centreHz);

private:
    static constexpr int kFftSamples = 512;   // a new FFT every this many
    static constexpr int kFftSize = 1024;     // bins used (half the FFT)
    static constexpr int kArraySize = 2048;   // the FFT's length
    static constexpr int kBufferSize = 4096;
    static constexpr int kTimes = RsidCodec::kSymbols * 2;  // fldigi's RSID_NTIMES

    void process11025(const float* samples, int count);
    bool search();
    void calculateBuckets(int begin, int end);
    int hammingDistance(int bucket, const unsigned char* code) const;

    bool m_enabled{false};
    bool m_reverse{false};
    double m_inputRate{0.0};
    std::unique_ptr<Resampler> m_down;
    QVector<float> m_input;      // kBufferSize samples at 11025 Hz
    int m_inptr{kFftSize};
    QVector<double> m_window;
    QVector<std::complex<double>> m_fft;
    QVector<double> m_ampl;
    QVector<int> m_buckets;      // kTimes rows of kFftSize
    QVector<unsigned char> m_codes;  // modes() x kSymbols
};

} // namespace AetherSDR
