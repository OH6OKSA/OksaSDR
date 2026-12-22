#pragma once

#include "DecoderPcmAdapter.h"
#include "OliviaCodec.h"

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QThread>

#include <atomic>
#include <memory>

namespace AetherSDR {

// Olivia (OksaSDR roadmap 453) from a slice's receive audio, on a worker
// thread with the same input as PskDecoder: OliviaCodec's receiver (fldigi's
// MFSK library) searching SyncMargin tone spacings around the centre set.
//
// Usage:
//   decoder.setMode(8, 250); decoder.setCentreHz(1500); decoder.start();
//   connect(&audio, &DecoderAudioModel::pcmReady, &decoder, &OliviaDecoder::feedPcmBlock);
//   connect(&decoder, &OliviaDecoder::textDecoded, ...);
class OliviaDecoder : public QObject {
    Q_OBJECT
public:
    explicit OliviaDecoder(QObject* parent = nullptr);
    ~OliviaDecoder() override;

    void start();
    void stop();
    bool isRunning() const { return m_running; }

    void setMode(int tones, int bandwidth);
    void setCentreHz(double hz);
    // The synchroniser's S/N needed to print (0 prints all, noise too).
    void setThreshold(double snr);
    // Roadmap 464 (Ian Gilchrist VK1HF): locked, the receiver keeps to the
    // centre set (2 tone spacings round it) instead of searching 8.
    void setLocked(bool locked);
    double centreHz() const { return m_centreHz; }

    // Test feed: stereo float at 24 kHz.
    void feedAudio(const QByteArray& pcm24kStereoFloat);
    void feedPcmBlock(const AetherSDR::DecoderPcmBlock& block);
    void resetInput();
    int bufferedMs() const;

signals:
    // snr: the synchroniser's (about 3 at the edge of printing).
    void textDecoded(const QString& text, float snr);
    // About twice a second: how far the signal is off the centre, its S/N.
    void statsUpdated(double offsetHz, float snr, bool locked);

private:
    void appendMono(const QByteArray& mono, const PcmEpochLease& source, bool typed, bool discontinuity);
    void decodeLoop();

    static constexpr double kSampleRate = 24000.0;
    static constexpr int kRingCapacity = static_cast<int>(kSampleRate) * sizeof(float) * 4;  // 4 s mono

    std::unique_ptr<QThread> m_workerThread;
    mutable QMutex m_bufMutex;
    QByteArray m_ringBuf;
    PcmEpochLease m_source;
    bool m_typedSource = false;
    std::atomic<quint64> m_inputGeneration{0};

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_paramsChanged{false};
    std::atomic<int> m_tones{8};
    std::atomic<int> m_bandwidth{250};
    std::atomic<double> m_centreHz{1500.0};
    std::atomic<double> m_threshold{0.0};
    std::atomic<bool> m_locked{false};

    // Worker thread only.
    OliviaCodec::Receiver m_rx;
};

} // namespace AetherSDR
