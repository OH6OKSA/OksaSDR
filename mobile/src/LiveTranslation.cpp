#include "LiveTranslation.h"

#include "core/Resampler.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QRegularExpression>
#include <QThread>
#include <QWaitCondition>

#include <algorithm>
#include <cmath>
#include <vector>

#include "oksaspeech.h"

#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID)
#include <malloc.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#elif defined(Q_OS_DARWIN)
#include <malloc/malloc.h>
#include <pthread/qos.h>
#include <time.h>
#elif defined(Q_OS_WIN)
#include <malloc.h>
#endif

namespace AetherSDR::mobile {

namespace {

constexpr int kRate = 16000;           // the recogniser's
constexpr int kStep = kRate / 10;      // audio given to it at a time
constexpr double kMostWaiting = 10.0;  // s of audio waiting before some is left out
constexpr double kKeptThen = 2.0;      // s of it kept then
constexpr float kGrowS = 1.5f;         // between two looks at a sentence still spoken, when it is shown
constexpr float kPlainS = 6.0f;        // and when only finished sentences are
constexpr int kQuietMs = 1200;         // no audio at all (transmitting): the sentence ends
constexpr int kMostFaults = 3;         // of the recogniser one after another before it is given up

// The words of one event as one text, their mean confidence and their times.
struct Heard {
    QString text;
    float confidence = 0.0f;
    double start = 0.0;
    double end = 0.0;
};

Heard heard(const QJsonArray& words)
{
    Heard h;
    double sum = 0.0;
    double weight = 0.0;
    for (const QJsonValue& v : words) {
        const QJsonObject w = v.toObject();
        const QString t = w.value(QLatin1String("text")).toString();
        if (h.text.isEmpty()) {
            h.start = w.value(QLatin1String("start")).toDouble();
        } else if (!w.value(QLatin1String("join")).toBool()) {
            h.text += QLatin1Char(' ');
        }
        h.text += t;
        h.end = w.value(QLatin1String("end")).toDouble();
        // By its length: a wrong "a" weighs less than a wrong name.
        const double n = std::max<qsizetype>(1, t.size());
        sum += n * w.value(QLatin1String("lp")).toDouble(-9.0);
        weight += n;
    }
    // A full stop of its own after a Chinese or Japanese one.
    h.text.replace(QStringLiteral("\u3002."), QStringLiteral("\u3002"));
    h.text = h.text.simplified();
    h.confidence = weight > 0.0 ? float(std::exp(sum / weight)) : 0.0f;
    return h;
}

void lowerPriority()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID)
    // Linux and Android give each thread its own nice value.
    setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 10);
#elif defined(Q_OS_DARWIN)
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#else
    QThread::currentThread()->setPriority(QThread::LowPriority);
#endif
}

// The processor time of this thread so far, s; 0 where it is not told.
double threadCpu()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_ANDROID) || defined(Q_OS_DARWIN)
    timespec t{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
#else
    return 0.0;
#endif
}

// What a language took, back to the system: the C library keeps freed memory
// for the next one who asks, 120 MB of it here.
void giveBackMemory()
{
#if defined(Q_OS_ANDROID)
    mallopt(M_PURGE, 0);
#elif defined(__GLIBC__)
    malloc_trim(0);
#elif defined(Q_OS_DARWIN)
    malloc_zone_pressure_relief(nullptr, 0);
#elif defined(Q_OS_WIN)
    _heapmin();
#endif
}

} // namespace

class LiveTranslation::Worker : public QThread {
public:
    Worker(LiveTranslation* owner, const Setup& setup, int serial)
        : m_setup(setup)
        , m_serial(serial)
        , m_owner(owner)
    {
        setObjectName(QStringLiteral("live translation"));
    }

    void feed(const float* samples, int frames, int channels, int rate)
    {
        QMutexLocker lock(&m_mutex);
        while (m_setup.wait && !m_stop && double(m_in.size()) > double(m_inRate) * 1.0) {
            m_room.wait(&m_mutex);
        }
        if (m_stop) {
            return;
        }
        if (rate != m_inRate) {
            m_in.clear();
            m_inRate = rate;
            m_breakAt = std::min<qsizetype>(m_breakAt, 0);   // what it waited for is gone
        }
        const size_t at = m_in.size();
        m_in.resize(at + size_t(frames));
        for (int i = 0; i < frames; ++i) {
            float sum = 0.0f;
            for (int c = 0; c < channels; ++c) {
                sum += samples[size_t(i) * size_t(channels) + size_t(c)];
            }
            sum /= float(channels);
            m_in[at + size_t(i)] = std::isfinite(sum) ? sum : 0.0f;
        }
        if (!m_setup.wait && double(m_in.size()) > kMostWaiting * rate) {
            const size_t drop = m_in.size() - size_t(kKeptThen * rate);
            m_in.erase(m_in.begin(), m_in.begin() + std::ptrdiff_t(drop));
            m_skipped += double(drop) / rate;
            m_breakAt = 0;
        }
        m_more.wakeOne();
    }

