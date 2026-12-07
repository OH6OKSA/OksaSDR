#pragma once

#include <QString>
#include <QVector>

namespace AetherSDR::sstv {

// Slow-scan TV modes (roadmap 327): one picture sent as FM audio, 1500 Hz
// black to 2300 Hz white, 1200 Hz sync pulses, the mode named by a VIS
// code before the picture. Timings from JL Barber N7CXI, "Proposal for SSTV
// Mode Specifications" (Dayton 2000), as slowrx's modespec.c (ISC) and
// Robot36 v2's mode classes (0BSD, Ahmet Inan) carry them; checked against
// both on 2026-12-07.

enum class Color {
    GBR,       // Martin, Scottie: green, blue, red scans
    RGB,       // Wraase SC-2, Pasokon: red, green, blue
    Robot36,   // Y and one chroma a line, V on even lines, U on odd
    Robot72,   // Y, V and U every line
    PD,        // two lines a sync: Y even, V, U, Y odd
    BW,        // Robot black and white: Y only
};

// One part of a scan line as sent: a tone of its own (sync, porch,
// separator) or a channel's pixels. Begin times are from the END of the
// line's sync pulse (where a decoder finds it: the rise from 1200 Hz), so
// Scottie's green and blue, sent before its sync, begin before 0.
struct Segment {
    enum Kind { Tone, Pixels } kind = Tone;
    double beginMs = 0.0;
    double lengthMs = 0.0;
    double hz = 0.0;     // Tone
    int channel = 0;     // Pixels: 0..3 in the order of Color (G B R, R G B, Y V U, Y0 V U Y1)
};

struct Mode {
    QString id;          // short, for file names: "M1", "S1", "PD120"
    QString name;        // "Martin M1"
    int vis = 0;         // 7-bit VIS code
    int width = 320;
    int height = 256;    // picture lines
    int linesPerSync = 1;   // PD and Robot 36's chroma pairs: 2 picture lines a sync (PD); Robot 36 pairs by line
    int repeat = 1;      // Martin M3 / M4, Robot 12 / 8 B/W: each scan line drawn this many times
    Color color = Color::GBR;
    double syncMs = 0.0;
    double lineMs = 0.0;     // sync to sync
    // Scottie sends one extra sync before its first line (its line sync is
    // in the middle): the first line's sync ends this long after the VIS.
    double firstSyncMs = 0.0;
    QVector<Segment> segments;   // one scan line, from its sync's end
    int scanLines() const { return height / (linesPerSync * repeat); }
    double durationS() const;    // the picture without the VIS header
};

// Every mode, in the order the app lists them.
const QVector<Mode>& modes();
const Mode* modeByVis(int vis);
const Mode* modeById(const QString& id);

// The VIS header: 300 ms 1900 Hz, 10 ms 1200 Hz, 300 ms 1900 Hz, a 30 ms
// start bit at 1200 Hz, seven data bits (least first, 1100 Hz a one,
// 1300 Hz a zero), an even parity bit and a 30 ms stop bit at 1200 Hz.
constexpr double kLeaderMs = 300.0;
constexpr double kBreakMs = 10.0;
constexpr double kVisBitMs = 30.0;
constexpr double kLeaderHz = 1900.0;
constexpr double kSyncHz = 1200.0;
constexpr double kBlackHz = 1500.0;
constexpr double kWhiteHz = 2300.0;
constexpr double kVisOneHz = 1100.0;
constexpr double kVisZeroHz = 1300.0;
constexpr double kHeaderMs = 2 * kLeaderMs + kBreakMs + 10 * kVisBitMs;   // 910 ms

// BT.601 studio-swing YUV (Y 16..235, U V 16..240), as the decoders that
// SSTV pictures are made for read it.
void rgbToYuv(int r, int g, int b, double& y, double& u, double& v);   // 0..255 out
void yuvToRgb(double y, double u, double v, int& r, int& g, int& b);   // 0..255 in

} // namespace AetherSDR::sstv
