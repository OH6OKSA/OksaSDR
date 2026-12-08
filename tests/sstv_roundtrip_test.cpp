// SSTV (roadmap 327): SstvEncoder's audio through the actual SstvDecoder
// worker. Every mode clean, from its VIS: the picture back within a mean
// error per colour; some modes again mistuned, with the sender's clock off
// and in white noise; a picture joined late (no VIS, the top lost), its
// mode named by the line length; and noise alone making no picture.
#include "core/DecoderPcmAdapter.h"
#include "core/SstvDecoder.h"
#include "core/SstvEncoder.h"
#include "core/SstvModes.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QSet>
#include <QThread>

#include <cmath>
#include <cstdio>
#include <functional>
#include <random>

using namespace AetherSDR;

namespace {
int failures = 0;
int checks = 0;
bool table = false;

void check(bool value, const QString& message)
{
    ++checks;
    if (!value) {
        ++failures;
    }
    if (!value || table) {
        std::printf("[%s] %s\n", value ? " OK " : "FAIL", qPrintable(message));
        std::fflush(stdout);
    }
}

void pumpUntil(const std::function<bool()>& done, int ms)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!done() && elapsed.elapsed() < ms) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
        QThread::msleep(2);
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
}

// Colour bars over a grey ramp and a dark-to-light band: every level and
// colour the modes carry, in blocks wide enough that a pixel's smear at
// their edges does not decide the result.
QImage testPicture(int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    QPainter p(&img);
    const QColor bars[] = {Qt::white, Qt::yellow, Qt::cyan, Qt::green, Qt::magenta, Qt::red, Qt::blue, Qt::black};
    for (int i = 0; i < 8; ++i) {
        p.fillRect(QRect(i * w / 8, 0, w / 8 + 1, h / 2), bars[i]);
    }
    for (int x = 0; x < w; ++x) {
        const int g = 255 * x / (w - 1);
        p.fillRect(QRect(x, h / 2, 1, h / 4), QColor(g, g, g));
        p.fillRect(QRect(x, 3 * h / 4, 1, h / 4 + 1), QColor(g, 255 - g, 128));
    }
    p.end();
    return img;
}

// The mean absolute error per colour (0..255) over rows [fromRow, h), and
// away from the bars' edges (3 pixels each side).
double meanError(const QImage& want, const QImage& got, int fromRow, bool gray)
{
    if (got.size() != want.size()) {
        return 999.0;
    }
    double sum = 0.0;
    qint64 n = 0;
    const int w = want.width();
    for (int y = fromRow; y < want.height(); ++y) {
        for (int x = 0; x < w; ++x) {
            const int bar = (x * 8) % w;   // distance into a bar
            if (y < want.height() / 2 && (bar < 3 * 8 || bar > w - 3 * 8)) {
                continue;
            }
            const QRgb a = want.pixel(x, y), b = got.pixel(x, y);
            if (gray) {
                const double la = 0.299 * qRed(a) + 0.587 * qGreen(a) + 0.114 * qBlue(a);
                const double lb = 0.299 * qRed(b) + 0.587 * qGreen(b) + 0.114 * qBlue(b);
                sum += std::abs(la - lb);
                ++n;
            } else {
                sum += std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) + std::abs(qBlue(a) - qBlue(b));
                n += 3;
            }
        }
    }
    return n ? sum / n : 999.0;
}

struct Run {
    QString mode;
    double offsetHz = 0.0;     // the signal this far off (mistuned)
    double clock = 1.0;        // the sender's sample clock, relative
    double snrDb = 99.0;       // white noise, SNR in 3 kHz
    double skipFraction = 0.0; // the start cut this much into the picture (no VIS)
    bool noise = false;        // noise only
    unsigned seed = 1;
    double headerCutMs = 0.0;  // the start cut this far into the VIS header
};

struct Result {
    bool started = false;
    bool finished = false;
    QString modeId;
    bool vis = false;
    bool complete = false;
    double offsetHz = 0.0;
    QImage image;
};

