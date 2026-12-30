// translate-wav: the live translation (roadmap 585) on a sound file, without
// the app. The file goes in as the app's receive audio does: 24 kHz stereo in
// 10 ms pieces, into the same class, from files fetched by the same downloader.
//
//   translate-wav --languages                     what there is, sizes, what is here
//   translate-wav --download es                   fetch a language
//   translate-wav --remove es
//   translate-wav es FILE.wav                     its captions, as fast as it goes
//   translate-wav --live es FILE.wav              at the speed of speech, with the delays
//
// Options: --dir DIR (default ./speech-files), --threads N, --limit 0.70,
// --all (also the lines left out as too unsure), --quiet (no text, only the
// numbers), --growing (also the lines of a sentence still being spoken).

#include "../../src/SpeechPacks.h"

#include "core/Resampler.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#ifndef Q_OS_WIN
#include <sys/resource.h>
#endif

using namespace AetherSDR;
using namespace AetherSDR::mobile;

namespace {

// 16-bit or float WAV of any rate, mixed to one channel.
bool readWav(const QString& name, std::vector<float>* out, int* rate, QString* why)
{
    QFile f(name);
    if (!f.open(QIODevice::ReadOnly)) {
        *why = f.errorString();
        return false;
    }
    const QByteArray d = f.readAll();
    if (d.size() < 44 || !d.startsWith("RIFF") || d.mid(8, 4) != "WAVE") {
        *why = QStringLiteral("not a WAV file");
        return false;
    }
    int format = 0;
    int channels = 0;
    int bits = 0;
    for (qsizetype at = 12; at + 8 <= d.size();) {
        const QByteArray id = d.mid(at, 4);
        const auto size = std::min<qsizetype>(qFromLittleEndian<quint32>(d.constData() + at + 4), d.size() - at - 8);
        const char* p = d.constData() + at + 8;
        if (id == "fmt " && size >= 16) {
            format = qFromLittleEndian<quint16>(p);
            channels = qFromLittleEndian<quint16>(p + 2);
            *rate = int(qFromLittleEndian<quint32>(p + 4));
            bits = qFromLittleEndian<quint16>(p + 14);
            if (format == 0xfffe && size >= 26) {
                format = qFromLittleEndian<quint16>(p + 24);
            }
        } else if (id == "data") {
            const bool isFloat = format == 3 && bits == 32;
            if (channels < 1 || *rate < 8000 || (!isFloat && !(format == 1 && bits == 16))) {
                *why = QStringLiteral("only 16-bit and float WAV files are read");
                return false;
            }
            const qsizetype frames = size / (channels * (bits / 8));
            out->resize(size_t(frames));
            for (qsizetype i = 0; i < frames; ++i) {
                float sum = 0.0f;
                for (int c = 0; c < channels; ++c) {
                    const char* s = p + (i * channels + c) * (bits / 8);
                    sum += isFloat ? qFromLittleEndian<float>(s) : float(qFromLittleEndian<qint16>(s)) / 32768.0f;
                }
                (*out)[size_t(i)] = sum / float(channels);
            }
            return true;
        }
        at += 8 + size + (size & 1);
    }
    *why = QStringLiteral("no sound in the file");
    return false;
}

double cpuSeconds()
{
#ifndef Q_OS_WIN
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    return double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) * 1e-6;
#else
    return 0.0;
#endif
}

