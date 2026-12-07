#include "SstvEncoder.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace AetherSDR::sstv {

SstvEncoder::SstvEncoder(const QImage& image, const Mode& mode, double sampleRate, bool vis, float amplitude)
    : m_mode(mode)
    , m_rate(sampleRate)
    , m_vis(vis)
    , m_amp(amplitude)
{
    QImage img = image.isNull() ? QImage(mode.width, mode.height, QImage::Format_RGB32) : image;
    if (image.isNull()) {
        img.fill(Qt::black);
    }
    if (img.width() != mode.width || img.height() != mode.height) {
        img = img.scaled(mode.width, mode.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    m_image = img.convertToFormat(QImage::Format_RGB32);
    double ms = (vis ? kHeaderMs : 0.0) + mode.durationS() * 1000.0;
    m_totalSamples = qint64(std::ceil(ms * m_rate / 1000.0));
}

void SstvEncoder::buildHeader()
{
    if (m_vis) {
        m_tones.append({kLeaderHz, kLeaderMs});
        m_tones.append({kSyncHz, kBreakMs});
        m_tones.append({kLeaderHz, kLeaderMs});
        m_tones.append({kSyncHz, kVisBitMs});   // start bit
        int parity = 0;
        for (int i = 0; i < 7; ++i) {
            const int bit = (m_mode.vis >> i) & 1;
            parity ^= bit;
            m_tones.append({bit ? kVisOneHz : kVisZeroHz, kVisBitMs});
        }
        // Even parity; Robot 12 B/W's is odd (slowrx: its decoders expect it).
        if (m_mode.id == QLatin1String("R12BW")) {
            parity ^= 1;
        }
        m_tones.append({parity ? kVisOneHz : kVisZeroHz, kVisBitMs});
        m_tones.append({kSyncHz, kVisBitMs});   // stop bit
    }
    // Scottie's start sync before its first line.
    if (m_mode.firstSyncMs > m_mode.syncMs) {
        m_tones.append({kSyncHz, m_mode.syncMs});
    }
}

// A channel's level 0..1 for pixel x of scan line `line`.
double SstvEncoder::level(int line, int channel, int x) const
{
    const int rowsPerLine = m_mode.linesPerSync * m_mode.repeat;
    const auto rgb = [this](int row, int col) { return m_image.pixel(col, std::clamp(row, 0, m_image.height() - 1)); };
    switch (m_mode.color) {
    case Color::GBR:
    case Color::RGB: {
        // Repeated lines (Martin M3 / M4): the rows' average.
        int sum = 0;
        for (int r = 0; r < rowsPerLine; ++r) {
            const QRgb p = rgb(line * rowsPerLine + r, x);
            const int c = m_mode.color == Color::GBR ? (channel == 0 ? qGreen(p) : channel == 1 ? qBlue(p) : qRed(p))
                                                       : (channel == 0 ? qRed(p) : channel == 1 ? qGreen(p) : qBlue(p));
            sum += c;
        }
        return sum / (255.0 * rowsPerLine);
    }
    case Color::BW: {
        double sum = 0.0;
        for (int r = 0; r < rowsPerLine; ++r) {
            const QRgb p = rgb(line * rowsPerLine + r, x);
            sum += 0.299 * qRed(p) + 0.587 * qGreen(p) + 0.114 * qBlue(p);
        }
        return sum / (255.0 * rowsPerLine);
    }
    case Color::Robot36:
    case Color::Robot72:
    case Color::PD: {
        double y, u, v;
        if (m_mode.color == Color::PD) {
            // Y of the even row, V and U averaged over both, Y of the odd row.
            if (channel == 0 || channel == 3) {
                rgbToYuv(qRed(rgb(2 * line + (channel == 3), x)), qGreen(rgb(2 * line + (channel == 3), x)),
                         qBlue(rgb(2 * line + (channel == 3), x)), y, u, v);
                return y / 255.0;
            }
            double u0, v0, u1, v1;
            const QRgb a = rgb(2 * line, x), b = rgb(2 * line + 1, x);
            rgbToYuv(qRed(a), qGreen(a), qBlue(a), y, u0, v0);
            rgbToYuv(qRed(b), qGreen(b), qBlue(b), y, u1, v1);
            return (channel == 1 ? (v0 + v1) : (u0 + u1)) / (2.0 * 255.0);
        }
        if (m_mode.color == Color::Robot72) {
            const QRgb p = rgb(line, x);
            rgbToYuv(qRed(p), qGreen(p), qBlue(p), y, u, v);
            return (channel == 0 ? y : channel == 1 ? v : u) / 255.0;
        }
        // Robot 36: Y of this line; the chroma (V on even lines, U on odd)
        // averaged over this line and its pair.
        const QRgb p = rgb(line, x);
        rgbToYuv(qRed(p), qGreen(p), qBlue(p), y, u, v);
        if (channel == 0) {
            return y / 255.0;
        }
        const int pairRow = (line % 2 == 0) ? line + 1 : line - 1;
        const QRgb q = rgb(pairRow, x);
        double y2, u2, v2;
        rgbToYuv(qRed(q), qGreen(q), qBlue(q), y2, u2, v2);
        return (line % 2 == 0 ? (v + v2) : (u + u2)) / (2.0 * 255.0);
    }
    }
    return 0.0;
}

void SstvEncoder::buildLine(int line)
{
    // The line's parts in the order sent: the sync where it lies (Scottie's
    // in the middle), the tones and the pixels.
    struct Part { double begin; double length; double hz; int channel; bool pixels; };
    QVector<Part> parts;
    parts.append({-m_mode.syncMs, m_mode.syncMs, kSyncHz, 0, false});
    for (const Segment& s : m_mode.segments) {
        double hz = s.hz;
        if (s.kind == Segment::Tone && hz == 0.0) {
            hz = line % 2 == 0 ? kBlackHz : kWhiteHz;   // Robot 36's separator
        }
        parts.append({s.beginMs, s.lengthMs, hz, s.channel, s.kind == Segment::Pixels});
    }
    std::sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.begin < b.begin; });
    for (const Part& p : parts) {
        if (!p.pixels) {
            m_tones.append({p.hz, p.length});
            continue;
        }
        const double px = p.length / m_mode.width;
        for (int x = 0; x < m_mode.width; ++x) {
            const double lv = std::clamp(level(line, p.channel, x), 0.0, 1.0);
            m_tones.append({kBlackHz + (kWhiteHz - kBlackHz) * lv, px});
        }
    }
}

