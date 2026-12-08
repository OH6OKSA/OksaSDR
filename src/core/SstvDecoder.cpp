#include "SstvDecoder.h"

#include "LogManager.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace AetherSDR {

using namespace sstv;

namespace {
constexpr double kMs = 24.0;   // samples a millisecond at 24 kHz
// The sync detector: 2.5 ms of frequency averaged, low under 1275 Hz, high
// again over 1350 Hz (Robot36 v2's thresholds between 1200 and 1500 Hz).
constexpr int kAvgLen = 61;
constexpr double kSyncLowHz = 1275.0;
constexpr double kSyncHighHz = 1350.0;
// The width classes of sync pulses: Martin 4.862, Pasokon P3 5.208 and
// Wraase 5.5225 ms; Robot B/W 7 and P5 7.813; Scottie and Robot 9, P7
// 10.417 (and a VIS break, 10); PD 20.
int widthClass(double ms)
{
    if (ms >= 3.5 && ms < 6.3) return 0;
    if (ms >= 6.3 && ms < 8.4) return 1;
    if (ms >= 8.4 && ms < 11.5) return 2;
    if (ms >= 15.0 && ms < 25.0) return 3;
    return -1;
}
} // namespace

SstvDecoder::SstvDecoder(QObject* parent)
    : QObject(parent)
{}

SstvDecoder::~SstvDecoder()
{
    stop();
}

void SstvDecoder::start()
{
    if (m_running) {
        return;
    }
    m_running = true;
    resetInput();
    auto* worker = QThread::create([this]() { decodeLoop(); });
    worker->setObjectName("SstvDecoder");
    m_workerThread.reset(worker);
    worker->start();
    qCDebug(lcDsp) << "SstvDecoder: started";
}

void SstvDecoder::stop()
{
    if (!m_running) {
        return;
    }
    m_running = false;
    resetInput();
    if (m_workerThread) {
        m_workerThread->wait();
        m_workerThread.reset();
    }
    qCDebug(lcDsp) << "SstvDecoder: stopped";
}

void SstvDecoder::setModeLock(const QString& id)
{
    QMutexLocker lock(&m_lockMutex);
    m_lockId = id;
}

void SstvDecoder::finishNow()
{
    m_finishNow = true;
}

void SstvDecoder::feedAudio(const QByteArray& pcm24kStereoFloat)
{
    if (!m_running || pcm24kStereoFloat.size() % (2 * sizeof(float)) != 0 || pcm24kStereoFloat.size() > kRingCapacity * 2) {
        return;
    }
    const auto* src = reinterpret_cast<const float*>(pcm24kStereoFloat.constData());
    const int frames = pcm24kStereoFloat.size() / (2 * int(sizeof(float)));
    QByteArray mono(frames * int(sizeof(float)), Qt::Uninitialized);
    auto* dst = reinterpret_cast<float*>(mono.data());
    for (int i = 0; i < frames; ++i) {
        if (!std::isfinite(src[2 * i]) || !std::isfinite(src[2 * i + 1])) {
            resetInput();
            return;
        }
        dst[i] = src[2 * i] * 0.5f + src[2 * i + 1] * 0.5f;
    }
    appendMono(mono, {}, false, false);
}

void SstvDecoder::feedPcmBlock(const DecoderPcmBlock& block)
{
    if (!m_running || !block.current() || block.samples.size() > PcmFrame::kMaxFrames) {
        return;
    }
    for (float sample : block.samples) {
        if (!std::isfinite(sample)) {
            resetInput();
            return;
        }
    }
    appendMono(QByteArray(reinterpret_cast<const char*>(block.samples.constData()),
                          block.samples.size() * sizeof(float)),
               block.source, true, block.discontinuity);
}

void SstvDecoder::appendMono(const QByteArray& mono, const PcmEpochLease& source, bool typed, bool discontinuity)
{
    QMutexLocker lock(&m_bufMutex);
    if (!m_running || (typed && !source.current())) {
        return;
    }
    if (discontinuity || typed != m_typedSource || (typed && source.stream() != m_source.stream())
        || (typed && m_ringBuf.size() + mono.size() > kRingCapacity)) {
        ++m_inputGeneration;
        m_ringBuf.clear();
    }
    m_source = source;
    m_typedSource = typed;
    m_ringBuf.append(mono);
    if (!typed && m_ringBuf.size() > kRingCapacity) {
        m_ringBuf.remove(0, m_ringBuf.size() - kRingCapacity);
    }
}

