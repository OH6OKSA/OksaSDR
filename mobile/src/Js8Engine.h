#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QTimer>
#include <QVariantMap>

#include <memory>
#include <vector>

namespace AetherSDR { struct DecoderPcmBlock; }
namespace JS8 { class Decoder; }

namespace AetherSDR::mobile {

// JS8 (roadmap 468, Ian Gilchrist VK1HF): JS8Call's Normal mode, 15 s
// periods on UTC like FT8, through the modem and message layer ported from
// JS8Call-improved (third_party/js8call). Receives a slice's audio, decodes
// each period as it ends and turns frames into text; makes the transmit
// audio for a message's frames. Lives on the main thread; the decoder runs
// on its own.
class Js8Engine : public QObject {
    Q_OBJECT
public:
    static constexpr int kRate = 12000;          // the modem's rate
    static constexpr double kPeriodSeconds = 15; // Normal
    static constexpr double kToneSpacingHz = 12000.0 / 1920.0;  // 6.25 Hz
    static constexpr int kSymbols = 79;

    explicit Js8Engine(QObject* parent = nullptr);
    ~Js8Engine() override;

    void setRunning(bool on);
    bool running() const { return m_running; }
    void feed(const AetherSDR::DecoderPcmBlock& block);
    // The receive audio arrives this much after the air (the radio's and the
    // network's delay), as Ft8Engine's.
    void setRxLatencyMs(int ms) { m_rxLatencyMs = ms; }

    // A message as JS8Call builds it: frames of 12 characters with each
    // frame's type bits (first / last / data ...), in transmit order.
    static QList<QPair<QString, int>> frames(const QString& myCall, const QString& myGrid, const QString& selectedCall,
                                             const QString& text);
    // One frame's audio: float mono at 24 kHz, the tones at audioHz and up,
    // continuous phase, a short ramp at each end.
    static QByteArray frameAudio(const QString& frame, int type, double audioHz);
    // The JSC dictionary could be read (the text of most frames needs it).
    static bool dictionaryReady();
    static qint64 periodStartMs(qint64 ms);

signals:
    // utc (HHMMSS), snr, dt (s), freq (Hz in the audio), type (frame bits),
    // frame (12 characters), text (the frame's message), periodMs.
    void decoded(const QVariantMap& frame);
    void periodDecoded(qint64 periodMs, int frames);

private:
    void tick();
    void decodePeriod(qint64 periodMs);

    bool m_running{false};
    int m_rxLatencyMs{0};
    std::vector<float> m_buf;   // 12 kHz, on-air time of the first sample m_bufT0
    double m_bufT0{0.0};
    float m_pending{0.0f};
    bool m_havePending{false};
    QTimer m_timer;
    qint64 m_lastDecodedPeriod{0};
    qint64 m_decodingPeriod{0};
    int m_decodedInPeriod{0};
    std::unique_ptr<JS8::Decoder> m_decoder;
};

} // namespace AetherSDR::mobile