Result decode(const Run& r, const QImage& picture)
{
    const sstv::Mode* mode = sstv::modeById(r.mode);
    QVector<float> audio;
    if (r.noise) {
        audio.resize(30 * 24000);
    } else {
        sstv::SstvEncoder enc(picture, *mode, 24000.0 * r.clock, true, 0.7f);
        audio = enc.renderAll();
        if (r.headerCutMs > 0.0) {
            audio = audio.mid(int(r.headerCutMs * 24.0 * r.clock));
        }
        if (r.skipFraction > 0.0) {
            const int cut = int((sstv::kHeaderMs / 1000.0 + r.skipFraction * mode->durationS()) * 24000.0 * r.clock);
            audio = audio.mid(cut);
        }
    }
    // The sender's clock: its samples played at 24 kHz.
    if (r.clock != 1.0) {
        QVector<float> out;
        out.reserve(int(audio.size() / r.clock) + 1);
        for (double t = 0.0; t < audio.size() - 1; t += r.clock) {
            const int i = int(t);
            const double f = t - i;
            out.append(float(audio[i] * (1.0 - f) + audio[i + 1] * f));
        }
        audio = out;
    }
    // Mistuned: the whole signal moved (a single-sideband shift).
    if (r.offsetHz != 0.0) {
        // An analytic signal by a Hilbert FIR, then rotated.
        constexpr int taps = 255;
        std::vector<double> h(taps, 0.0);
        for (int k = 0; k < taps; ++k) {
            const int m = k - taps / 2;
            if (m % 2 != 0) {
                const double w = 0.54 - 0.46 * std::cos(2.0 * M_PI * k / (taps - 1));
                h[size_t(k)] = 2.0 / (M_PI * m) * w;
            }
        }
        QVector<float> out(audio.size());
        double ph = 0.0;
        for (int n = 0; n < audio.size(); ++n) {
            double q = 0.0;
            for (int k = 0; k < taps; ++k) {
                const int i = n - k;
                if (i >= 0) {
                    q += h[size_t(k)] * audio[i];
                }
            }
            const int d = n - taps / 2;
            const double i0 = d >= 0 ? audio[d] : 0.0;
            out[n] = float(i0 * std::cos(ph) - q * std::sin(ph));
            ph += 2.0 * M_PI * r.offsetHz / 24000.0;
        }
        audio = out;
    }
    // Lead-in and tail of silence, then the noise.
    audio = QVector<float>(12000, 0.0f) + audio + QVector<float>(24000, 0.0f);
    if (r.snrDb < 90.0 || r.noise) {
        std::mt19937 rng(r.seed);
        const double sigma = std::sqrt(2.0 * 0.7 * 0.7 / std::pow(10.0, (r.noise ? 10.0 : r.snrDb) / 10.0));
        std::normal_distribution<double> g(0.0, sigma);
        for (float& s : audio) {
            s += float(g(rng));
        }
    }

    Result res;
    SstvDecoder decoder;
    QObject::connect(&decoder, &SstvDecoder::imageStarted, &decoder,
                     [&](const QString&, const QString&, bool, int, int) { res.started = true; });
    QObject::connect(&decoder, &SstvDecoder::imageFinished, &decoder,
                     [&](const QImage& img, const QString& id, bool vis, bool complete, double off) {
        if (!res.finished) {
            res.finished = true;
            res.image = img;
            res.modeId = id;
            res.vis = vis;
            res.complete = complete;
            res.offsetHz = off;
        }
    });
    DecoderPcmAdapter adapter;
    adapter.selectRoute(DecoderPcmAdapter::RouteLane::NativeSlice, 21);
    PcmProducer producer;
    producer.start(PcmPurpose::Slice, 21, {24000, PcmLayout::Mono});
    decoder.start();
    for (int offset = 0; offset < audio.size(); offset += 480) {
        const int frames = std::min(480, int(audio.size()) - offset);
        const std::optional<PcmFrame> frame = producer.produce(audio.mid(offset, frames));
        if (const std::optional<DecoderPcmBlock> block = adapter.accept(*frame)) {
            decoder.feedPcmBlock(*block);
        }
        if ((offset / 480) % 25 == 0) {
            pumpUntil([] { return false; }, 1);
            pumpUntil([&] { return decoder.bufferedMs() < 1500; }, 20000);
        }
    }
    pumpUntil([&] { return decoder.bufferedMs() < 10; }, 20000);
    pumpUntil([&] { return res.finished; }, 1500);
    decoder.stop();
    // SSTV_TEST_OUT=DIR keeps each picture received, to look at.
    if (const QByteArray dir = qgetenv("SSTV_TEST_OUT"); !dir.isEmpty() && res.finished) {
        res.image.save(QStringLiteral("%1/%2_%3Hz_%4dB%5.png").arg(QString::fromLocal8Bit(dir), r.mode)
                           .arg(int(r.offsetHz)).arg(int(std::min(r.snrDb, 99.0)))
                           .arg(r.skipFraction > 0 ? QStringLiteral("_late") : QString()));
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    return res;
}

} // namespace