int SstvDecoder::bufferedMs() const
{
    QMutexLocker lock(&m_bufMutex);
    return int(m_ringBuf.size() / int(sizeof(float)) * 1000 / int(kRate));
}

void SstvDecoder::resetInput()
{
    QMutexLocker lock(&m_bufMutex);
    ++m_inputGeneration;
    m_ringBuf.clear();
    m_source = {};
    m_typedSource = false;
}

void SstvDecoder::resetDsp()
{
    // A 2 ms low-pass around the mixed-down 1900 Hz: +-900 Hz passes 1000
    // to 2800 Hz, the VIS bits to white (Robot36 v2's band).
    constexpr int taps = 49;
    constexpr double cutoff = 900.0 / kRate;
    m_lowpass.assign(taps, 0.0f);
    double sum = 0.0;
    for (int k = 0; k < taps; ++k) {
        const double m = k - (taps - 1) / 2.0;
        const double sinc = m == 0.0 ? 2.0 * cutoff : std::sin(2.0 * std::numbers::pi * cutoff * m) / (std::numbers::pi * m);
        const double blackman = 0.42 - 0.5 * std::cos(2.0 * std::numbers::pi * k / (taps - 1))
                                + 0.08 * std::cos(4.0 * std::numbers::pi * k / (taps - 1));
        m_lowpass[size_t(k)] = float(sinc * blackman);
        sum += sinc * blackman;
    }
    for (float& c : m_lowpass) {
        c = float(c / sum);
    }
    m_mixed.assign(2 * taps, {0.0f, 0.0f});
    m_mixedPos = 0;
    m_mixPhase = 0.0;
    m_prevBase = {1.0f, 0.0f};
    m_hist.assign(size_t(kHistLen), float(kLeaderHz));
    m_n = 0;
    m_avgBuf.assign(kAvgLen, float(kLeaderHz));
    m_avgPos = 0;
    m_avgSum = kAvgLen * kLeaderHz;
    m_low = false;
    for (auto& r : m_recent) {
        r.clear();
    }
    m_breakEnd = -1;
    m_offsetHz = 0.0;
    m_mode = nullptr;
    m_image = QImage();
    m_lastStats = 0;
    m_lastUpdate = 0;
}

double SstvDecoder::meanHz(double from, double to) const
{
    qint64 a = qint64(std::floor(from));
    qint64 b = qint64(std::ceil(to));
    if (b <= a) {
        b = a + 1;
    }
    // Only what the history holds: not before its first sample (a VIS break
    // or a sync in the first 300 ms after a start reaches back past it, and
    // a negative index read outside the buffer: beta 137 crashed so on
    // Android 17's checked memory) and not older than 9 s.
    a = std::max({a, qint64(0), m_n - kHistLen + 1});
    b = std::min(b, m_n);
    if (b <= a) {
        return kLeaderHz;
    }
    double sum = 0.0;
    for (qint64 i = a; i < b; ++i) {
        sum += hzAt(i);
    }
    return sum / double(b - a);
}