    void askStop()
    {
        QMutexLocker lock(&m_mutex);
        m_stop = true;
        m_owner = nullptr;   // nothing more is told to it
        m_more.wakeOne();
        m_room.wakeAll();
    }

    // Between the audio fed so far and what comes next.
    void askBreak()
    {
        QMutexLocker lock(&m_mutex);
        m_breakAt = qsizetype(m_in.size());
        m_more.wakeOne();
    }

    void askFinish()
    {
        QMutexLocker lock(&m_mutex);
        m_finish = true;
        m_more.wakeOne();
    }

protected:
    void run() override
    {
        lowerPriority();
        QElapsedTimer clock;
        clock.start();
        QString why;
        if (!load(&why)) {
            unload();
            giveUp(why);
            return;
        }
        const double took = double(clock.nsecsElapsed()) * 1e-9;
        tell([took](LiveTranslation* o) { emit o->ready(took); });
        m_told.start();
        m_cpuFrom = threadCpu();
        work();
        unload();
    }

private:
    void giveUp(const QString& why)
    {
        tell([why](LiveTranslation* o) { emit o->failed(why); });
        // Audio fed meanwhile goes nowhere.
        QMutexLocker lock(&m_mutex);
        m_stop = true;
        m_in.clear();
        m_room.wakeAll();
    }

    // A signal of the owner's, in the owner's thread, unless it has stopped
    // or started anew meanwhile: a line of the previous language never comes.
    template <typename F>
    void tell(F emitIt)
    {
        QMutexLocker lock(&m_mutex);
        if (LiveTranslation* o = m_owner) {
            QMetaObject::invokeMethod(o, [o, emitIt, serial = m_serial] {
                if (o->m_serial == serial) {
                    emitIt(o);
                }
            }, Qt::QueuedConnection);
        }
    }

    bool stopping()
    {
        QMutexLocker lock(&m_mutex);
        return m_stop;
    }

    bool load(QString* why)
    {
        for (const QString& f : {m_setup.recogniser, m_setup.voice, m_setup.model, m_setup.vocabulary}) {
            if (!QFile::exists(f)) {
                *why = QStringLiteral("a file of the language is missing");
                return false;
            }
        }
        char err[400] = {};
        m_models = tinyasr_load_file(QFile::encodeName(m_setup.recogniser).constData(),
                                     QFile::encodeName(m_setup.voice).constData(), err, sizeof err);
        if (!m_models) {
            *why = QString::fromUtf8(err);
            return false;
        }
        if (stopping()) {
            return false;
        }
        if (m_setup.threads > 1) {
            tinyasr_set_threads(m_models, uint32_t(m_setup.threads));
        }
        const QByteArray english = QFile::encodeName(m_setup.englishVocabulary);
        m_translator = oksa_mt_load(QFile::encodeName(m_setup.model).constData(),
                                    QFile::encodeName(m_setup.vocabulary).constData(),
                                    english.isEmpty() ? nullptr : english.constData(), err, sizeof err);
        if (!m_translator) {
            *why = QString::fromUtf8(err);
            return false;
        }
        return newSession(why);
    }

    void unload()
    {
        tinyasr_session_free(m_session);
        m_session = nullptr;
        oksa_mt_free(m_translator);
        m_translator = nullptr;
        tinyasr_free(m_models);
        m_models = nullptr;
        giveBackMemory();
    }

    bool newSession(QString* why = nullptr)
    {
        char err[400] = {};
        tinyasr_session_free(m_session);
        // Beam 4 for the finished sentence, greedy while it is spoken.
        m_session = tinyasr_session_new(m_models, m_setup.language.toUtf8().constData(), nullptr, 0, 1, err, sizeof err);
        if (!m_session && why) {
            *why = QString::fromUtf8(err);
        }
        tinyasr_session_set_refresh(m_session, m_setup.growing ? kGrowS : kPlainS);
        m_from = double(m_given) / kRate;
        m_heard = false;
        return m_session != nullptr;
    }

