#include "TranslationTrial.h"

#include <QFile>
#include <QMap>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <thread>

#ifdef Q_OS_UNIX
#include <sys/resource.h>
#include <unistd.h>
#endif

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace AetherSDR::mobile {

namespace {

constexpr qint64 kKeptMs = 30'000;   // marks: the longest sentence and its text's delay
constexpr qint64 kMarkMs = 40;

QString n(double v, int decimals = 1)
{
    return QString::number(v, 'f', decimals);
}

QByteArray readAll(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Processor time of the whole app so far, s.
double appCpu()
{
#ifdef Q_OS_UNIX
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    return double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) * 1e-6;
#else
    return 0.0;
#endif
}

// Memory of the app's own (not shared with others), MB.
double ownMemory()
{
#ifdef Q_OS_UNIX
    const QList<QByteArray> pages = readAll(QStringLiteral("/proc/self/statm")).split(' ');
    return pages.size() > 2 ? double(pages[1].toLongLong() - pages[2].toLongLong()) * double(sysconf(_SC_PAGESIZE)) / 1048576.0 : 0.0;
#else
    return 0.0;
#endif
}

// The processor: its cores by speed, and the instructions the recogniser
// can use.
QString processor()
{
    QMap<double, int> speeds;
    const int cores = int(std::thread::hardware_concurrency());
    for (int i = 0; i < cores; ++i) {
        const double khz = readAll(QStringLiteral("/sys/devices/system/cpu/cpu%1/cpufreq/cpuinfo_max_freq").arg(i)).trimmed().toDouble();
        if (khz > 0.0) {
            ++speeds[khz / 1e6];
        }
    }
    QStringList text;
    for (auto it = speeds.cbegin(); it != speeds.cend(); ++it) {
        text << QStringLiteral("%1 x %2 GHz").arg(it.value()).arg(n(it.key(), 2));
    }
    const QByteArray info = readAll(QStringLiteral("/proc/cpuinfo"));
    return QStringLiteral("%1 cores%2%3%4")
        .arg(cores)
        .arg(text.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(text.join(QStringLiteral(", "))),
             info.contains("asimddp") ? QStringLiteral(", dot") : QString(), info.contains("i8mm") ? QStringLiteral(", i8mm") : QString());
}

// The battery and the heat, as Android tells them.
QString phone()
{
#ifdef Q_OS_ANDROID
    QStringList out;
    QJniEnvironment env;
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject filter("android/content/IntentFilter", "(Ljava/lang/String;)V",
                            QJniObject::fromString(QStringLiteral("android.intent.action.BATTERY_CHANGED")).object<jstring>());
    // Without a receiver: the last state, at once.
    const QJniObject battery =
        context.callObjectMethod("registerReceiver", "(Landroid/content/BroadcastReceiver;Landroid/content/IntentFilter;)Landroid/content/Intent;",
                                 static_cast<jobject>(nullptr), filter.object());
    if (battery.isValid()) {
        const auto extra = [&battery](const char* key) {
            return int(battery.callMethod<jint>("getIntExtra", "(Ljava/lang/String;I)I",
                                                QJniObject::fromString(QLatin1String(key)).object<jstring>(), jint(-1)));
        };
        const int scale = extra("scale");
        out << QStringLiteral("battery %1 %").arg(scale > 0 ? n(100.0 * extra("level") / scale, 0) : QStringLiteral("?"));
        const QJniObject manager = context.callObjectMethod("getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                                            QJniObject::fromString(QStringLiteral("batterymanager")).object<jstring>());
        if (manager.isValid()) {
            // As the maker gives them: µAh and µA (some give mA), either sign.
            out << QStringLiteral("charge %1").arg(manager.callMethod<jint>("getIntProperty", "(I)I", jint(1)));
            out << QStringLiteral("current %1").arg(manager.callMethod<jint>("getIntProperty", "(I)I", jint(2)));
        }
        out << QStringLiteral("%1 mV").arg(extra("voltage"));
        out << (extra("plugged") > 0 ? QStringLiteral("CHARGING") : QStringLiteral("not charging"));
        out << QStringLiteral("%1 C").arg(n(extra("temperature") / 10.0));
    }
    const int sdk = QNativeInterface::QAndroidApplication::sdkVersion();
    const QJniObject power = context.callObjectMethod("getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                                      QJniObject::fromString(QStringLiteral("power")).object<jstring>());
    if (power.isValid() && sdk >= 29) {
        // 0 none ... 3 severe; the headroom nears 1 when the phone slows down.
        out << QStringLiteral("heat %1").arg(power.callMethod<jint>("getCurrentThermalStatus", "()I"));
        if (sdk >= 30) {
            const float room = power.callMethod<jfloat>("getThermalHeadroom", "(I)F", jint(0));
            out << (std::isfinite(room) ? QStringLiteral("of the limit %1").arg(n(double(room), 2)) : QStringLiteral("of the limit ?"));
        }
    }
    env.checkAndClearExceptions();
    return out.join(QStringLiteral(", "));
#else
    return QStringLiteral("no battery asked for here");
#endif
}

} // namespace

TranslationTrial::TranslationTrial(Log log, QObject* parent)
    : QObject(parent)
    , m_log(std::move(log))
{
    m_clock.start();
    m_minute.setInterval(60'000);
    connect(&m_minute, &QTimer::timeout, this, &TranslationTrial::minute);
}

void TranslationTrial::state(bool connected, bool on)
{
    if (connected == m_connected && on == m_on) {
        return;
    }
    // The part of a minute before the change, as it was.
    if (m_connected && m_clock.elapsed() - m_at > 5000) {
        minute();
    }
    m_connected = connected;
    if (on && !m_on) {
        m_marks.clear();
        m_id = 0;
        m_fed = m_fedFrom = 0.0;
        m_work = m_minuteFrom = m_lineFrom = {};
    }
    m_on = on;
    m_appCpu = appCpu();
    m_at = m_clock.elapsed();
    if (connected) {
        m_log(QStringLiteral("%1; %2").arg(on ? QStringLiteral("on from here") : QStringLiteral("off from here"), phone()));
        m_minute.start();
    } else {
        m_minute.stop();
    }
}

void TranslationTrial::started()
{
    m_log(processor());
}

void TranslationTrial::worked(const LiveTranslation::Work& soFar)
{
    m_work = soFar;
    m_longest = std::max(m_longest, soFar.longest);
}

void TranslationTrial::fed(double seconds)
{
    m_fed = seconds;
    const qint64 now = m_clock.elapsed();
    if (m_marks.empty() || now - m_marks.back().ms >= kMarkMs) {
        m_marks.push_back({seconds, now});
        while (now - m_marks.front().ms > kKeptMs) {
            m_marks.pop_front();
        }
    }
}

// When that second of the sound was received.
qint64 TranslationTrial::cameAt(double second) const
{
    const auto at = std::lower_bound(m_marks.begin(), m_marks.end(), second, [](const Mark& m, double s) { return m.fed < s; });
    return at == m_marks.end() ? m_clock.elapsed() : at->ms;
}

void TranslationTrial::line(const LiveCaption& c)
{
    const qint64 now = m_clock.elapsed();
    if (!c.done) {
        if (c.id != m_id) {
            m_id = c.id;
            m_firstWords = double(now - cameAt(c.start)) / 1000.0;
        }
        return;
    }
    const double length = std::max(0.1, c.end - c.start);
    const double cpu = m_work.cpu - m_lineFrom.cpu;
    m_lineFrom = m_work;
    m_speech += length;
    const QString read = QStringLiteral("read with %1 s of processor, %2 of its length").arg(n(cpu, 2), n(cpu / length, 2));
    if (c.dropped) {
        ++m_unsure;
        m_log(QStringLiteral("a sentence of %1 s left out, sure %2; %3").arg(n(length), n(double(c.confidence), 2), read));
    } else {
        const double delay = double(now - cameAt(c.end)) / 1000.0;
        ++m_shown;
        m_delays += delay;
        m_worst = std::max(m_worst, delay);
        m_log(QStringLiteral("a sentence of %1 s: its text %2 s after its end%3, sure %4; %5")
                  .arg(n(length), n(delay),
                       c.id == m_id ? QStringLiteral(", first words %1 s after its start").arg(n(m_firstWords)) : QString(),
                       n(double(c.confidence), 2), read));
    }
    m_id = 0;
}

void TranslationTrial::minute()
{
    const qint64 now = m_clock.elapsed();
    const double seconds = std::max(0.001, double(now - m_at) / 1000.0);
    const double app = appCpu();
    QString text = QStringLiteral("%1 s %2").arg(n(seconds, 0), m_on ? QStringLiteral("on") : QStringLiteral("off"));
    if (m_on) {
        const double cpu = m_work.cpu - m_minuteFrom.cpu;
        const double sound = m_fed - m_fedFrom;
        text += QStringLiteral(": %1 s of sound, %2 s of it speech; %3 sentences shown, %4 left out")
                    .arg(n(sound, 0), n(m_speech, 0)).arg(m_shown).arg(m_unsure);
        if (m_shown > 0) {
            text += QStringLiteral("; text %1 s after a sentence, at most %2").arg(n(m_delays / m_shown), n(m_worst));
        }
        text += QStringLiteral("; recogniser %1 s of processor, %2 of real time, longest step %3 s; %4 texts translated in %5 s")
                    .arg(n(cpu), n(sound > 0.0 ? cpu / sound : 0.0, 2), n(m_longest, 2))
                    .arg(m_work.translated - m_minuteFrom.translated)
                    .arg(n(m_work.translating - m_minuteFrom.translating, 2));
    }
    m_log(QStringLiteral("%1; app %2 % of a core, own memory %3 MB; %4")
              .arg(text, n(100.0 * (app - m_appCpu) / seconds, 0), n(ownMemory(), 0), phone()));
    m_at = now;
    m_appCpu = app;
    m_fedFrom = m_fed;
    m_minuteFrom = m_work;
    m_longest = m_speech = m_delays = m_worst = 0.0;
    m_shown = m_unsure = 0;
}

} // namespace AetherSDR::mobile
