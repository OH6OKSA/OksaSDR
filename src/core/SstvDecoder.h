#pragma once

#include "DecoderPcmAdapter.h"
#include "SstvModes.h"

#include <QByteArray>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QThread>

#include <array>
#include <atomic>
#include <complex>
#include <memory>
#include <vector>

namespace AetherSDR {

// SSTV pictures from a slice's receive audio (roadmap 327), on a worker
// thread as PskDecoder. After Robot36 v2's decoder (Ahmet Inan, 0BSD): the
// audio mixed down from 1900 Hz and low-pass filtered, its frequency read
// sample by sample (FM); sync pulses found by their 1200 Hz and sorted by
// their width (5, 7, 9, 10, 20 ms); the mode from the VIS header, or
// without one from the line length between five consistent syncs; every
// scan line placed by its own sync (the sender's clock error followed as
// it goes), a missing sync predicted from the last ones. The tuning error
// is measured on the syncs and the VIS leader and taken out.
//
// Usage:
//   decoder.start();
//   connect(&audio, &DecoderAudioModel::pcmReady, &decoder, &SstvDecoder::feedPcmBlock);
//   connect(&decoder, &SstvDecoder::imageFinished, ...);
class SstvDecoder : public QObject {
    Q_OBJECT

public:
    explicit SstvDecoder(QObject* parent = nullptr);
    ~SstvDecoder() override;

    void start();
    void stop();
    bool isRunning() const { return m_running; }

    // A mode's id to take only that one ("" every mode).
    void setModeLock(const QString& id);
    // Audio fed but not decoded yet (ms): a test's feed paces itself by it.
    int bufferedMs() const;

public slots:
    // Stereo float at 24 kHz (a test feed), as PskDecoder's.
    void feedAudio(const QByteArray& pcm24kStereoFloat);
    void feedPcmBlock(const AetherSDR::DecoderPcmBlock& block);
    void resetInput();
    // The picture being received ends now (the operator's Stop).
    void finishNow();

signals:
    void imageStarted(const QString& modeId, const QString& modeName, bool vis, int width, int height);
    // The picture so far, about four times a second while it comes.
    void imageUpdated(const QImage& image, int linesDone, int linesTotal);
    // complete: every line arrived (else the signal ended or a new picture
    // began first).
    void imageFinished(const QImage& image, const QString& modeId, bool vis, bool complete, double offsetHz);
    // About twice a second: the tuning error read on the syncs (Hz, + when
    // the signal is high) and whether a picture is being received.
    void statsUpdated(double offsetHz, bool receiving);

private:
    struct SyncPulse { qint64 end; double widthMs; double offsetHz; };

    void appendMono(const QByteArray& mono, const PcmEpochLease& source, bool typed, bool discontinuity);
    void decodeLoop();
    void resetDsp();
    void processSample(float x);
    void onSync(const SyncPulse& p);
    void tryVis();
    void startImage(const sstv::Mode& mode, double firstSyncEnd, bool vis, double offsetHz);
    void finishImage(bool complete, const char* why);
    void advanceLines();
    void decodeLine(int line, double syncEnd);
    double meanHz(double from, double to) const;   // sample indexes, the frequency history
    // index >= 0: meanHz keeps it inside the history.
    float hzAt(qint64 index) const { return m_hist[size_t(index % kHistLen)]; }

    static constexpr double kRate = 24000.0;
    static constexpr int kRingCapacity = int(kRate) * int(sizeof(float)) * 4;   // 4 s mono input
    static constexpr qint64 kHistLen = qint64(kRate) * 9;                       // 9 s of frequency

    // Input, as PskDecoder's.
    std::unique_ptr<QThread> m_workerThread;
    mutable QMutex m_bufMutex;
    QByteArray m_ringBuf;
    PcmEpochLease m_source;
    bool m_typedSource = false;
    std::atomic<quint64> m_inputGeneration{0};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_finishNow{false};
    QMutex m_lockMutex;
    QString m_lockId;

    // Worker thread only.
    std::vector<float> m_lowpass;                  // complex FIR taps (real), 2 ms
    std::vector<std::complex<float>> m_mixed;      // its input, each sample twice
    int m_mixedPos = 0;
    double m_mixPhase = 0.0;
    std::complex<float> m_prevBase{1.0f, 0.0f};
    std::vector<float> m_hist;                     // the frequency (Hz) per sample, a ring
    qint64 m_n = 0;                                // samples processed
    // The sync detector: a 2.5 ms average of the frequency.
    std::vector<float> m_avgBuf;
    int m_avgPos = 0;
    double m_avgSum = 0.0;
    bool m_low = false;
    qint64 m_lowStart = 0;
    double m_lowHzSum = 0.0;
    int m_lowCount = 0;
    // The last syncs of each width, for a mode without a VIS.
    std::array<std::vector<SyncPulse>, 5> m_recent;
    // A VIS break (10 ms at 1200 Hz) waiting for its leader and bits.
    qint64 m_breakEnd = -1;
    double m_offsetHz = 0.0;                       // the syncs' tuning error, averaged
    // The picture being received.
    const sstv::Mode* m_mode = nullptr;
    bool m_vis = false;
    QImage m_image;
    int m_line = 0;              // the next scan line to decode
    double m_lineRef = 0.0;      // its sync's end (sample, fractional)
    bool m_lineRefMeasured = false;
    double m_lineLen = 0.0;      // samples a line, as the sender's clock runs
    double m_maxEndMs = 0.0;     // a line's last pixel after its sync's end
    double m_minBeginMs = 0.0;   // its first (Scottie: before the sync)
    int m_unsynced = 0;          // lines in a row without their sync
    double m_lastMeasuredEnd = -1.0;   // the last sync found, and its line,
    int m_lastMeasuredLine = -1;       // for the sender's clock (slant)
    double m_imageOffsetHz = 0.0;
    qint64 m_lastUpdate = 0;
    // Robot 36: the even line's Y and V wait for the odd line's U.
    std::vector<double> m_r36Y, m_r36V;
    bool m_r36HaveEven = false;
    qint64 m_lastStats = 0;
};

} // namespace AetherSDR
