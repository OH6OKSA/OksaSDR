#pragma once

#include "SstvModes.h"

#include <QImage>
#include <QVector>

namespace AetherSDR::sstv {

// A picture as SSTV audio (roadmap 327): the VIS header and the mode's
// scan lines as one phase-continuous FM tone, mono float at the sample
// rate given. Rendered a scan line at a time (read()), so a 5-minute
// PD-290 is never all in memory. The picture is scaled to the mode's size
// as it is (the caller crops or pads it first).
class SstvEncoder {
public:
    SstvEncoder(const QImage& image, const Mode& mode, double sampleRate = 24000.0, bool vis = true,
                float amplitude = 0.7f);

    const Mode& mode() const { return m_mode; }
    // The whole transmission in samples, and how much is sent so far.
    qint64 totalSamples() const { return m_totalSamples; }
    qint64 samplesDone() const { return m_sample; }
    double totalSeconds() const { return m_totalSamples / m_rate; }
    bool atEnd() const { return m_sample >= m_totalSamples; }

    // The next samples, up to max; 0 at the end.
    int read(float* out, int max);
    // All of it (tests, short modes).
    QVector<float> renderAll();

    // The scan line being sent now (for a progress line), 0-based.
    int lineNow() const { return m_lineNow; }

private:
    struct Tone { double hz; double ms; };
    void buildHeader();
    void buildLine(int line);
    bool refill();
    double level(int line, int channel, int x) const;

    Mode m_mode;
    QImage m_image;   // RGB32 at the mode's size
    double m_rate;
    bool m_vis;
    float m_amp;
    qint64 m_totalSamples = 0;
    qint64 m_sample = 0;        // samples written
    double m_timeMs = 0.0;      // where the tones queued so far end
    double m_phase = 0.0;
    QVector<Tone> m_tones;      // queued, in order
    int m_toneIndex = 0;
    double m_toneEndMs = 0.0;
    int m_nextLine = 0;         // the next scan line to queue
    int m_lineNow = 0;
    bool m_headerQueued = false;
    // Per line, the Y / U / V of each pixel for the YUV modes (U, V the two
    // lines' average where the mode sends one chroma for two).
    QVector<double> m_y0, m_y1, m_u, m_v;
};

} // namespace AetherSDR::sstv
