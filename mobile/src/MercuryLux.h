#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <algorithm>

#include <optional>

namespace AetherSDR::mobile {

// Roadmap 480 (Dan Weite; N0VT's capture, upstream #5003): KM3KM Mercury LUX
// over its USB serial port (115200 8N1, ASCII). Nothing published by KM3KM:
// what this knows comes from Rick N0VT's capture of KM3KM's own Mercury LUX
// PC with his amplifier (2026-12-20), kept in the roadmap. Experimental.
//
// The PC writes "11\n" at start (the amplifier answers with its status),
// "99\n" before it lets go, "22" Operate, "21" Standby, "3N" antenna N (no
// terminator). The amplifier writes lines ending CR LF, only on a change:
//   eight fields  temp C, volts x 10, band segment, antenna, 0, TX, ?, standby
//   three fields  in transmit: forward, reflected, current, raw
// The raw meters against the PC's own display in the capture: forward and
// reflected are voltages (watts = raw^2 / 337: 450 -> 601 W, the PC's 601),
// SWR from their ratio (34 / 447 -> 1.16; the PC 1.12), current 0.132 A a
// step (204 -> 26.9 A, the PC's 26.9).
namespace Lux {

constexpr int kBaud = 115200;
const QByteArray kStart = "11\n";
const QByteArray kStop = "99\n";
const QByteArray kOperate = "22";
const QByteArray kStandby = "21";
inline QByteArray antenna(int n) { return QByteArray("3") + QByteArray::number(n); }

struct Status {
    int tempC{0};
    double volts{0.0};
    int band{0};
    int antenna{0};
    bool tx{false};
    bool standby{true};
    int field5{0};
    int field7{0};
};
struct Meters {
    double fwdW{0.0};
    double reflW{0.0};
    double swr{1.0};
    double amps{0.0};
};

// One line (CR LF taken off): a status, meters, or neither.
inline bool parseStatus(const QByteArray& line, Status* s)
{
    const QList<QByteArray> f = line.trimmed().split(',');
    if (f.size() != 8) return false;
    bool ok = true;
    int v[8];
    for (int i = 0; i < 8 && ok; ++i) v[i] = f.at(i).trimmed().toInt(&ok);
    if (!ok) return false;
    s->tempC = v[0];
    s->volts = v[1] / 10.0;
    s->band = v[2];
    s->antenna = v[3];
    s->field5 = v[4];
    s->tx = v[5] != 0;
    s->field7 = v[6];
    s->standby = v[7] != 0;
    return true;
}
inline bool parseMeters(const QByteArray& line, Meters* m)
{
    const QList<QByteArray> f = line.trimmed().split(',');
    if (f.size() != 3) return false;
    bool a = false, b = false, c = false;
    const double fr = f.at(0).trimmed().toDouble(&a);
    const double rr = f.at(1).trimmed().toDouble(&b);
    const double cr = f.at(2).trimmed().toDouble(&c);
    if (!a || !b || !c) return false;
    m->fwdW = fr * fr / 337.0;
    m->reflW = rr * rr / 337.0;
    const double g = fr > 0.0 ? std::min(0.99, rr / fr) : 0.0;
    m->swr = fr > 0.0 ? (1.0 + g) / (1.0 - g) : 1.0;
    m->amps = cr * (26.9 / 204.0);
    return true;
}
// The band segment as the front panel names it (only these two were seen).
inline QString bandName(int segment)
{
    switch (segment) {
    case 4: return QStringLiteral("30-20 m");
    case 7: return QStringLiteral("6 m");
    default: return QStringLiteral("segment %1").arg(segment);
    }
}

} // namespace Lux
} // namespace AetherSDR::mobile