    void work()
    {
        std::vector<float> in;
        std::vector<float> ready;   // 16 kHz, not yet given
        int rate = 0;
        for (;;) {
            bool brk = false;
            bool finish = false;
            double skipped = 0.0;
            {
                QMutexLocker lock(&m_mutex);
                bool quiet = false;
                while (!m_stop && m_in.empty() && m_breakAt < 0 && !m_finish && !quiet) {
                    quiet = !m_more.wait(&m_mutex, kQuietMs) && m_heard;
                }
                if (m_stop) {
                    return;
                }
                // At most half a second at a time, so that a stop or a
                // change of frequency is noticed soon.
                size_t n = std::min(m_in.size(), size_t(std::max(1, m_inRate / 2)));
                if (m_breakAt >= 0) {
                    n = std::min(n, size_t(m_breakAt));
                    m_breakAt -= qsizetype(n);
                    brk = m_breakAt == 0;
                    m_breakAt = brk ? -1 : m_breakAt;
                }
                brk = brk || quiet;
                in.assign(m_in.begin(), m_in.begin() + std::ptrdiff_t(n));
                m_in.erase(m_in.begin(), m_in.begin() + std::ptrdiff_t(n));
                finish = m_finish && m_in.empty();
                skipped = std::exchange(m_skipped, 0.0);
                if (!in.empty() && m_inRate != rate) {
                    rate = m_inRate;
                    m_resampler = rate == kRate ? nullptr : std::make_unique<Resampler>(double(rate), double(kRate), rate);
                }
                m_room.wakeAll();
            }
            if (skipped > 0.0) {
                m_given += qint64(skipped * kRate);
                tell([skipped](LiveTranslation* o) { emit o->skipped(skipped); });
            }
            if (!in.empty()) {
                if (m_resampler) {
                    const QByteArray out = m_resampler->process(in.data(), int(in.size()));
                    const auto* f = reinterpret_cast<const float*>(out.constData());
                    ready.insert(ready.end(), f, f + out.size() / qsizetype(sizeof(float)));
                } else {
                    ready.insert(ready.end(), in.begin(), in.end());
                }
            }
            size_t at = 0;
            m_step.start();
            while (!stopping() && (ready.size() - at >= size_t(kStep) || ((finish || brk) && at < ready.size()))) {
                const size_t n = std::min(size_t(kStep), ready.size() - at);
                m_given += qint64(n);
                events(tinyasr_session_push(m_session, ready.data() + at, n));
                at += n;
            }
            ready.erase(ready.begin(), ready.begin() + std::ptrdiff_t(at));
            if (finish || brk) {
                endSentence();
            }
            const double step = double(m_step.nsecsElapsed()) * 1e-9;
            m_step.invalidate();
            m_work.clock += step;
            m_work.longest = std::max(m_work.longest, step);
            if (m_told.elapsed() > 10'000) {
                tellWork();
            }
            if (m_faults > kMostFaults) {
                giveUp(QStringLiteral("the recogniser stopped"));
                return;
            }
            if (finish) {
                {
                    QMutexLocker lock(&m_mutex);
                    m_finish = false;
                }
                tell([](LiveTranslation* o) { emit o->finished(); });
            }
        }
    }

    void tellWork()
    {
        Work w = m_work;
        w.cpu = threadCpu() - m_cpuFrom;
        if (m_step.isValid()) {   // in the middle of a step
            const double now = double(m_step.nsecsElapsed()) * 1e-9;
            w.clock += now;
            w.longest = std::max(w.longest, now);
        }
        m_work.longest = 0.0;
        m_told.restart();
        tell([w](LiveTranslation* o) { emit o->worked(w); });
    }

    // The sentence open now is finished with what was heard of it.
    void endSentence()
    {
        if (m_session) {
            events(tinyasr_session_finish(m_session));
        }
        newSession();
    }

    void events(const char* json)
    {
        if (!json) {
            // A fault inside the recogniser: it goes on with a new sentence,
            // and is given up when that does not help (work()).
            ++m_faults;
            newSession();
            return;
        }
        if (json[0] != '[' || json[1] == ']') {
            return;
        }
        for (const QJsonValue& v : QJsonDocument::fromJson(QByteArray(json)).array()) {
            const QJsonObject e = v.toObject();
            const QString type = e.value(QLatin1String("type")).toString();
            if (type == QLatin1String("commit")) {
                line(heard(e.value(QLatin1String("words")).toArray()), true);
            } else if (type == QLatin1String("partial")) {
                m_heard = true;
                if (m_setup.growing) {
                    line(heard(e.value(QLatin1String("open")).toArray()), false);
                }
            }
        }
    }