double memoryMb()
{
    QFile f(QStringLiteral("/proc/self/statm"));
    return f.open(QIODevice::ReadOnly) ? f.readAll().split(' ').value(1).toDouble() * 4096.0 / 1e6 : 0.0;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    QStringList args = app.arguments().mid(1);
    const auto flag = [&args](const char* name) { return args.removeAll(QLatin1String(name)) > 0; };
    const auto value = [&args](const char* name, const QString& other) {
        const qsizetype i = args.indexOf(QLatin1String(name));
        if (i < 0 || i + 1 >= args.size()) {
            return other;
        }
        const QString v = args.at(i + 1);
        args.remove(i, 2);
        return v;
    };
    const bool list = flag("--languages");
    const bool live = flag("--live");
    const bool all = flag("--all");
    const bool quiet = flag("--quiet");
    const bool growing = flag("--growing");
    const QString dir = value("--dir", QStringLiteral("speech-files"));
    const int threads = value("--threads", QStringLiteral("1")).toInt();
    const float limit = value("--limit", QString::number(double(LiveTranslation::kLimit))).toFloat();
    const QString fetch = value("--download", {});
    const QString drop = value("--remove", {});

    SpeechPacks packs(dir);
    if (!drop.isEmpty()) {
        packs.remove(drop);
    }
    if (list || !drop.isEmpty()) {
        for (const QVariant& v : packs.languages()) {
            const QVariantMap m = v.toMap();
            out << m.value(QStringLiteral("code")).toString().leftJustified(4)
                << m.value(QStringLiteral("name")).toString().leftJustified(14)
                << QString::number(m.value(QStringLiteral("bytes")).toDouble() / 1e6, 'f', 0).rightJustified(4) << " MB, to fetch "
                << QString::number(m.value(QStringLiteral("missing")).toDouble() / 1e6, 'f', 0).rightJustified(3) << " MB"
                << (m.value(QStringLiteral("have")).toBool() ? "  (here)" : "") << '\n';
        }
        out << "on the disk: " << QString::number(double(packs.used()) / 1e6, 'f', 1) << " MB\n";
        return 0;
    }
    if (!fetch.isEmpty()) {
        int shown = -1;
        int code = 0;
        QObject::connect(&packs, &SpeechPacks::changed, &app, [&] {
            for (const QVariant& v : packs.languages()) {
                const QVariantMap m = v.toMap();
                const int p = int(m.value(QStringLiteral("progress")).toDouble() * 10);
                if (m.value(QStringLiteral("code")).toString() == fetch && m.value(QStringLiteral("busy")).toBool() && p != shown) {
                    shown = p;
                    out << p * 10 << " % " << Qt::flush;
                }
            }
        });
        QObject::connect(&packs, &SpeechPacks::done, &app, [&](const QString& c) { out << c << ": ready\n"; app.quit(); });
        QObject::connect(&packs, &SpeechPacks::failed, &app, [&](const QString& c, const QString& why) {
            out << c << ": " << why << '\n';
            code = 1;
            app.quit();
        });
        QTimer::singleShot(0, &app, [&] {
            const QVariantList l = packs.languages();
            if (std::none_of(l.cbegin(), l.cend(), [&](const QVariant& v) { return v.toMap().value(QStringLiteral("code")) == fetch; })) {
                out << fetch << ": no such language\n";
                code = 1;
                app.quit();
                return;
            }
            packs.download(fetch);
        });
        app.exec();
        return code;
    }
    if (args.size() != 2) {
        out << "translate-wav [--live] LANGUAGE FILE.wav | --languages | --download LANGUAGE | --remove LANGUAGE\n";
        return 2;
    }
    if (!packs.has(args.at(0))) {
        out << args.at(0) << ": not downloaded (--download " << args.at(0) << ")\n";
        return 1;
    }
    std::vector<float> wav;
    int rate = 0;
    QString why;
    if (!readWav(args.at(1), &wav, &rate, &why)) {
        out << args.at(1) << ": " << why << '\n';
        return 1;
    }
    // As the radio's: 24 kHz stereo.
    QByteArray mono;
    if (rate == 24000) {
        mono = QByteArray(reinterpret_cast<const char*>(wav.data()), qsizetype(wav.size() * sizeof(float)));
    } else {
        Resampler up(rate, 24000, 4096);
        for (size_t i = 0; i < wav.size(); i += 4096) {
            mono += up.process(wav.data() + i, int(std::min<size_t>(4096, wav.size() - i)));
        }
        mono += up.drain();
    }
    const auto* m24 = reinterpret_cast<const float*>(mono.constData());
    const qsizetype frames = mono.size() / qsizetype(sizeof(float));
    const double seconds = double(frames) / 24000.0;

    LiveTranslation::Setup setup = packs.setup(args.at(0));
    setup.threads = threads;
    setup.limit = limit;
    setup.growing = growing || live;
    setup.wait = !live;

    LiveTranslation tr;
    QElapsedTimer clock;
    std::atomic<bool> gone{false};
    std::thread feeder;
    double cpu0 = 0.0;
    double before = memoryMb();
    double most = 0.0;
    double lost = 0.0;
    int shown = 0;
    int dropped = 0;
    int code = 0;
    std::vector<double> delays;
    std::vector<double> firsts;
    int firstId = 0;

    QObject::connect(&tr, &LiveTranslation::failed, &app, [&](const QString& reason) {
        out << "failed: " << reason << '\n';
        code = 1;
        app.quit();
    });
    QObject::connect(&tr, &LiveTranslation::skipped, &app, [&](double s) { lost += s; });
    QObject::connect(&tr, &LiveTranslation::caption, &app, [&](const LiveCaption& c) {
        const double now = double(clock.nsecsElapsed()) * 1e-9;
        most = std::max(most, memoryMb());
        if (!c.done) {
            if (c.id != firstId) {
                firstId = c.id;
                firsts.push_back(now - c.start);
            }
            if (growing && !quiet) {
                out << QStringLiteral("%1      ... %2\n").arg(now, 7, 'f', 1).arg(c.english) << Qt::flush;
            }
            return;
        }
        (c.dropped ? dropped : shown) += 1;
        if (!c.dropped) {
            delays.push_back(now - c.end);
        }
        if (!quiet && (all || !c.dropped)) {
            out << QStringLiteral("%1-%2  %3 %4\n").arg(c.start, 7, 'f', 1).arg(c.end, 0, 'f', 1)
                       .arg(double(c.confidence), 0, 'f', 2).arg(c.dropped ? QStringLiteral("(left out)") : QString())
                << "    " << c.original << '\n';
            if (!c.dropped) {
                out << "    " << c.english << '\n';
            }
            out << Qt::flush;
        }
    });
    QObject::connect(&tr, &LiveTranslation::finished, &app, &QCoreApplication::quit);
    QObject::connect(&tr, &LiveTranslation::ready, &app, [&](double load) {
        most = memoryMb();
        out << "loaded in " << QString::number(load, 'f', 2) << " s, " << QString::number(most - before, 'f', 0) << " MB, "
            << LiveTranslation::arithmetic() << '\n' << Qt::flush;
        cpu0 = cpuSeconds();
        clock.start();
        feeder = std::thread([&] {
            std::vector<float> stereo(480);
            for (qsizetype i = 0; i < frames && !gone; i += 240) {
                const int n = int(std::min<qsizetype>(240, frames - i));
                for (int k = 0; k < n; ++k) {
                    stereo[size_t(2 * k)] = stereo[size_t(2 * k + 1)] = m24[i + k];
                }
                tr.feed(stereo.data(), n, 2, 24000);
                if (live) {
                    const qint64 due = (i + n) * 1000 / 24000 - clock.elapsed();
                    if (due > 0) {
                        QThread::msleep(static_cast<unsigned long>(due));
                    }
                }
            }
            tr.finish();
        });
    });
    tr.start(setup);
    app.exec();
    gone = true;
    const double wall = clock.isValid() ? double(clock.nsecsElapsed()) * 1e-9 : 0.0;
    const double cpu = cpuSeconds() - cpu0;
    if (feeder.joinable()) {
        feeder.join();
    }
    tr.stop();
    if (code == 0) {
        const auto median = [](std::vector<double> v) {
            std::sort(v.begin(), v.end());
            return v.empty() ? 0.0 : v[v.size() / 2];
        };
        out << QStringLiteral("%1 s of sound in %2 s, %3 s of processor time (%4 of real time), most memory %5 MB, "
                              "%6 captions, %7 left out")
                   .arg(seconds, 0, 'f', 1).arg(wall, 0, 'f', 1).arg(cpu, 0, 'f', 1).arg(cpu / seconds, 0, 'f', 3)
                   .arg(most - before, 0, 'f', 0).arg(shown).arg(dropped);
        if (live) {
            out << QStringLiteral(", %1 s of sound skipped; first words after %2 s, finished caption %3 s after the sentence (medians)")
                       .arg(lost, 0, 'f', 1).arg(median(firsts), 0, 'f', 1).arg(median(delays), 0, 'f', 1);
        }
        out << '\n';
    }
    return code;
}
