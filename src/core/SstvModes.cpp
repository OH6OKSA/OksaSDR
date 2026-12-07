#include "SstvModes.h"

#include <algorithm>
#include <cmath>

namespace AetherSDR::sstv {

namespace {

// A scan line as sent, in order; one item is the sync pulse. Begin times
// come out from the sync's end.
struct Item {
    enum Kind { Sync, Tone, Pixels } kind;
    double ms;
    double hz = 0.0;
    int channel = 0;
};

Mode make(const QString& id, const QString& name, int vis, int width, int height, Color color,
          const QVector<Item>& line, int linesPerSync = 1, int repeat = 1, double firstSyncExtraMs = 0.0)
{
    Mode m;
    m.id = id;
    m.name = name;
    m.vis = vis;
    m.width = width;
    m.height = height;
    m.color = color;
    m.linesPerSync = linesPerSync;
    m.repeat = repeat;
    double t = 0.0;
    double syncEnd = 0.0;
    for (const Item& it : line) {
        if (it.kind == Item::Sync) {
            m.syncMs = it.ms;
            syncEnd = t + it.ms;
        }
        t += it.ms;
    }
    m.lineMs = t;
    t = 0.0;
    for (const Item& it : line) {
        if (it.kind != Item::Sync) {
            Segment s;
            s.kind = it.kind == Item::Pixels ? Segment::Pixels : Segment::Tone;
            s.beginMs = t - syncEnd;
            s.lengthMs = it.ms;
            s.hz = it.hz;
            s.channel = it.channel;
            m.segments.append(s);
        }
        t += it.ms;
    }
    // The first line's sync ends this long after the VIS: its own pulse
    // (right after the stop bit) and, for Scottie, the extra start sync and
    // the green and blue scans sent before the line's sync.
    m.firstSyncMs = firstSyncExtraMs > 0.0 ? firstSyncExtraMs : m.syncMs;
    return m;
}

Mode martin(const QString& id, const QString& name, int vis, double channelMs, int height, int repeat)
{
    const double sep = 0.572;
    return make(id, name, vis, 320, height, Color::GBR,
                {{Item::Sync, 4.862}, {Item::Tone, sep, kBlackHz},
                 {Item::Pixels, channelMs, 0, 0}, {Item::Tone, sep, kBlackHz},
                 {Item::Pixels, channelMs, 0, 1}, {Item::Tone, sep, kBlackHz},
                 {Item::Pixels, channelMs, 0, 2}, {Item::Tone, sep, kBlackHz}},
                1, repeat);
}

Mode scottie(const QString& id, const QString& name, int vis, double channelMs)
{
    const double sep = 1.5;
    const double sync = 9.0;
    // After the VIS: a start sync, then the first line's separator, green,
    // separator and blue before the line's own sync.
    const double first = sync + 2 * (sep + channelMs) + sync;
    return make(id, name, vis, 320, 256, Color::GBR,
                {{Item::Tone, sep, kBlackHz}, {Item::Pixels, channelMs, 0, 0},
                 {Item::Tone, sep, kBlackHz}, {Item::Pixels, channelMs, 0, 1},
                 {Item::Sync, sync}, {Item::Tone, sep, kBlackHz},
                 {Item::Pixels, channelMs, 0, 2}},
                1, 1, first);
}

Mode pd(const QString& id, int vis, int width, int height, double channelMs)
{
    return make(id, QStringLiteral("PD-%1").arg(id.mid(2)), vis, width, height, Color::PD,
                {{Item::Sync, 20.0}, {Item::Tone, 2.08, kBlackHz},
                 {Item::Pixels, channelMs, 0, 0}, {Item::Pixels, channelMs, 0, 1},
                 {Item::Pixels, channelMs, 0, 2}, {Item::Pixels, channelMs, 0, 3}},
                2);
}

Mode wraase(const QString& id, const QString& name, int vis, double channelMs)
{
    return make(id, name, vis, 320, 256, Color::RGB,
                {{Item::Sync, 5.5225}, {Item::Tone, 0.5, kBlackHz},
                 {Item::Pixels, channelMs, 0, 0}, {Item::Pixels, channelMs, 0, 1},
                 {Item::Pixels, channelMs, 0, 2}});
}

Mode pasokon(const QString& id, const QString& name, int vis, double syncMs, double gapMs, double channelMs)
{
    return make(id, name, vis, 640, 496, Color::RGB,
                {{Item::Sync, syncMs}, {Item::Tone, gapMs, kBlackHz},
                 {Item::Pixels, channelMs, 0, 0}, {Item::Tone, gapMs, kBlackHz},
                 {Item::Pixels, channelMs, 0, 1}, {Item::Tone, gapMs, kBlackHz},
                 {Item::Pixels, channelMs, 0, 2}, {Item::Tone, gapMs, kBlackHz}});
}

Mode robotBw(const QString& id, const QString& name, int vis, double yMs, int height, int repeat)
{
    return make(id, name, vis, 320, height, Color::BW, {{Item::Sync, 7.0}, {Item::Pixels, yMs, 0, 0}}, 1, repeat);
}

QVector<Mode> buildModes()
{
    QVector<Mode> m;
    m << martin(QStringLiteral("M1"), QStringLiteral("Martin M1"), 44, 146.432, 256, 1)
      << martin(QStringLiteral("M2"), QStringLiteral("Martin M2"), 40, 73.216, 256, 1)
      << scottie(QStringLiteral("S1"), QStringLiteral("Scottie S1"), 60, 138.240)
      << scottie(QStringLiteral("S2"), QStringLiteral("Scottie S2"), 56, 88.064)
      << scottie(QStringLiteral("SDX"), QStringLiteral("Scottie DX"), 76, 345.6);
    // Robot 36: Y 88 ms, then a separator (1500 Hz on even lines, 2300 Hz on
    // odd: hz 0 here, the encoder and decoder choose) and one chroma, V on
    // even lines, U on odd (channel 1; the line's parity names it).
    m << make(QStringLiteral("R36"), QStringLiteral("Robot 36"), 8, 320, 240, Color::Robot36,
              {{Item::Sync, 9.0}, {Item::Tone, 3.0, kBlackHz}, {Item::Pixels, 88.0, 0, 0},
               {Item::Tone, 4.5, 0.0}, {Item::Tone, 1.5, kLeaderHz}, {Item::Pixels, 44.0, 0, 1}});
    m << make(QStringLiteral("R72"), QStringLiteral("Robot 72"), 12, 320, 240, Color::Robot72,
              {{Item::Sync, 9.0}, {Item::Tone, 3.0, kBlackHz}, {Item::Pixels, 138.0, 0, 0},
               {Item::Tone, 4.5, kBlackHz}, {Item::Tone, 1.5, kLeaderHz}, {Item::Pixels, 69.0, 0, 1},
               {Item::Tone, 4.5, kWhiteHz}, {Item::Tone, 1.5, kLeaderHz}, {Item::Pixels, 69.0, 0, 2}});
    m << pd(QStringLiteral("PD50"), 93, 320, 256, 91.52)
      << pd(QStringLiteral("PD90"), 99, 320, 256, 170.24)
      << pd(QStringLiteral("PD120"), 95, 640, 496, 121.6)
      << pd(QStringLiteral("PD160"), 98, 512, 400, 195.584)
      << pd(QStringLiteral("PD180"), 96, 640, 496, 183.04)
      << pd(QStringLiteral("PD240"), 97, 640, 496, 244.48)
      << pd(QStringLiteral("PD290"), 94, 800, 616, 228.8);
    m << wraase(QStringLiteral("W2180"), QStringLiteral("Wraase SC-2 180"), 55, 235.0)
      << wraase(QStringLiteral("W2120"), QStringLiteral("Wraase SC-2 120"), 63, 156.4925);
    m << pasokon(QStringLiteral("P3"), QStringLiteral("Pasokon P3"), 113, 5.208, 1.042, 640.0 / 4.8)
      << pasokon(QStringLiteral("P5"), QStringLiteral("Pasokon P5"), 114, 7.813, 1.563, 200.0)
      << pasokon(QStringLiteral("P7"), QStringLiteral("Pasokon P7"), 115, 10.417, 2.083, 640.0 / 2.4);
    // Martin M3 / M4: M1 / M2's lines, half as many, each drawn twice.
    m << martin(QStringLiteral("M3"), QStringLiteral("Martin M3"), 36, 146.432, 256, 2)
      << martin(QStringLiteral("M4"), QStringLiteral("Martin M4"), 32, 73.216, 256, 2);
    m << robotBw(QStringLiteral("R24BW"), QStringLiteral("Robot 24 B/W"), 10, 93.0, 240, 1)
      << robotBw(QStringLiteral("R12BW"), QStringLiteral("Robot 12 B/W"), 6, 93.0, 240, 2)
      << robotBw(QStringLiteral("R8BW"), QStringLiteral("Robot 8 B/W"), 2, 59.9, 240, 2);
    return m;
}

} // namespace

double Mode::durationS() const
{
    // Scottie's start sync before its first line, then the lines.
    return (scanLines() * lineMs + (firstSyncMs > syncMs ? syncMs : 0.0)) / 1000.0;
}

const QVector<Mode>& modes()
{
    static const QVector<Mode> all = buildModes();
    return all;
}

const Mode* modeByVis(int vis)
{
    for (const Mode& m : modes()) {
        if (m.vis == vis) {
            return &m;
        }
    }
    return nullptr;
}

const Mode* modeById(const QString& id)
{
    for (const Mode& m : modes()) {
        if (m.id.compare(id, Qt::CaseInsensitive) == 0) {
            return &m;
        }
    }
    return nullptr;
}

void rgbToYuv(int r, int g, int b, double& y, double& u, double& v)
{
    const double R = r / 255.0, G = g / 255.0, B = b / 255.0;
    y = 16.0 + 65.481 * R + 128.553 * G + 24.966 * B;
    u = 128.0 - 37.797 * R - 74.203 * G + 112.0 * B;
    v = 128.0 + 112.0 * R - 93.786 * G - 18.214 * B;
}

void yuvToRgb(double y, double u, double v, int& r, int& g, int& b)
{
    const double Y = 1.164383 * (y - 16.0);
    const double U = u - 128.0, V = v - 128.0;
    r = std::clamp(int(std::lround(Y + 1.596027 * V)), 0, 255);
    g = std::clamp(int(std::lround(Y - 0.391762 * U - 0.812968 * V)), 0, 255);
    b = std::clamp(int(std::lround(Y + 2.017232 * U)), 0, 255);
}

} // namespace AetherSDR::sstv