    void line(const Heard& h, bool done)
    {
        if (h.text.isEmpty()) {
            return;
        }
        if (!done) {
            if (h.text == m_last || h.confidence < m_setup.limit) {
                return;
            }
            m_last = h.text;
        }
        LiveCaption c;
        c.id = m_id;
        c.original = h.text;
        c.confidence = h.confidence;
        c.start = m_from + h.start;
        c.end = m_from + h.end;
        c.done = done;
        c.dropped = done && h.confidence < m_setup.limit;
        if (!c.dropped) {
            QElapsedTimer clock;
            clock.start();
            char* t = oksa_mt_translate(m_translator, h.text.toUtf8().constData());
            m_work.translating += double(clock.nsecsElapsed()) * 1e-9;
            ++m_work.translated;
            if (t) {
                c.english = QString::fromUtf8(t).simplified();
                // Japanese and Chinese have no spaces between sentences.
                static const QRegularExpression joined(QStringLiteral("([a-z0-9][.!?])(?=[A-Z])"));
                c.english.replace(joined, QStringLiteral("\\1 "));
                oksa_mt_text_free(t);
            }
            c.dropped = done && c.english.isEmpty();
        }
        if (done) {
            m_faults = 0;
            ++m_id;
            m_last.clear();
            m_heard = false;
            tellWork();
        }
        if (!c.english.isEmpty() || c.dropped) {
            tell([c](LiveTranslation* o) { emit o->caption(c); });
        }
    }

    const Setup m_setup;
    const int m_serial;

    QMutex m_mutex;   // everything down to m_skipped
    LiveTranslation* m_owner;
    bool m_stop = false;
    bool m_finish = false;
    qsizetype m_breakAt = -1;   // samples of m_in before the end of the sentence; -1: none asked
    QWaitCondition m_more;
    QWaitCondition m_room;
    std::vector<float> m_in;
    int m_inRate = 24000;
    double m_skipped = 0.0;

    // The thread's own.
    std::unique_ptr<Resampler> m_resampler;
    tinyasr_models* m_models = nullptr;
    tinyasr_session* m_session = nullptr;
    oksa_mt* m_translator = nullptr;
    qint64 m_given = 0;   // samples given to the recogniser since start()
    double m_from = 0.0;  // when the present session began
    bool m_heard = false;
    int m_faults = 0;     // since the last whole sentence
    int m_id = 1;
    QString m_last;
    Work m_work;
    QElapsedTimer m_step;   // valid while a step is being worked at
    QElapsedTimer m_told;
    double m_cpuFrom = 0.0;
};

LiveTranslation::LiveTranslation(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<LiveCaption>();
}

LiveTranslation::~LiveTranslation()
{
    stop();
    for (const auto& w : m_ending) {
        w->wait();
    }
}

void LiveTranslation::start(const Setup& setup)
{
    stop();
    m_worker = std::make_unique<Worker>(this, setup, ++m_serial);
    m_worker->start();
}

void LiveTranslation::stop()
{
    if (!m_worker) {
        return;
    }
    // Without waiting: loading a language or reading a long sentence takes a
    // slow device a second. The thread ends by itself, silent from now on.
    ++m_serial;
    m_worker->askStop();
    std::erase_if(m_ending, [](const auto& w) { return w->isFinished(); });
    m_ending.push_back(std::move(m_worker));
}

bool LiveTranslation::isRunning() const
{
    return m_worker && m_worker->isRunning();
}

bool LiveTranslation::isEnding()
{
    std::erase_if(m_ending, [](const auto& w) { return w->isFinished(); });
    return !m_ending.empty();
}

QString LiveTranslation::arithmetic()
{
    return QString::fromLatin1(oksa_mt_kernel());
}

void LiveTranslation::feed(const float* samples, int frames, int channels, int rate)
{
    if (m_worker && samples && frames > 0 && channels > 0 && rate >= 8000 && rate <= 192000) {
        m_worker->feed(samples, frames, channels, rate);
    }
}

void LiveTranslation::breakHere()
{
    if (m_worker) {
        m_worker->askBreak();
    }
}

void LiveTranslation::finish()
{
    if (m_worker) {
        m_worker->askFinish();
    }
}

} // namespace AetherSDR::mobile
