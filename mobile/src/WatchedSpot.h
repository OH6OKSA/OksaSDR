#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace AetherSDR::mobile {

// A spot from a public source, before any radio has seen it.
struct WatchedSpot {
    QString call{};
    double mhz{0.0};
    QString mode;      // CW, SSB, FT8 ...; "" not known
    QString spotter;   // as given, a skimmer's "-#" too
    QString source;    // "Cluster", "RBN", "POTA", "WWFF"
    QString park;      // POTA and WWFF: the reference
    QString summit;    // SOTA: the reference, when the cluster spot names it
    bool old{false};   // was there already when the watch began
};

// A park program's own list of activations now, read whole. listed: how many
// of them could be read; < 0 when the answer was no list at all.
struct ParkList {
    int listed{-1};
    QList<QPair<QString, WatchedSpot>> spots;   // its id in the list, the spot
};
ParkList readParkList(const QString& program, const QByteArray& body, qint64 nowMs);

// The SOTA summit a cluster spot's comment names, "VK1/AC-040"; "" for none.
// SOTA's own spot service is for programs its team has approved, so the
// cluster is the only source.
QString summitInComment(const QString& comment);

// The park a cluster spot's comment names, "" for none: VKFF-1945 anywhere,
// AU-1234 only beside the word POTA (IC-7300 and TS-2000 look the same).
QString parkInComment(const QString& comment);

// A place as an alert says it: "WWFF VKFF-1945", "POTA AU-1234", "SOTA
// VK1/AC-040"; both when the station is on both, "" for none.
QString placeName(const QString& park, const QString& summit);

// "FT8" or "FT4" for a spot on their own frequencies, "" anywhere else: many
// a cluster spot there names no mode (10.136 passed for CW).
QString modeByDigitalFrequency(double mhz);

// The group a mode belongs to, "CW", "PHONE" or "DATA", as a log or a spot
// names it; "" for one not known. QsoLog::modeGroup() takes every other name
// for DATA, which is right for a dupe but would make a wrong new DXCC here.
QString knownModeGroup(const QString& mode);

} // namespace AetherSDR::mobile
