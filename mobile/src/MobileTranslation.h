#pragma once

#include "LiveTranslation.h"
#include "SpeechPacks.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <functional>
#include <memory>

namespace AetherSDR::mobile {

class TranslationTrial;

// The live translation as the app has it (roadmap 585; Engine.translation):
// what is chosen, the lines on the display, the reason when there are none,
// and the languages kept on this device. Off at first. The recogniser, its
// thread and its memory (LiveTranslation) are there only while a language is
// on, a voice mode is received and the text is in view.
//
// With two radios each engine has one of these. The settings and the languages
// are the first one's, the second asks it.
class MobileTranslation : public QObject {
    Q_OBJECT
    // "" is off, else a language on this device: "es".
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(QString languageName READ languageName NOTIFY changed)
    // The text has a place on the page now: on, connected, a voice mode.
    Q_PROPERTY(bool shown READ shown NOTIFY changed)
    Q_PROPERTY(bool originals READ originals WRITE setOriginals NOTIFY changed)
    Q_PROPERTY(bool growing READ growing WRITE setGrowing NOTIFY changed)
    Q_PROPERTY(int rows READ rows WRITE setRows NOTIFY changed)
    // [{original, english, done}], the newest last; note: a grey line under
    // them ("Listening…", "Paused while transmitting") or "".
    Q_PROPERTY(QVariantList lines READ lines NOTIFY linesChanged)
    Q_PROPERTY(QString note READ note NOTIFY linesChanged)
    // The languages on this device and those being downloaded: [{code, name, busy}].
    Q_PROPERTY(QVariantList mine READ mine NOTIFY mineChanged)
    // Goes up when anything in info() has changed.
    Q_PROPERTY(int revision READ revision NOTIFY packsChanged)
    // A trial build (OKSASDR_TRIAL), and there the server at home the
    // languages come from, "192.168.1.2:9007"; "" takes the build's own back.
    Q_PROPERTY(bool trial READ trial CONSTANT)
    Q_PROPERTY(QString address READ address WRITE setAddress NOTIFY changed)

public:
    // The app's settings, by key.
    struct Store {
        std::function<QString(const QString& key)> read;
        std::function<void(const QString& key, const QString& value)> write;
    };
    // What the radio and the app are at.
    struct Scene {
        bool connected = false;
        bool voice = false;         // a mode that carries speech
        bool transmitting = false;
        bool here = true;           // the received sound comes to this device
        bool front = true;          // the app is in front
        int slice = -1;
        // The slice's own receiver, when it is not this radio: a KiwiSDR or another FLEX.
        QPointer<QObject> receiver;
        QString mode;
        double mhz = 0.0;
    };

    MobileTranslation(const Store& store, const QString& dir, QObject* parent = nullptr);
    MobileTranslation(MobileTranslation* first, QObject* parent = nullptr);
    ~MobileTranslation() override;

    QString language() const;
    void setLanguage(const QString& code);
    QString languageName() const;
    bool shown() const;
    bool originals() const { return m_first ? m_first->originals() : m_originals; }
    void setOriginals(bool on);
    bool growing() const { return m_first ? m_first->growing() : m_growing; }
    void setGrowing(bool on);
    int rows() const { return m_first ? m_first->rows() : m_rows; }
    void setRows(int rows);
    QVariantList lines() const;
    QString note() const;
    QVariantList mine() const;
    int revision() const { return m_revision; }
#ifdef OKSASDR_TRIAL
    bool trial() const { return true; }
#else
    bool trial() const { return false; }
#endif
    QString address() const;
    void setAddress(const QString& typed);

    // Every language's code: those on this device first, then by name.
    Q_INVOKABLE QStringList order() const;
    // {code, name, bytes, missing, have, busy, progress, error, shares}.
    Q_INVOKABLE QVariantMap info(const QString& code) const;
    Q_INVOKABLE void download(const QString& code);
    Q_INVOKABLE void cancel(const QString& code);
    Q_INVOKABLE void remove(const QString& code);
    // A view of the text came into sight (true) or went out of it.
    Q_INVOKABLE void view(bool inSight);

    void setScene(const Scene& scene);
    QObject* receiver() const { return m_scene.receiver; }
    // Received audio; only while wantsAudio().
    bool wantsAudio() const { return m_running; }
    void feed(const float* samples, int frames, int channels, int rate);

signals:
    void changed();
    void linesChanged();
    void mineChanged();
    void packsChanged();
    void wantsAudioChanged(bool wants);
    // For the app's log: what happened, never what was said.
    void log(const QString& what);

private:
    struct Line {
        int id = 0;
        QString original;
        QString english;
        bool done = false;
        qint64 at = 0;
    };

    SpeechPacks* packs() const;
    bool ending() const;
    void init();
    void evaluate();
    void begin();
    void end(const char* why);
    void caption(const LiveCaption& c);
    void clearLines();
    void hint(const QString& text, int ms);
    QString with() const;
    void tellPacks();

    MobileTranslation* m_first = nullptr;
    QPointer<MobileTranslation> m_second;   // the second radio's
    Store m_store;
    QString m_dir;
    mutable SpeechPacks* m_packs = nullptr;   // made when first asked for
    QStringList m_mineWas;

    QString m_language;
    bool m_originals = false;
    bool m_growing = true;
    int m_rows = 3;

    Scene m_scene;
    int m_viewers = 0;
    bool m_running = false;
    bool m_ready = false;
    QString m_with;
    QString m_broken;                       // why the language does not start
    double m_fed = 0.0;                     // s of sound given since the start
    double m_from = 0.0;                    // the station listened to began there
    std::unique_ptr<LiveTranslation> m_live;
    QStringList m_removeThen;               // languages to remove once their files are closed
    QTimer m_rest;                          // out of view: a moment before it stops
    QTimer m_ending;                        // looks whether a stopped thread has ended
    QTimer m_age;                           // old lines away
    QTimer m_hintEnds;
    QList<Line> m_lines;
    QString m_hint;                         // a passing note
    QElapsedTimer m_clock;
    qint64 m_txEnded = -1;
    int m_revision = 0;
    TranslationTrial* m_trial = nullptr;    // a trial build's measures
};

} // namespace AetherSDR::mobile
