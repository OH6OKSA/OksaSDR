// The live translation (roadmap 585) without the app: downloads that go wrong,
// damaged files, stops at every moment. Needs its library and the network
// once, so it is not a part of run.sh:
//   mobile/tools/build-speech.sh linux
//   python3 mobile/tools/speech-pack-mock.py CACHE &
//   mobile/tests/live_translation_test.sh DIR SPANISH.wav   (16 kHz, 16 bits, mono)
#include "../src/SpeechPacks.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QRandomGenerator>
#include <QTimer>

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
    return int(QDir(dir).entryList({QStringLiteral("*.gz"), QStringLiteral("*.new")}, QDir::Files).size());
}

void downloads(const QString& dir)
{
    QDir(dir).removeRecursively();
    const QString es = QStringLiteral("es");
    const QString it = QStringLiteral("it");
    SpeechPacks p(dir);
    QString reason;
    int done = 0;
    QObject::connect(&p, &SpeechPacks::failed, &p, [&](const QString&, const QString& why) { reason = why; });
    QObject::connect(&p, &SpeechPacks::done, &p, [&](const QString&) { ++done; });
    for (const char* c : {"missing", "cut", "damaged", "long", "page"}) {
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
    check(until([&] { return !reason.isEmpty(); }) && p.used() == 0, QStringLiteral("download, no server: \"%1\"").arg(reason));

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
    until([] { return false; }, 1.5);   // what was being unpacked ends
    check(!p.has(es) && p.used() == 0 && leftovers(dir) == 0, QStringLiteral("cancelled at eight moments: nothing left behind"));

    // Two that share the recogniser, at the same time.
    done = 0;
    p.download(es);
    p.download(it);
    check(until([&] { return done == 2; }) && p.has(es) && p.has(it) && leftovers(dir) == 0,
          QStringLiteral("Spanish and Italian at the same time"));
    p.remove(es);
    check(!p.has(es) && p.has(it), QStringLiteral("Spanish removed, Italian stays"));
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
} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 3) {
        std::printf("live_translation_test DIR SPANISH.wav\n");
        return 2;
    }
    const QString dir = QString::fromLocal8Bit(argv[1]);
    downloads(dir);
    translation(dir, QString::fromLocal8Bit(argv[2]));
    std::printf("%d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