void SstvDecoder::processSample(float x)
{
    // Mix 1900 Hz down to 0 and low-pass.
    const std::complex<float> lo(float(std::cos(m_mixPhase)), float(-std::sin(m_mixPhase)));
    m_mixPhase += 2.0 * std::numbers::pi * kLeaderHz / kRate;
    if (m_mixPhase > 2.0 * std::numbers::pi) {
        m_mixPhase -= 2.0 * std::numbers::pi;
    }
    const int taps = int(m_lowpass.size());
    const std::complex<float> mixed = x * lo;
    m_mixed[size_t(m_mixedPos)] = mixed;
    m_mixed[size_t(m_mixedPos + taps)] = mixed;
    m_mixedPos = (m_mixedPos + 1) % taps;
    std::complex<float> base{0.0f, 0.0f};
    const std::complex<float>* w = &m_mixed[size_t(m_mixedPos)];
    for (int k = 0; k < taps; ++k) {
        base += w[k] * m_lowpass[size_t(k)];
    }
    // The frequency: the phase step from the last sample.
    const std::complex<float> step = base * std::conj(m_prevBase);
    m_prevBase = base;
    double hz = kLeaderHz + std::atan2(double(step.imag()), double(step.real())) * kRate / (2.0 * std::numbers::pi);
    hz = std::clamp(hz, 900.0, 2900.0);
    m_hist[size_t(m_n % kHistLen)] = float(hz);
    ++m_n;

    // The sync detector on a 2.5 ms average.
    m_avgSum += hz - m_avgBuf[size_t(m_avgPos)];
    m_avgBuf[size_t(m_avgPos)] = float(hz);
    m_avgPos = (m_avgPos + 1) % kAvgLen;
    const double avg = m_avgSum / kAvgLen;
    if (!m_low && avg < kSyncLowHz) {
        m_low = true;
        // A step from 1500 Hz crosses 1275 when 3/4 of the window is in it.
        m_lowStart = m_n - qint64(0.75 * kAvgLen);
    } else if (m_low && avg > kSyncHighHz) {
        m_low = false;
        // And 1350 back up when half of it has left the pulse.
        const qint64 end = m_n - kAvgLen / 2;
        const double widthMs = double(end - m_lowStart) / kMs;
        if (widthMs >= 3.0 && widthMs <= 80.0) {
            const double inner = std::min(1.5 * kMs, widthMs * kMs / 4.0);
            const double hzIn = meanHz(double(m_lowStart) + inner, double(end) - inner);
            const double off = hzIn - kSyncHz;
            if (std::abs(off) <= 120.0) {
                onSync({end, widthMs, off});
            }
        }
    }
    // A VIS break waits for its leader and bits to arrive.
    if (m_breakEnd >= 0 && m_n >= m_breakEnd + qint64((kLeaderMs + 10 * kVisBitMs + 60.0) * kMs)) {
        tryVis();
    }
}

void SstvDecoder::onSync(const SyncPulse& p)
{
    // A 10 ms pulse may be a VIS break.
    if (p.widthMs >= 7.0 && p.widthMs <= 13.0) {
        m_breakEnd = p.end;
    }
    const int cls = widthClass(p.widthMs);
    if (cls >= 0) {
        m_offsetHz = 0.9 * m_offsetHz + 0.1 * p.offsetHz;
    }
    // The picture being received: this line's sync, if it is where one is due.
    // Lines whose audio has all come are read first: a sync right after a
    // line's last pixel (Robot B/W has no gap) arrives in the same 10 ms as
    // that line's end, and would read as one line late.
    if (m_mode) {
        advanceLines();
    }
    if (m_mode) {
        if (std::abs(p.widthMs - m_mode->syncMs) <= std::max(2.5, 0.25 * m_mode->syncMs)) {
            const double tol = std::clamp(0.05 * m_lineLen, 5.0 * kMs, 30.0 * kMs);
            if (std::abs(double(p.end) - m_lineRef) <= tol) {
                m_lineRef = double(p.end);
                m_lineRefMeasured = true;
                m_imageOffsetHz = 0.85 * m_imageOffsetHz + 0.15 * p.offsetHz;
                // The sender's clock: the line length as its syncs come, within
                // 1 % of the mode's (a sound card's error is a few 0.1 %).
                if (m_lastMeasuredLine >= 0 && m_line > m_lastMeasuredLine) {
                    const double each = (double(p.end) - m_lastMeasuredEnd) / (m_line - m_lastMeasuredLine);
                    const double nominal = m_mode->lineMs * kMs;
                    if (std::abs(each - nominal) < 0.01 * nominal) {
                        m_lineLen = 0.8 * m_lineLen + 0.2 * each;
                    }
                }
                m_lastMeasuredEnd = double(p.end);
                m_lastMeasuredLine = m_line;
            }
        }
        return;
    }
    if (cls < 0) {
        return;
    }
    // Without a VIS: five syncs of a width a line apart name the mode.
    auto& recent = m_recent[size_t(cls)];
    recent.push_back(p);
    if (recent.size() > 5) {
        recent.erase(recent.begin());
    }
    if (recent.size() < 5) {
        return;
    }
    double mean = 0.0;
    for (size_t i = 1; i < recent.size(); ++i) {
        mean += double(recent[i].end - recent[i - 1].end);
    }
    mean /= 4.0;
    double var = 0.0;
    for (size_t i = 1; i < recent.size(); ++i) {
        const double d = double(recent[i].end - recent[i - 1].end) - mean;
        var += d * d;
    }
    if (std::sqrt(var / 4.0) > 1.0 * kMs) {
        return;
    }
    QString lockId;
    {
        QMutexLocker lock(&m_lockMutex);
        lockId = m_lockId;
    }
    const Mode* best = nullptr;
    double bestDist = 1e9;
    for (const Mode& m : modes()) {
        if (widthClass(m.syncMs) != cls || (!lockId.isEmpty() && m.id != lockId)) {
            continue;
        }
        const double dist = std::abs(mean - m.lineMs * kMs);
        if (dist <= std::max(1.0 * kMs, 0.003 * m.lineMs * kMs) && dist < bestDist) {
            best = &m;
            bestDist = dist;
        }
    }
    if (!best) {
        return;
    }
    double off = 0.0;
    for (const SyncPulse& s : recent) {
        off += s.offsetHz;
    }
    // The oldest of the five starts the picture (its top is lost: no VIS).
    const double first = double(recent.front().end);
    recent.clear();
    startImage(*best, first, false, off / 5.0);
    m_lineLen = mean;
}

