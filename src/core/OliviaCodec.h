#pragma once

#include <QByteArray>
#include <QString>

#include <memory>

namespace AetherSDR {

// Olivia MFSK (Pawel Jalocha's mode: 4-256 tones in 125-2000 Hz, each
// 7-bit character spread over a 64-symbol Walsh-Hadamard block, so text
// comes through far below the noise), on fldigi's MFSK library
// (third_party/fldigi_mfsk) with fldigi's own parameters (olivia.cxx).
// Audio is float mono at sampleRate; the library works at 8 kHz inside.
class OliviaCodec {
public:
    struct Params {
        int tones{8};            // 4, 8, 16, 32, 64
        int bandwidth{250};      // 125, 250, 500, 1000, 2000 Hz
        double centreHz{1500.0}; // the middle of the band in the passband
        double sampleRate{24000.0};
        double amplitude{0.9};
        bool startTones{true};   // fldigi's tones at the band's edges
    };

    // A whole transmission: the start tones, the text, the end tones.
    // What 7-bit ASCII cannot carry goes as '.' (fldigi without 8-bit).
    static QByteArray encode(const QString& text, const Params& params, QString* sent = nullptr);
    static QString sendable(const QString& text);
    // Seconds the text takes on the air (start and end tones included).
    static double seconds(const QString& text, const Params& params);

    // The receiver: audio in, characters out as they are decoded.
    class Receiver {
    public:
        Receiver();
        ~Receiver();
        // Applies at once (a new search).
        // syncMargin: how many tone spacings round the centre the receiver
        // searches (fldigi's Olivia "tune margin", 8 by default; 2 keeps it
        // on the centre, OksaSDR roadmap 464's Lock).
        void setParams(int tones, int bandwidth, double centreHz, double sampleRate, int syncMargin = 8);
        // S/N threshold for printing (fldigi: 3 + squelch / 5); 0 prints all.
        void setThreshold(double snr);
        void process(const float* mono, int frames);
        // Characters decoded since the last call (control characters other
        // than line breaks dropped, as fldigi shows them).
        QString takeText();
        double signalToNoise() const;  // the synchroniser's S/N
        double frequencyOffset() const;  // Hz off the set centre
        void reset();
    private:
        struct Impl;
        std::unique_ptr<Impl> d;
    };
};

} // namespace AetherSDR