bool SstvEncoder::refill()
{
    m_tones.clear();
    m_toneIndex = 0;
    if (!m_headerQueued) {
        m_headerQueued = true;
        buildHeader();
        if (!m_tones.isEmpty()) {
            return true;
        }
    }
    if (m_nextLine >= m_mode.scanLines()) {
        return false;
    }
    m_lineNow = m_nextLine;
    buildLine(m_nextLine++);
    return true;
}

int SstvEncoder::read(float* out, int max)
{
    int n = 0;
    const double twoPiOverRate = 2.0 * std::numbers::pi / m_rate;
    while (n < max && m_sample < m_totalSamples) {
        if (m_toneIndex >= m_tones.size()) {
            if (!refill()) {
                // Rounding left a few samples: the last tone's frequency.
                out[n++] = 0.0f;
                ++m_sample;
                continue;
            }
            m_toneEndMs = m_timeMs + m_tones.at(0).ms;
        }
        const Tone& t = m_tones.at(m_toneIndex);
        const double sampleMs = m_sample * 1000.0 / m_rate;
        if (sampleMs >= m_toneEndMs) {
            // This tone is over: the next one (time kept exactly, so the
            // pixels' fractions of a sample add up).
            m_timeMs = m_toneEndMs;
            ++m_toneIndex;
            if (m_toneIndex < m_tones.size()) {
                m_toneEndMs = m_timeMs + m_tones.at(m_toneIndex).ms;
            }
            continue;
        }
        out[n++] = m_amp * float(std::sin(m_phase));
        m_phase += twoPiOverRate * t.hz;
        if (m_phase > 2.0 * std::numbers::pi) {
            m_phase -= 2.0 * std::numbers::pi;
        }
        ++m_sample;
    }
    return n;
}

QVector<float> SstvEncoder::renderAll()
{
    QVector<float> all(int(m_totalSamples - m_sample));
    int done = 0;
    while (done < all.size()) {
        const int n = read(all.data() + done, all.size() - done);
        if (n <= 0) {
            break;
        }
        done += n;
    }
    all.resize(done);
    return all;
}

} // namespace AetherSDR::sstv