void SstvDecoder::tryVis()
{
    const double breakEnd = double(m_breakEnd);
    m_breakEnd = -1;
    const double breakStart = breakEnd - kBreakMs * kMs;
    const double before = meanHz(breakStart - 250.0 * kMs, breakStart - 20.0 * kMs);
    const double after = meanHz(breakEnd + 20.0 * kMs, breakEnd + 280.0 * kMs);
    if (std::abs(before - kLeaderHz) > 90.0 || std::abs(after - kLeaderHz) > 90.0) {
        return;
    }
    const double off = after - kLeaderHz;
    // The start bit: where the leader falls toward 1200 Hz.
    double startBit = breakEnd + kLeaderMs * kMs;
    for (double i = breakEnd + 270.0 * kMs; i < breakEnd + 330.0 * kMs; i += 1.0) {
        if (meanHz(i, i + 1.0 * kMs) - off < (kLeaderHz + kSyncHz) / 2.0) {
            startBit = i;
            break;
        }
    }
    double bits[10];
    for (int j = 0; j < 10; ++j) {
        const double a = startBit + (j * kVisBitMs + 5.0) * kMs;
        bits[j] = meanHz(a, a + (kVisBitMs - 10.0) * kMs) - off;
    }
    if (std::abs(bits[0] - kSyncHz) > 90.0 || std::abs(bits[9] - kSyncHz) > 90.0) {
        return;
    }
    int code = 0;
    int ones = 0;
    for (int j = 1; j <= 8; ++j) {
        if (std::abs(bits[j] - kVisOneHz) > 90.0 && std::abs(bits[j] - kVisZeroHz) > 90.0) {
            return;
        }
        const bool one = bits[j] < (kVisOneHz + kVisZeroHz) / 2.0;
        ones += one;
        if (j <= 7 && one) {
            code |= 1 << (j - 1);
        }
    }
    const Mode* mode = modeByVis(code);
    // Even parity; Robot 12 B/W's is odd (slowrx's note).
    const bool parityOk = (ones % 2 == 0) != (mode && mode->id == QLatin1String("R12BW"));
    if (!mode || !parityOk) {
        qCDebug(lcDsp) << "SstvDecoder: VIS" << code << (mode ? "parity error" : "unknown");
        return;
    }
    {
        QMutexLocker lock(&m_lockMutex);
        if (!m_lockId.isEmpty() && mode->id != m_lockId) {
            return;
        }
    }
    // The first line's sync ends a sync after the stop bit (Scottie: after
    // its start sync, green and blue).
    const double stopEnd = startBit + 10.0 * kVisBitMs * kMs;
    if (m_mode) {
        finishImage(false, "a new VIS");
    }
    startImage(*mode, stopEnd + mode->firstSyncMs * kMs, true, off);
}

