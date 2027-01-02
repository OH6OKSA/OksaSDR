// The live translation (roadmap 585) without the app: downloads that go wrong,
// damaged files, stops at every moment. Needs its library and the network
// once, so it is not a part of run.sh:
//   mobile/tools/build-speech.sh linux
//   python3 mobile/tools/speech-pack-mock.py CACHE &
//   mobile/tests/live_translation_test.sh DIR SPANISH.wav CACHE   (16 kHz, 16 bits, mono)
// With "all" after them also every language: downloaded, started and removed
// (CACHE then needs every file: speech-pack-mock.py CACHE --fetch all).
#include "../src/MobileTranslation.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRandomGenerator>
#include <QStorageInfo>
#include <QTimer>

#include <malloc.h>
#include <time.h>

#include <cstdio>
#include <functional>
#include <vector>

using namespace AetherSDR::mobile;

namespace {
int failed = 0;
int run = 0;

void check(bool ok, const QString& what)
{
    ++run;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", qPrintable(what));
    std::fflush(stdout);
    if (!ok) {
        ++failed;
    }
}

// Runs the event loop until it is true, at most so many seconds.
bool until(const std::function<bool()>& what, double seconds = 120)
{
    QElapsedTimer t;
    t.start();
    while (!what()) {
        if (t.elapsed() > seconds * 1000) {
            return false;
        }
        QEventLoop l;
        QTimer::singleShot(5, &l, &QEventLoop::quit);
        l.exec();
    }
    return true;
}

void server(const char* which)
{
    qputenv("OKSASDR_SPEECH_URL", QByteArray("http://127.0.0.1:47585/") + which);
}

QVariantMap row(const SpeechPacks& p, const QString& code)
{
    for (const QVariant& v : p.languages()) {
        if (v.toMap().value(QStringLiteral("code")) == code) {
            return v.toMap();
        }
    }
    return {};
}

int leftovers(const QString& dir)
{
    return int(QDir(dir).entryList({QStringLiteral("*.gz"), QStringLiteral("*.new"), QStringLiteral("*.loading")}, QDir::Files).size());
}

void downloads(const QString& dir, const QString& cache)
{
    QDir(dir).removeRecursively();
    const QString es = QStringLiteral("es");
    const QString it = QStringLiteral("it");
    SpeechPacks p(dir);
    QString reason;
    int done = 0;
    QObject::connect(&p, &SpeechPacks::failed, &p, [&](const QString&, const QString& why) { reason = why; });
    QObject::connect(&p, &SpeechPacks::done, &p, [&](const QString&) { ++done; });
    for (const char* c : {"missing", "cut", "stall", "damaged", "long", "page"}) {
        server(c);
        reason.clear();
        p.download(es);
        const bool told = until([&] { return !reason.isEmpty(); });
        check(told && !p.has(es) && p.used() == 0 && leftovers(dir) == 0 && !row(p, es).value(QStringLiteral("busy")).toBool()
                  && row(p, es).value(QStringLiteral("error")).toString() == reason,
              QStringLiteral("download, %1: \"%2\", nothing left behind").arg(QLatin1String(c), reason));
    }
    qputenv("OKSASDR_SPEECH_URL", "http://127.0.0.1:1/none");
    reason.clear();
    p.download(es);
    const bool toldNone = until([&] { return !reason.isEmpty(); });
    check(toldNone && p.used() == 0 && reason.startsWith(QLatin1String("No answer")), QStringLiteral("download, no server: \"%1\"").arg(reason));

    // The address points nowhere yet, and the environment may only point to
    // this computer.
    for (const char* a : {"", "https://example.com/files", "http://10.0.0.1/files", "http://127.0.0.1.example.com/files", "file:///etc", "etc"}) {
        qputenv("OKSASDR_SPEECH_URL", a);
        reason.clear();
        p.download(es);
        check(reason == QLatin1String("There is no place to download it from yet.") && p.used() == 0 && leftovers(dir) == 0,
              QStringLiteral("address \"%1\": \"%2\"").arg(QLatin1String(a), reason));
    }
    // Sent on to another address, as GitHub does. It fills the folder too.
    server("moved");
    p.download(es);
    check(until([&] { return p.has(es); }), QStringLiteral("sent on to another address"));
    p.remove(es);
    // A folder of this computer: the test server's own.
    qputenv("OKSASDR_SPEECH_URL", cache.toLocal8Bit());
    done = 0;
    p.download(es);
    check(until([&] { return done == 1; }) && p.has(es) && leftovers(dir) == 0, QStringLiteral("from a folder"));
    p.remove(es);
    qputenv("OKSASDR_SPEECH_URL", QByteArray(cache.toLocal8Bit() + "/none"));
    reason.clear();
    p.download(es);
    check(until([&] { return !reason.isEmpty(); }) && p.used() == 0, QStringLiteral("a folder without the files: \"%1\"").arg(reason));

    // The app ended in the middle of a download: told at the next start.
    server("slow");
    p.download(es);
    until([&] { return row(p, es).value(QStringLiteral("progress")).toDouble() > 0.2; });
    {
        const QString copy = dir + QStringLiteral("-killed");
        QDir(copy).removeRecursively();
        QDir().mkpath(copy);
        const QFileInfoList files = QDir(dir).entryInfoList(QDir::Files);
        for (const QFileInfo& f : files) {
            QFile::copy(f.filePath(), copy + QLatin1Char('/') + f.fileName());
        }
        const int left = leftovers(copy);
        const SpeechPacks next(copy);
        check(left >= 2 && leftovers(copy) == 0 && next.used() == 0
                  && row(next, es).value(QStringLiteral("error")).toString() == QLatin1String("The download was cut off. Try again."),
              QStringLiteral("ended in the middle (%1 files left): cleaned and told at the next start").arg(left));
        const SpeechPacks third(copy);
        check(row(third, es).value(QStringLiteral("error")).toString().isEmpty(), QStringLiteral("told once"));
        QDir(copy).removeRecursively();
    }
    p.cancel(es);

    // Cancelled in the middle, then at once again.
    server("slow");
    p.download(es);
    until([&] { return row(p, es).value(QStringLiteral("progress")).toDouble() > 0.3; });
    p.cancel(es);
    check(!row(p, es).value(QStringLiteral("busy")).toBool() && !p.has(es) && p.used() == 0,
          QStringLiteral("cancelled at 30 %: nothing left behind"));
    server("ok");
    // Cancelled at every stage, unpacking too.
    for (int ms : {1, 20, 60, 120, 200, 300, 400, 600}) {
        p.download(es);
        QElapsedTimer t;
        t.start();
        until([&] { return t.elapsed() >= ms; });
        p.cancel(es);
        p.download(es);
        p.cancel(es);
    }
    const auto none = [&] { return !p.has(es) && p.used() == 0 && leftovers(dir) == 0; };
    until([] { return false; }, 1.5);
    until(none, 20);   // what was being unpacked ends
    until([] { return false; }, 0.5);
    check(none(), QStringLiteral("cancelled at eight moments: nothing left behind"));

    // Two that share the recogniser, at the same time.
    done = 0;
    p.download(es);
    p.download(it);
    check(until([&] { return done == 2; }) && p.has(es) && p.has(it) && leftovers(dir) == 0,
          QStringLiteral("Spanish and Italian at the same time"));
    p.remove(es);
    check(!p.has(es) && p.has(it), QStringLiteral("Spanish removed, Italian stays"));
    check(row(p, es).value(QStringLiteral("shares")).toString() == QLatin1String("Italian")
              && row(p, es).value(QStringLiteral("missing")).toLongLong() < row(p, es).value(QStringLiteral("bytes")).toLongLong() / 2,
          QStringLiteral("Spanish then takes %1 MB, not %2: it shares a part with Italian")
              .arg(row(p, es).value(QStringLiteral("missing")).toLongLong() / 1000000)
              .arg(row(p, es).value(QStringLiteral("bytes")).toLongLong() / 1000000));
    p.remove(it);
    check(p.used() == 0, QStringLiteral("the last one removed: the disk is empty"));
    done = 0;
    p.download(es);
    check(until([&] { return done == 1; }) && p.has(es), QStringLiteral("downloaded again"));
    const SpeechPacks again(dir);
    check(again.has(es), QStringLiteral("there after a restart"));
}

struct Heard {
    int done = 0;
    int dropped = 0;
    int skipped = 0;
    int finished = 0;
    int ready = 0;
    QString failed;
    QString text;
};

void listen(LiveTranslation& t, Heard& h)
{
    QObject::connect(&t, &LiveTranslation::caption, &t, [&h](const LiveCaption& c) {
        if (c.done) {
            c.dropped ? ++h.dropped : ++h.done;
            h.text += c.english + QLatin1Char('\n');
        }
    });
    QObject::connect(&t, &LiveTranslation::ready, &t, [&h](double) { ++h.ready; });
    QObject::connect(&t, &LiveTranslation::failed, &t, [&h](const QString& why) { h.failed = why; });
    QObject::connect(&t, &LiveTranslation::skipped, &t, [&h](double) { ++h.skipped; });
    QObject::connect(&t, &LiveTranslation::finished, &t, [&h] { ++h.finished; });
}

void feedAll(LiveTranslation& t, const std::vector<float>& x, int rate)
{
    for (size_t i = 0; i < x.size(); i += 1600) {
        t.feed(x.data() + i, int(std::min<size_t>(1600, x.size() - i)), 1, rate);
        QCoreApplication::processEvents();
    }
}

void translation(const QString& dir, const QString& wav)
{
    QFile f(wav);
    if (!f.open(QIODevice::ReadOnly)) {
        check(false, wav);
        return;
    }
    const QByteArray d = f.readAll().mid(44);
    std::vector<float> x(size_t(d.size() / 2));
    for (size_t i = 0; i < x.size(); ++i) {
        x[i] = float(reinterpret_cast<const qint16*>(d.constData())[i]) / 32768.0f;
    }
    const std::vector<float> part(x.begin(), x.begin() + std::min<std::ptrdiff_t>(std::ptrdiff_t(x.size()), 16000 * 25));
    const SpeechPacks p(dir);
    LiveTranslation::Setup setup = p.setup(QStringLiteral("es"));
    setup.wait = true;
    setup.growing = false;
    setup.limit = 0.0f;
    QString first;
    {
        LiveTranslation t;
        Heard h;
        listen(t, h);
        t.start(setup);
        feedAll(t, part, 16000);
        t.finish();
        check(until([&] { return h.finished == 1; }) && h.done > 0, QStringLiteral("25 s of speech: %1 captions").arg(h.done));
        first = h.text;
        // The same object again, and the same text.
        h = {};
        t.start(setup);
        feedAll(t, part, 16000);
        t.finish();
        check(until([&] { return h.finished == 1; }) && h.text == first, QStringLiteral("a second time: the same text"));
        // A new frequency in the middle of a sentence.
        h = {};
        t.start(setup);
        const std::vector<float> a(part.begin(), part.begin() + 16000 * 8);
        feedAll(t, a, 16000);
        t.breakHere();
        feedAll(t, a, 16000);
        t.finish();
        check(until([&] { return h.finished == 1; }) && h.done >= 2, QStringLiteral("a break in a sentence: %1 captions").arg(h.done));
        // Other sample rates in the middle, silence, garbage numbers.
        h = {};
        t.start(setup);
        feedAll(t, a, 16000);
        feedAll(t, a, 48000);
        feedAll(t, std::vector<float>(48000, 0.0f), 24000);
        feedAll(t, std::vector<float>(48000, std::numeric_limits<float>::quiet_NaN()), 24000);
        feedAll(t, std::vector<float>(48000, 1e30f), 24000);
        t.feed(a.data(), 0, 1, 16000);
        t.feed(nullptr, 100, 1, 16000);
        t.feed(a.data(), 100, 0, 16000);
        t.feed(a.data(), 100, 1, 100);
        feedAll(t, a, 16000);
        t.finish();
        check(until([&] { return h.finished == 1; }), QStringLiteral("other rates, silence, not-a-number, huge numbers"));
    }
    // Stopped and started at every moment, also while loading and with much audio waiting.
    {
        LiveTranslation t;
        Heard h;
        listen(t, h);
        qint64 longest = 0;
        for (int i = 0; i < 24; ++i) {
            t.start(setup);
            QElapsedTimer c;
            c.start();
            const int ms = QRandomGenerator::global()->bounded(i % 3 == 0 ? 2500 : 300);
            size_t at = 0;
            LiveTranslation::Setup now = setup;
            now.wait = false;
            while (c.elapsed() < ms) {
                t.feed(part.data() + at, 1600, 1, 16000);
                at = (at + 1600) % (part.size() - 1600);
                until([] { return false; }, 0.01);
            }
            QElapsedTimer s;
            s.start();
            t.stop();
            longest = std::max(longest, s.elapsed());
        }
        h = {};
        until([] { return false; }, 1.0);
        check(h.done == 0 && h.ready == 0 && h.finished == 0, QStringLiteral("24 stops at any moment: nothing comes after a stop"));
        check(longest < 50, QStringLiteral("stop() returned in %1 ms at the most").arg(longest));
    }
    // Too much audio at once: left out and told, no growing memory.
    {
        LiveTranslation::Setup s = setup;
        s.wait = false;
        LiveTranslation t;
        Heard h;
        listen(t, h);
        t.start(s);
        for (int i = 0; i < 4; ++i) {
            feedAll(t, x, 16000);
        }
        t.finish();
        check(until([&] { return h.finished == 1; }) && h.skipped > 0, QStringLiteral("minutes of audio at once: some left out and told"));
    }
    // Damaged files on the disk: refused or harmless, never a crash.
    const QString bad = dir + QStringLiteral("-bad");
    for (const QString* which : {&setup.recogniser, &setup.voice, &setup.model, &setup.vocabulary}) {
        for (int kind = 0; kind < 6; ++kind) {
            QFile in(*which);
            check(in.open(QIODevice::ReadOnly), *which);
            QByteArray b = in.readAll();
            const char* name = "";
            switch (kind) {
            case 0: b.clear(); name = "empty"; break;
            case 1: b.truncate(b.size() / 2); name = "half of it"; break;
            case 2: b.fill('\0'); name = "zeros"; break;
            case 3: b = "<html>"; name = "a web page"; break;
            case 4:
                for (int i = 0; i < 64; ++i) {
                    b[QRandomGenerator::global()->bounded(int(std::min<qsizetype>(b.size(), 4096)))] =
                        char(QRandomGenerator::global()->bounded(256));
                }
                name = "a broken beginning";
                break;
            default:
                for (int i = 0; i < 2000; ++i) {
                    b[QRandomGenerator::global()->bounded(int(b.size()))] = char(QRandomGenerator::global()->bounded(256));
                }
                name = "2000 wrong bytes";
            }
            QFile out(bad);
            check(out.open(QIODevice::WriteOnly) && out.write(b) == b.size() && out.flush(), QStringLiteral("written"));
            out.close();
            LiveTranslation::Setup s = setup;
            (which == &setup.recogniser ? s.recogniser : which == &setup.voice ? s.voice : which == &setup.model ? s.model : s.vocabulary) = bad;
            LiveTranslation t;
            Heard h;
            listen(t, h);
            t.start(s);
            until([&] { return h.ready || !h.failed.isEmpty(); });
            if (h.ready) {
                feedAll(t, std::vector<float>(part.begin(), part.begin() + 16000 * 6), 16000);
                t.finish();
                until([&] { return h.finished == 1; });
            }
            check(!h.failed.isEmpty() || h.finished == 1,
                  QStringLiteral("%1 %2: %3").arg(which->section(QLatin1Char('/'), -1), QLatin1String(name),
                                                  h.failed.isEmpty() ? QStringLiteral("loads, ends") : h.failed));
        }
    }
    QFile::remove(bad);
}

// How the app uses it: what starts it, what stops it, what is shown.
int threads()
{
    return int(QDir(QStringLiteral("/proc/self/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size());
}

qint64 memoryMb()
{
    QFile f(QStringLiteral("/proc/self/statm"));
    return f.open(QIODevice::ReadOnly) ? f.readAll().split(' ').value(1).toLongLong() * 4096 / 1000000 : 0;
}

double cpuSeconds()
{
    timespec t{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
}

// In a program run of its own (no CACHE), for its numbers of memory.
void inTheApp(const QString& dir, const QString& wav)
{
    QFile f(wav);
    if (!f.open(QIODevice::ReadOnly)) {
        check(false, wav);
        return;
    }
    const QByteArray d = f.readAll().mid(44);
    std::vector<float> x(size_t(std::min<qsizetype>(d.size() / 2, 16000 * 40)));
    for (size_t i = 0; i < x.size(); ++i) {
        x[i] = float(reinterpret_cast<const qint16*>(d.constData())[i]) / 32768.0f;
    }
    QHash<QString, QString> kept;
    const MobileTranslation::Store store{[&](const QString& k) { return kept.value(k); },
                                         [&](const QString& k, const QString& v) { kept.insert(k, v); }};
    MobileTranslation::Scene s;
    s.connected = s.voice = true;
    s.slice = 0;
    s.mode = QStringLiteral("USB");
    s.mhz = 14.236;
    const QString es = QStringLiteral("es");
    const int before = threads();
    const qint64 mb = memoryMb();
    MobileTranslation t(store, dir);
    MobileTranslation other(&t);
    int texts = 0;
    QStringList said;
    QObject::connect(&t, &MobileTranslation::log, &t, [&](const QString& w) { said << w; });
    // Sound in real time, so many seconds from there on.
    const auto play = [&](MobileTranslation& to, double from, double seconds) {
        QElapsedTimer clock;
        clock.start();
        size_t at = size_t(from * 16000);
        const size_t end = std::min(x.size(), at + size_t(seconds * 16000));
        while (at < end) {
            if (to.wantsAudio()) {
                to.feed(x.data() + at, 320, 1, 16000);
            }
            at += 320;
            until([&] { return double(clock.elapsed()) >= (double(at) / 16.0 - from * 1000); }, 1);
        }
    };
    const auto finished = [](const MobileTranslation& of) {
        int n = 0;
        const QVariantList all = of.lines();
        for (const QVariant& v : all) {
            n += v.toMap().value(QStringLiteral("done")).toBool() ? 1 : 0;
        }
        return n;
    };

    check(t.language().isEmpty() && !t.shown() && !t.originals() && t.growing() && t.rows() == 3, QStringLiteral("off at first"));
    t.setScene(s);
    t.view(true);
    double cpu = cpuSeconds();
    play(t, 0, 12);
    const double idle = cpuSeconds() - cpu;
    check(!t.wantsAudio() && threads() == before && memoryMb() - mb < 3,
          QStringLiteral("off: %1 threads more, %2 MB more; 12 s took %3 s of a processor (this test's own)").arg(threads() - before).arg(memoryMb() - mb).arg(idle, 0, 'f', 2));
    t.setLanguage(QStringLiteral("xx"));
    t.setLanguage(QStringLiteral("ja"));
    check(t.language().isEmpty(), QStringLiteral("a language that is not on the device is not taken"));

    t.setLanguage(es);
    check(t.shown() && t.wantsAudio() && t.note() == QStringLiteral("Starting…"), QStringLiteral("on: \"%1\"").arg(t.note()));
    check(until([&] { return t.note() == QStringLiteral("Listening…"); }, 20), QStringLiteral("then \"%1\"").arg(t.note()));
    cpu = cpuSeconds();
    play(t, 0, 12);
    const double busy = cpuSeconds() - cpu;
    until([&] { return finished(t) > 0; }, 20);
    texts = finished(t);
    check(texts > 0 && threads() == before + 1,
          QStringLiteral("12 s of speech: %1 lines; %2 thread more, %3 MB more; %4 s of a processor").arg(texts).arg(threads() - before).arg(memoryMb() - mb).arg(busy, 0, 'f', 2));
    check(other.language() == es && other.languageName() == QLatin1String("Spanish") && !other.wantsAudio() && !other.shown(),
          QStringLiteral("a second radio not connected does not run"));

    // Transmitting.
    s.transmitting = true;
    t.setScene(s);
    const int was = finished(t);
    play(t, 12, 2);
    until([] { return false; }, 1.5);
    check(t.note() == QLatin1String("Paused while transmitting") && t.wantsAudio() && finished(t) >= was,
          QStringLiteral("transmitting: \"%1\", the lines stay").arg(t.note()));
    const QVariantList held = t.lines();
    play(t, 14, 3);
    check(t.lines() == held, QStringLiteral("nothing is read while transmitting"));
    s.transmitting = false;
    t.setScene(s);
    check(t.note() != QLatin1String("Paused while transmitting"), QStringLiteral("receiving again"));

    // Another station in the middle of a sentence: nothing of the first one's
    // comes after it.
    play(t, 0, 5);
    s.mhz += 0.003;
    t.setScene(s);
    check(t.lines().isEmpty() && t.note() == QStringLiteral("Listening…"), QStringLiteral("tuned 3 kHz: \"%1\"").arg(t.note()));
    until([] { return false; }, 5);
    check(t.lines().isEmpty(), QStringLiteral("the sentence cut by it does not come later"));
    for (int i = 0; i < 4; ++i) {
        play(t, 0, 2.5);
        s.mhz += 0.0002;
        t.setScene(s);
    }
    check(t.lines().isEmpty(), QStringLiteral("small steps add up to another station"));

    // The slice listens through a KiwiSDR or another FLEX, then not.
    {
        QObject kiwi;
        int taps = 0;
        const auto tapped = QObject::connect(&t, &MobileTranslation::wantsAudioChanged, &t, [&](bool wants) { taps += wants ? 1 : 0; });
        play(t, 0, 5);
        s.receiver = &kiwi;
        t.setScene(s);
        check(taps == 1 && t.wantsAudio() && t.receiver() == &kiwi && t.lines().isEmpty(), QStringLiteral("another receiver: its sound is asked for, the lines go"));
        t.setScene(s);
        s.receiver.clear();
        t.setScene(s);
        check(taps == 2 && t.wantsAudio() && !t.receiver(), QStringLiteral("and this radio's again"));
        QObject::disconnect(tapped);
    }

    // The mode, the sound on the radio, the app away, no view, disconnected.
    s.voice = false;
    s.mode = QStringLiteral("CW");
    t.setScene(s);
    check(!t.shown() && !t.wantsAudio(), QStringLiteral("CW: no box, not running"));
    s.voice = true;
    s.mode = QStringLiteral("LSB");
    t.setScene(s);
    check(t.shown() && t.wantsAudio(), QStringLiteral("LSB: running"));
    s.here = false;
    t.setScene(s);
    check(t.shown() && !t.wantsAudio() && t.note().contains(QLatin1String("on the radio")), QStringLiteral("sound on the radio: \"%1\"").arg(t.note()));
    s.here = true;
    s.front = false;
    t.setScene(s);
    check(!t.wantsAudio(), QStringLiteral("turned on with the app away: waits"));
    s.front = true;
    t.setScene(s);
    t.view(false);
    until([] { return false; }, 1);
    check(t.wantsAudio(), QStringLiteral("out of view for a second: goes on"));
    check(until([&] { return !t.wantsAudio(); }, 3), QStringLiteral("for two: stops"));
    t.view(true);
    check(t.wantsAudio(), QStringLiteral("in view again: runs"));

    // The second radio's page takes the first one's place.
    MobileTranslation::Scene two = s;
    two.mhz = 7.150;
    other.setScene(two);
    other.view(true);
    t.view(false);
    until([] { return false; }, 2.5);
    check(!t.wantsAudio() && other.wantsAudio(), QStringLiteral("two radios: the one in view runs"));
    play(other, 0, 12);
    until([&] { return finished(other) > 0; }, 20);
    check(finished(other) > 0, QStringLiteral("and writes: %1 lines").arg(finished(other)));
    other.setRows(5);
    check(t.rows() == 5 && other.wantsAudio(), QStringLiteral("a setting made on its page is the other's too"));
    other.setGrowing(false);
    check(!t.growing() && other.wantsAudio() && finished(other) > 0, QStringLiteral("words while spoken off: the lines stay, it runs"));

    // Off: thread and memory gone.
    other.setLanguage(QString());
    check(t.language().isEmpty() && !other.wantsAudio() && !other.shown() && other.lines().isEmpty(), QStringLiteral("off from the second radio's page"));
    const bool gone = until([&] { return threads() == before; }, 5);
    malloc_trim(0);   // what the C library keeps for the next one who asks
    check(gone, QStringLiteral("off again: %1 threads more, %2 MB more").arg(threads() - before).arg(memoryMb() - mb));
    check(kept.value(QStringLiteral("MobileTranslateLines")) == QLatin1String("5"), QStringLiteral("kept"));

    // Removed while it runs.
    t.view(true);
    t.setLanguage(es);
    until([&] { return t.note() == QStringLiteral("Listening…"); }, 20);
    t.remove(es);
    check(t.language().isEmpty() && until([&] { return !t.info(es).value(QStringLiteral("have")).toBool(); }, 10),
          QStringLiteral("removed while it runs: off, and gone from the disk"));
    // Chosen, but the files are gone at the next start.
    kept.insert(QStringLiteral("MobileTranslateLanguage"), es);
    const MobileTranslation next(store, dir);
    check(next.language().isEmpty() && kept.value(QStringLiteral("MobileTranslateLanguage")).isEmpty(), QStringLiteral("files gone: off at the next start"));
    bool words = false;
    for (const QString& w : std::as_const(said)) {
        words = words || w.size() > 90;
    }
    check(!words && !said.isEmpty(), QStringLiteral("the log: %1").arg(said.mid(0, 4).join(QStringLiteral(" | "))));
}

// A disk with no room, and one that fills in the middle: DIR is on a small one
// of its own (the .sh makes it).
void noRoom(const QString& dir)
{
    QDir(dir).removeRecursively();
    const QString es = QStringLiteral("es");
    SpeechPacks p(dir);
    QString reason;
    QObject::connect(&p, &SpeechPacks::failed, &p, [&](const QString&, const QString& why) { reason = why; });
    const auto fill = [&dir](qint64 leave) {
        QFile f(QFileInfo(dir).path() + QStringLiteral("/filler"));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Append)) {
            return;
        }
        const QByteArray mb(1 << 20, 'x');
        while (QStorageInfo(QFileInfo(dir).path()).bytesAvailable() > leave && f.write(mb) == mb.size() && f.flush()) {
        }
    };
    const QString told = QStringLiteral("There is not enough free space on this device.");
    // In the download itself, and in unpacking the first file (35 MB to 39).
    for (const qint64 leave : {5'000'000, 30'000'000}) {
        server("slow");
        reason.clear();
        p.download(es);
        until([&] { return row(p, es).value(QStringLiteral("progress")).toDouble() > 0.2; }, 20);
        fill(leave);
        until([&] { return !reason.isEmpty(); });
        check(reason == told && !p.has(es) && leftovers(dir) == 0,
              QStringLiteral("the disk fills in the middle, %1 MB left: \"%2\"").arg(leave / 1000000).arg(reason));
        QFile::remove(QFileInfo(dir).path() + QStringLiteral("/filler"));
    }
    fill(100'000'000);
    reason.clear();
    server("ok");
    p.download(es);
    check(reason == told && leftovers(dir) == 0, QStringLiteral("no room at the start: \"%1\"").arg(reason));
    QFile::remove(QFileInfo(dir).path() + QStringLiteral("/filler"));
    p.download(es);
    check(until([&] { return p.has(es); }) && leftovers(dir) == 0, QStringLiteral("room again: downloaded"));
}

// Every language of the list: downloaded, started and removed.
void everyLanguage(const QString& dir)
{
    QDir(dir).removeRecursively();
    SpeechPacks p(dir);
    server("moved");
    QStringList bad;
    const QVariantList all = p.languages();
    for (const QVariant& v : all) {
        const QString code = v.toMap().value(QStringLiteral("code")).toString();
        p.download(code);
        until([&] { return p.has(code) || !row(p, code).value(QStringLiteral("error")).toString().isEmpty(); });
        const double mb = double(row(p, code).value(QStringLiteral("used")).toLongLong()) / 1e6;
        LiveTranslation t;
        Heard h;
        listen(t, h);
        t.start(p.setup(code));
        const bool ok = until([&] { return h.ready == 1 || !h.failed.isEmpty(); }, 60) && h.ready == 1;
        std::printf("     %s %s: %.0f MB %s\n", qPrintable(code), qPrintable(v.toMap().value(QStringLiteral("name")).toString()), mb,
                    ok ? "starts" : qPrintable(row(p, code).value(QStringLiteral("error")).toString() + h.failed));
        if (!ok) {
            bad << code;
        }
    }
    check(all.size() == 36 && bad.isEmpty(), QStringLiteral("every language downloads and starts (%1)").arg(all.size()));
    const double whole = double(p.used()) / 1e6;
    for (const QVariant& v : all) {
        p.remove(v.toMap().value(QStringLiteral("code")).toString());
    }
    check(p.used() == 0, QStringLiteral("all %1 MB of them removed: the folder is empty").arg(whole, 0, 'f', 0));
}
} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 3 && argc != 4) {
        std::printf("live_translation_test DIR SPANISH.wav|noroom|all [CACHE]\n");
        return 2;
    }
    const QString dir = QString::fromLocal8Bit(argv[1]);
    if (qstrcmp(argv[2], "noroom") == 0) {
        noRoom(dir);
    } else if (qstrcmp(argv[2], "all") == 0) {
        everyLanguage(dir);
    } else if (argc == 4) {
        downloads(dir, QString::fromLocal8Bit(argv[3]));
        translation(dir, QString::fromLocal8Bit(argv[2]));
    } else {
        inTheApp(dir, QString::fromLocal8Bit(argv[2]));
    }
    std::printf("%d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