// --decode FILE DIR: a recording (16-bit mono at 24 kHz, raw) through the
// decoder, each picture received saved in DIR: a listen on the air checked
// with the real decoder.
int decodeFile(const QString& path, const QString& dir)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        std::printf("cannot read %s\n", qPrintable(path));
        return 2;
    }
    const QByteArray raw = f.readAll();
    const auto* s16 = reinterpret_cast<const qint16*>(raw.constData());
    const int n = raw.size() / 2;
    QVector<float> audio(n);
    for (int i = 0; i < n; ++i) {
        audio[i] = s16[i] / 32768.0f;
    }
    std::printf("%s: %.1f s\n", qPrintable(path), n / 24000.0);
    SstvDecoder decoder;
    int count = 0;
    QObject::connect(&decoder, &SstvDecoder::imageStarted, &decoder,
                     [&](const QString& id, const QString& name, bool vis, int w, int h) {
        std::printf("started %s (%s) %s %dx%d\n", qPrintable(name), qPrintable(id), vis ? "VIS" : "no VIS", w, h);
        std::fflush(stdout);
    });
    QObject::connect(&decoder, &SstvDecoder::imageFinished, &decoder,
                     [&](const QImage& img, const QString& id, bool vis, bool complete, double off) {
        const QString out = QStringLiteral("%1/rx%2_%3%4.png").arg(dir).arg(++count).arg(id).arg(complete ? QString() : QStringLiteral("_part"));
        img.save(out);
        std::printf("finished %s %s %s offset %.1f Hz -> %s\n", qPrintable(id), vis ? "VIS" : "no VIS",
                    complete ? "complete" : "partial", off, qPrintable(out));
        std::fflush(stdout);
    });
    DecoderPcmAdapter adapter;
    adapter.selectRoute(DecoderPcmAdapter::RouteLane::NativeSlice, 22);
    PcmProducer producer;
    producer.start(PcmPurpose::Slice, 22, {24000, PcmLayout::Mono});
    decoder.start();
    for (int offset = 0; offset < audio.size(); offset += 480) {
        const int frames = std::min(480, int(audio.size()) - offset);
        const std::optional<PcmFrame> frame = producer.produce(audio.mid(offset, frames));
        if (const std::optional<DecoderPcmBlock> block = adapter.accept(*frame)) {
            decoder.feedPcmBlock(*block);
        }
        if ((offset / 480) % 25 == 0) {
            pumpUntil([] { return false; }, 1);
            pumpUntil([&] { return decoder.bufferedMs() < 1500; }, 20000);
        }
    }
    pumpUntil([&] { return decoder.bufferedMs() < 10; }, 20000);
    decoder.finishNow();
    pumpUntil([] { return false; }, 500);
    decoder.stop();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    std::printf("%d pictures\n", count);
    return 0;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc > 3 && QByteArray(argv[1]) == "--decode") {
        return decodeFile(QString::fromLocal8Bit(argv[2]), QString::fromLocal8Bit(argv[3]));
    }
    table = argc > 1 && QByteArray(argv[1]) == "--table";
    const QString only = argc > 2 ? QString::fromLatin1(argv[2]) : QString();

    // The VIS codes are unique, and the encoder's length is the mode's.
    {
        QSet<int> codes;
        for (const sstv::Mode& m : sstv::modes()) {
            check(!codes.contains(m.vis), QStringLiteral("VIS %1 (%2) used once").arg(m.vis).arg(m.id));
            codes.insert(m.vis);
            double sum = 0.0;
            for (const sstv::Segment& s : m.segments) sum += s.lengthMs;
            check(std::abs(sum + m.syncMs - m.lineMs) < 1e-6, QStringLiteral("%1: its parts add up to its line, %2 ms").arg(m.id).arg(m.lineMs, 0, 'f', 4));
        }
    }

    // Every mode, clean, from its VIS.
    for (const sstv::Mode& m : sstv::modes()) {
        if (!only.isEmpty() && m.id != only) continue;
        const QImage pic = testPicture(m.width, m.height);
        const Result r = decode({m.id}, pic);
        const double err = meanError(pic, r.image, 0, m.color == sstv::Color::BW);
        check(r.finished && r.modeId == m.id && r.vis && r.complete && err < 14.0,
              QStringLiteral("%1 clean: mode %2, VIS %3, complete %4, mean error %5")
                  .arg(m.id, -6).arg(r.modeId).arg(r.vis).arg(r.complete).arg(err, 0, 'f', 1));
    }
    if (!only.isEmpty()) {
        std::printf("%d checks, %d failed\n", checks, failures);
        return failures ? 1 : 0;
    }

    // Mistuned 60 Hz, the sender's clock 0.2 % fast, noise at 12 dB.
    for (const QString& id : {QStringLiteral("M1"), QStringLiteral("S1"), QStringLiteral("R36"), QStringLiteral("PD120")}) {
        const sstv::Mode* m = sstv::modeById(id);
        const QImage pic = testPicture(m->width, m->height);
        const Result r = decode({id, 60.0, 1.002, 12.0}, pic);
        const double err = meanError(pic, r.image, 0, false);
        check(r.finished && r.modeId == id && r.complete && err < 30.0 && std::abs(r.offsetHz - 60.0) < 20.0,
              QStringLiteral("%1 +60 Hz, clock +0.2 %, 12 dB: complete %2, offset %3 Hz, mean error %4")
                  .arg(id, -6).arg(r.complete).arg(r.offsetHz, 0, 'f', 1).arg(err, 0, 'f', 1));
    }

    // Joined late: no VIS, the first fifth lost; the mode from the lines.
    for (const QString& id : {QStringLiteral("M1"), QStringLiteral("M2"), QStringLiteral("S1"), QStringLiteral("S2"),
                              QStringLiteral("R36"), QStringLiteral("R72"), QStringLiteral("PD50"), QStringLiteral("PD120"),
                              QStringLiteral("W2180")}) {
        const sstv::Mode* m = sstv::modeById(id);
        const QImage pic = testPicture(m->width, m->height);
        const Result r = decode({id, 0.0, 1.0, 99.0, 0.2}, pic);
        check(r.finished && r.modeId == id && !r.vis,
              QStringLiteral("%1 joined late: mode %2, VIS %3").arg(id, -6).arg(r.modeId).arg(r.vis));
    }

    // The VIS break in the decoder's first moments, as after a restart (a
    // band change): the leader before it lies before the decoder's first
    // sample. Beta 137 read its history there with a negative index and
    // crashed on Android 17's checked memory (Pixel 9, Galaxy S25); the
    // picture is now taken from its VIS as usual.
    for (const double cutMs : {250.0, 280.0, 295.0}) {
        const sstv::Mode* m = sstv::modeById(QStringLiteral("R36"));
        const QImage pic = testPicture(m->width, m->height);
        Run run{QStringLiteral("R36")};
        run.headerCutMs = cutMs;
        const Result r = decode(run, pic);
        check(r.finished && r.modeId == QLatin1String("R36") && r.vis,
              QStringLiteral("VIS break %1 ms after the start: mode %2, VIS %3")
                  .arg(300.0 - cutMs, 0, 'f', 0).arg(r.modeId).arg(r.vis));
    }

    // Noise alone: no picture.
    {
        const Result r = decode({QStringLiteral("M1"), 0.0, 1.0, 99.0, 0.0, true}, QImage());
        check(!r.finished, QStringLiteral("noise alone: no picture (%1)").arg(r.finished ? r.modeId : QStringLiteral("none")));
    }

    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