void SstvDecoder::startImage(const Mode& mode, double firstSyncEnd, bool vis, double offsetHz)
{
    m_mode = &mode;
    m_vis = vis;
    m_image = QImage(mode.width, mode.height, QImage::Format_RGB32);
    m_image.fill(Qt::black);
    m_line = 0;
    m_lineRef = firstSyncEnd;
    m_lineRefMeasured = false;
    m_lineLen = mode.lineMs * kMs;
    m_unsynced = 0;
    m_lastMeasuredEnd = -1.0;
    m_lastMeasuredLine = -1;
    m_imageOffsetHz = offsetHz;
    m_r36HaveEven = false;
    m_maxEndMs = 0.0;
    m_minBeginMs = 0.0;
    for (const Segment& s : mode.segments) {
        m_maxEndMs = std::max(m_maxEndMs, s.beginMs + s.lengthMs);
        m_minBeginMs = std::min(m_minBeginMs, s.beginMs);
    }
    m_lastUpdate = m_n;
    for (auto& r : m_recent) {
        r.clear();
    }
    qCInfo(lcDsp).noquote() << "SstvDecoder:" << mode.name << (vis ? "(VIS)" : "(no VIS)")
                            << "offset" << QString::number(offsetHz, 'f', 1) << "Hz";
    emit imageStarted(mode.id, mode.name, vis, mode.width, mode.height);
}

void SstvDecoder::finishImage(bool complete, const char* why)
{
    if (!m_mode) {
        return;
    }
    const Mode* mode = m_mode;
    m_mode = nullptr;
    qCInfo(lcDsp).noquote() << "SstvDecoder:" << mode->name << (complete ? "complete" : "ended at line")
                            << m_line << "of" << mode->scanLines() << "(" << why << ")";
    // At least a tenth of it, or it was noise.
    if (complete || m_line >= std::max(8, mode->scanLines() / 10)) {
        emit imageFinished(m_image, mode->id, m_vis, complete, m_imageOffsetHz);
    }
    m_image = QImage();
}

void SstvDecoder::advanceLines()
{
    if (m_finishNow.exchange(false) && m_mode) {
        finishImage(false, "stopped");
    }
    while (m_mode && double(m_n) > m_lineRef + (m_maxEndMs + 3.0) * kMs) {
        decodeLine(m_line, m_lineRef);
        const bool measured = m_lineRefMeasured;
        m_unsynced = measured ? 0 : m_unsynced + 1;
        ++m_line;
        m_lineRef += m_lineLen;
        m_lineRefMeasured = false;
        if (m_line >= m_mode->scanLines()) {
            emit imageUpdated(m_image, m_line, m_mode->scanLines());
            finishImage(true, "all lines");
            break;
        }
        // The signal has gone: the lines since its last sync are noise.
        if (m_unsynced >= 30) {
            const int rowsPer = m_mode->linesPerSync * m_mode->repeat;
            const int blankFrom = std::max(0, (m_line - m_unsynced + 2) * rowsPer);
            for (int y = blankFrom; y < m_image.height(); ++y) {
                std::fill_n(reinterpret_cast<QRgb*>(m_image.scanLine(y)), m_image.width(), qRgb(0, 0, 0));
            }
            m_line -= m_unsynced - 2;
            finishImage(false, "no sync for 30 lines");
            break;
        }
    }
    if (m_mode && m_n - m_lastUpdate >= qint64(0.25 * kRate)) {
        m_lastUpdate = m_n;
        emit imageUpdated(m_image, m_line, m_mode->scanLines());
    }
}

