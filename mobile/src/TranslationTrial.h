#pragma once

#include "LiveTranslation.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <deque>
#include <functional>

namespace AetherSDR::mobile {

// What a real phone has to tell of the live translation (roadmap 585), in a
// trial build (OKSASDR_TRIAL) only and into the app's log only, never the
// words: how long after a sentence its text came, how much of the time the
// recogniser needed, and each minute the battery and the phone's heat, with
// the translation off too, so that the two can be compared.
class TranslationTrial : public QObject {
    Q_OBJECT

public:
    using Log = std::function<void(const QString&)>;
    explicit TranslationTrial(Log log, QObject* parent = nullptr);

    // connected: receiving; on: the recogniser runs.
    void state(bool connected, bool on);
    // The recogniser is loaded.
    void started();
    // What it has done since then.
    void worked(const LiveTranslation::Work& soFar);
    // So much sound has been given since the recogniser's start.
    void fed(double seconds);
    // A line has come to the screen, or a sentence was left out.
    void line(const LiveCaption& c);

private:
    struct Mark {
        double fed;
        qint64 ms;
    };
    qint64 cameAt(double second) const;
    void minute();

    Log m_log;
    QElapsedTimer m_clock;
    QTimer m_minute;
    bool m_connected = false;
    bool m_on = false;
    std::deque<Mark> m_marks;   // when the last half minute's sound came
    int m_id = 0;               // the sentence being spoken
    double m_firstWords = -1.0;

    // Since the last minute's line.
    double m_fed = 0.0;
    double m_fedFrom = 0.0;
    double m_speech = 0.0;
    int m_shown = 0;
    int m_unsure = 0;
    double m_delays = 0.0;
    double m_worst = 0.0;
    LiveTranslation::Work m_work;       // so far, since the recogniser's start
    LiveTranslation::Work m_minuteFrom; // and at the last minute's line
    LiveTranslation::Work m_lineFrom;   // and at the last finished sentence
    double m_longest = 0.0;
    double m_appCpu = 0.0;
    qint64 m_at = 0;
};

} // namespace AetherSDR::mobile
