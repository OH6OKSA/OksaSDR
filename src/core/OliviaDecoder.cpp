#include "OliviaDecoder.h"

#include "LogManager.h"

#include <algorithm>
#include <cmath>

namespace AetherSDR {

OliviaDecoder::OliviaDecoder(QObject* parent)
    : QObject(parent)
{}

OliviaDecoder::~OliviaDecoder()
{
    stop();
}

void OliviaDecoder::start()
{
    if (m_running) {
        return;
    }
    m_running = true;
    m_paramsChanged = true;
    resetInput();
    auto* worker = QThread::create([this]() { decodeLoop(); });
    worker->setObjectName("OliviaDecoder");
    m_workerThread.reset(worker);
    worker->start();
    qCDebug(lcDsp) << "OliviaDecoder: started" << m_tones.load() << "/" << m_bandwidth.load() << "at" << m_centreHz.load();
}

void OliviaDecoder::stop()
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
}

void OliviaDecoder::setMode(int tones, int bandwidth)
{
    if (m_tones.load() == tones && m_bandwidth.load() == bandwidth) {
        return;
    }
    m_tones = tones;
    m_bandwidth = bandwidth;
    m_paramsChanged = true;
}

void OliviaDecoder::setCentreHz(double hz)
{
    hz = std::clamp(hz, 200.0, 3300.0);
    if (std::abs(m_centreHz.load() - hz) < 0.5) {
        return;
    }
    m_centreHz = hz;
    m_paramsChanged = true;
}

void OliviaDecoder::setThreshold(double snr)
{
    m_threshold = snr;
}

void OliviaDecoder::setLocked(bool locked)
{
    if (m_locked.exchange(locked) != locked) {
        m_paramsChanged = true;
    }
}

void OliviaDecoder::feedAudio(const QByteArray& pcm24kStereoFloat)
{
    if (!m_running || pcm24kStereoFloat.size() % (2 * sizeof(float)) != 0 || pcm24kStereoFloat.size() > kRingCapacity * 2) {
        return;
    }
    const auto* src = reinterpret_cast<const float*>(pcm24kStereoFloat.constData());
    const int frames = pcm24kStereoFloat.size() / (2 * static_cast<int>(sizeof(float)));
    QByteArray mono(frames * static_cast<int>(sizeof(float)), Qt::Uninitialized);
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

void OliviaDecoder::feedPcmBlock(const DecoderPcmBlock& block)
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

void OliviaDecoder::appendMono(const QByteArray& mono, const PcmEpochLease& source, bool typed, bool discontinuity)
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

int OliviaDecoder::bufferedMs() const
{
    QMutexLocker lock(&m_bufMutex);
    return static_cast<int>(m_ringBuf.size() / static_cast<int>(sizeof(float)) * 1000 / static_cast<int>(kSampleRate));
}

void OliviaDecoder::resetInput()
{
    QMutexLocker lock(&m_bufMutex);
    ++m_inputGeneration;
    m_ringBuf.clear();
    m_source = {};
    m_typedSource = false;
}

void OliviaDecoder::decodeLoop()
{
    constexpr int kChunkSamples = 1200;  // 50 ms
    constexpr int kChunkBytes = kChunkSamples * static_cast<int>(sizeof(float));
    quint64 workerGeneration = m_inputGeneration.load();
    int statsTick = 0;
    while (m_running) {
        if (m_paramsChanged.exchange(false)) {
            m_rx.setParams(m_tones.load(), m_bandwidth.load(), m_centreHz.load(), kSampleRate, m_locked.load() ? 2 : 8);
            m_rx.reset();
        }
        QByteArray chunk;
        quint64 generation = 0;
        PcmEpochLease source;
        bool typed = false;
        {
            QMutexLocker lock(&m_bufMutex);
            if (m_ringBuf.size() < kChunkBytes) {
                lock.unlock();
                QThread::msleep(20);
                continue;
            }
            chunk = m_ringBuf.left(kChunkBytes);
            m_ringBuf.remove(0, kChunkBytes);
            generation = m_inputGeneration.load();
            source = m_source;
            typed = m_typedSource;
        }
        if (workerGeneration != generation) {
            workerGeneration = generation;
            m_rx.reset();
            statsTick = 0;
        }
        const auto current = [this, generation, source, typed] {
            return m_running && m_inputGeneration.load() == generation && (!typed || source.current());
        };
        if (!current()) {
            continue;
        }
        m_rx.setThreshold(m_threshold.load());
        m_rx.process(reinterpret_cast<const float*>(chunk.constData()), kChunkSamples);
        const QString text = m_rx.takeText();
        const double snr = m_rx.signalToNoise();
        if (!text.isEmpty()) {
            const float s = float(snr);
            QMetaObject::invokeMethod(this, [this, current, text, s] {
                if (current()) {
                    emit textDecoded(text, s);
                }
            }, Qt::QueuedConnection);
        }
        if (++statsTick >= 10) {
            statsTick = 0;
            const double offset = m_rx.frequencyOffset();
            const bool locked = snr >= std::max(3.0, m_threshold.load());
            QMetaObject::invokeMethod(this, [this, current, offset, snr, locked] {
                if (current()) {
                    emit statsUpdated(offset, float(snr), locked);
                }
            }, Qt::QueuedConnection);
        }
    }
}

} // namespace AetherSDR