void SstvDecoder::decodeLine(int line, double syncEnd)
{
    const Mode& m = *m_mode;
    const double off = m_imageOffsetHz;
    std::array<std::vector<double>, 4> ch;
    bool even = (line % 2) == 0;
    for (const Segment& s : m.segments) {
        if (s.kind == Segment::Tone) {
            // Robot 36: the separator says which chroma follows.
            if (s.hz == 0.0) {
                const double hz = meanHz(syncEnd + (s.beginMs + 0.5) * kMs, syncEnd + (s.beginMs + s.lengthMs - 0.5) * kMs) - off;
                if (std::abs(hz - kBlackHz) < 250.0) {
                    even = true;
                } else if (std::abs(hz - kWhiteHz) < 250.0) {
                    even = false;
                }
            }
            continue;
        }
        auto& out = ch[size_t(s.channel)];
        out.resize(size_t(m.width));
        const double px = s.lengthMs * kMs / m.width;
        const double begin = syncEnd + s.beginMs * kMs;
        for (int x = 0; x < m.width; ++x) {
            const double hz = meanHz(begin + x * px, begin + (x + 1) * px) - off;
            out[size_t(x)] = std::clamp((hz - kBlackHz) / (kWhiteHz - kBlackHz), 0.0, 1.0) * 255.0;
        }
    }
    const auto put = [this](int y, int x, int r, int g, int b) {
        if (y >= 0 && y < m_image.height()) {
            reinterpret_cast<QRgb*>(m_image.scanLine(y))[x] = qRgb(r, g, b);
        }
    };
    const auto c8 = [](double v) { return std::clamp(int(std::lround(v)), 0, 255); };
    const int rowsPer = m.linesPerSync * m.repeat;
    switch (m.color) {
    case Color::GBR:
    case Color::RGB:
    case Color::BW:
        for (int x = 0; x < m.width; ++x) {
            int r, g, b;
            if (m.color == Color::GBR) {
                r = c8(ch[2][size_t(x)]); g = c8(ch[0][size_t(x)]); b = c8(ch[1][size_t(x)]);
            } else if (m.color == Color::RGB) {
                r = c8(ch[0][size_t(x)]); g = c8(ch[1][size_t(x)]); b = c8(ch[2][size_t(x)]);
            } else {
                r = g = b = c8(ch[0][size_t(x)]);
            }
            for (int k = 0; k < rowsPer; ++k) {
                put(line * rowsPer + k, x, r, g, b);
            }
        }
        break;
    case Color::Robot72:
        for (int x = 0; x < m.width; ++x) {
            int r, g, b;
            yuvToRgb(ch[0][size_t(x)], ch[2][size_t(x)], ch[1][size_t(x)], r, g, b);
            put(line, x, r, g, b);
        }
        break;
    case Color::PD:
        for (int x = 0; x < m.width; ++x) {
            int r, g, b;
            yuvToRgb(ch[0][size_t(x)], ch[2][size_t(x)], ch[1][size_t(x)], r, g, b);
            put(2 * line, x, r, g, b);
            yuvToRgb(ch[3][size_t(x)], ch[2][size_t(x)], ch[1][size_t(x)], r, g, b);
            put(2 * line + 1, x, r, g, b);
        }
        break;
    case Color::Robot36:
        if (even) {
            // Y and V now (the picture shows it, U neutral), U with the odd line.
            m_r36Y = ch[0];
            m_r36V = ch[1];
            m_r36HaveEven = true;
            for (int x = 0; x < m.width; ++x) {
                int r, g, b;
                yuvToRgb(ch[0][size_t(x)], 128.0, ch[1][size_t(x)], r, g, b);
                put(line, x, r, g, b);
            }
        } else {
            for (int x = 0; x < m.width; ++x) {
                const double v = m_r36HaveEven ? m_r36V[size_t(x)] : 128.0;
                int r, g, b;
                if (m_r36HaveEven) {
                    yuvToRgb(m_r36Y[size_t(x)], ch[1][size_t(x)], v, r, g, b);
                    put(line - 1, x, r, g, b);
                }
                yuvToRgb(ch[0][size_t(x)], ch[1][size_t(x)], v, r, g, b);
                put(line, x, r, g, b);
            }
            m_r36HaveEven = false;
        }
        break;
    }
}

void SstvDecoder::decodeLoop()
{
    constexpr int kChunkSamples = 240;   // 10 ms
    constexpr int kChunkBytes = kChunkSamples * int(sizeof(float));
    resetDsp();
    quint64 workerGeneration = m_inputGeneration.load();
    while (m_running) {
        QByteArray chunk;
        quint64 generation = 0;
        {
            QMutexLocker lock(&m_bufMutex);
            if (m_ringBuf.size() < kChunkBytes) {
                lock.unlock();
                if (m_finishNow.load() && m_mode) {
                    advanceLines();
                }
                QThread::msleep(10);
                continue;
            }
            chunk = m_ringBuf.left(kChunkBytes);
            m_ringBuf.remove(0, kChunkBytes);
            generation = m_inputGeneration.load();
        }
        if (workerGeneration != generation) {
            workerGeneration = generation;
            if (m_mode) {
                finishImage(false, "the input restarted");
            }
            resetDsp();
        }
        const auto* s = reinterpret_cast<const float*>(chunk.constData());
        for (int i = 0; i < kChunkSamples; ++i) {
            processSample(s[i]);
        }
        advanceLines();
        if (m_n - m_lastStats >= qint64(0.5 * kRate)) {
            m_lastStats = m_n;
            emit statsUpdated(m_mode ? m_imageOffsetHz : m_offsetHz, m_mode != nullptr);
        }
    }
    if (m_mode) {
        finishImage(false, "the decoder stopped");
    }
}

} // namespace AetherSDR
