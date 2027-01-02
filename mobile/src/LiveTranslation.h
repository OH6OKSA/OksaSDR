#pragma once

#include <QObject>
#include <QString>

#include <memory>
#include <vector>

namespace AetherSDR::mobile {

// One line of the live translation (roadmap 585).
struct LiveCaption {
    int id = 0;               // the same number while one sentence grows
    QString original;         // what was heard, in its own language
    QString english;
    float confidence = 0.0f;  // 0 ... 1: how sure the recogniser was of the words
    double start = 0.0;       // seconds of received audio since start()
    double end = 0.0;
    bool done = false;        // the sentence has ended: this line stays as it is
    bool dropped = false;     // done, but too unsure to be shown: take the line away
};

// The received speech of one language into English lines, all of it on this
// device (roadmap 585): voice detector, recogniser (tinyasr) and translator
// (the Firefox translation models), in a thread of their own at low
// priority. Receive audio only; nothing is sent, kept or logged. Built only
// with OKSASDR_LIVE_TRANSLATION.
class LiveTranslation : public QObject {
    Q_OBJECT

public:
    // The lowest confidence a finished sentence is shown with: in the
    // noise tried no invented line reached 0.50; 0.70 drops most misread ones.
    static constexpr float kLimit = 0.70f;

    struct Setup {
        QString language;           // the recogniser's code: "es"
        QString recogniser;         // unpacked .tzf
        QString voice;              // silero_vad.onnx
        QString model;              // unpacked translation model
        QString vocabulary;         // its .spm
        QString englishVocabulary;  // empty: the same for both sides
        bool growing = true;        // lines also while the sentence is still spoken
        float limit = kLimit;
        int threads = 1;
        bool wait = false;          // a file: feed() waits instead of dropping audio
    };

    explicit LiveTranslation(QObject* parent = nullptr);
    ~LiveTranslation() override;

    // Loads the files in the thread, then ready() or failed().
    void start(const Setup& setup);
    // Ends the thread, at once and without waiting for it; the sentence being
    // spoken is left out.
    void stop();
    bool isRunning() const;
    // A stopped thread is still finishing what it was at, with its files open.
    bool isEnding();
    // What the thread has done since start().
    struct Work {
        double cpu = 0.0;          // s of a processor
        double clock = 0.0;        // s on the clock, its work alone
        double longest = 0.0;      // the longest step since the last worked()
        double translating = 0.0;  // of clock
        int translated = 0;        // texts
    };
    // Which processor instructions the translator uses here, for the log.
    static QString arithmetic();

    // Received audio, interleaved, any rate from 8 to 192 kHz; from any
    // thread, but never while another one is in start() or stop(). Returns at
    // once (with Setup::wait: when there is room).
    void feed(const float* samples, int frames, int channels, int rate);
    // Ends the sentence being spoken: another frequency, a transmission.
    void breakHere();
    // The file has ended: everything fed is finished, then finished().
    void finish();

signals:
    void ready(double loadSeconds);
    void failed(const QString& reason);
    void caption(const AetherSDR::mobile::LiveCaption& line);
    // Before each finished line, and every 10 s.
    void worked(const AetherSDR::mobile::LiveTranslation::Work& soFar);
    // The device did not keep up: this much audio was left out.
    void skipped(double seconds);
    void finished();

private:
    class Worker;
    int m_serial = 0;
    std::unique_ptr<Worker> m_worker;
    std::vector<std::unique_ptr<Worker>> m_ending;   // stopped, their threads perhaps still running
};

} // namespace AetherSDR::mobile

Q_DECLARE_METATYPE(AetherSDR::mobile::LiveCaption)
