#pragma once
// What the watch says and hears (roadmap 531), without the radio or the
// Bluetooth, so that a test can go through it. One JSON object a message:
//
// watch to phone
//   {"here":true}                       every 2 s while its app is in view
//   {"hz":14250000} {"band":"20m"} {"mode":"USB"} {"mute":true}
//   {"ptt":true,"over":7,"seen":812}    PTT is held: every 200 ms (WatchPtt.h)
//   {"ptt":false,"over":7}              let go: until the phone's "over" is another
//   {"voice":"…","over":7}              the watch's microphone (WatchVoice.h), base64
// phone to watch, 4 times a second while the watch's app is in view, 5 while its PTT is held
//   {"connected":true,"radio":"Home","hz":…,"mode":"USB","band":"20m","s":"S7",
//    "dbm":-85,"mute":false,"tx":false,"n":812, "bands":[…],"modes":[…]}
//   and while PTT on the watch is on in Setup: "over":7, "mine":true (this watch
//   holds the transmitter), "mic":"watch" / "phone" / "radio", "txhz":… when TX
//   is on another slice than the one shown, on the air "w":48 and "swr":1.2,
//   and "why":"…" when a transmission was refused or cut short
//   "tx" is the radio's own word, never the button's.

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace AetherSDR::mobile {

struct WatchAsk {
    enum class What { Here, Tune, Band, Mode, Mute, Ptt, Voice } what = What::Here;
    double hz = 0;
    QString word;
    bool on = false;
    qint64 over = 0, seen = 0;
    QByteArray voice;
};

struct WatchState {
    bool connected = false, mute = false, tx = false, ptt = false, mine = false;
    QString radio, mode, band, s, mic, why;
    double hz = 0, dbm = -127, watts = 0, swr = 0, txHz = 0;
    qint64 n = 0, over = 0;
    QStringList bands, modes;
};

// One message from the watch; none when it is not one of ours. PTT without its
// numbers is not one: only WatchPtt says whether it keys.
std::optional<WatchAsk> watchAsk(const QByteArray& json);
// The answer; the lists only in the first one and after they have changed.
QByteArray watchTell(const WatchState& state, bool withLists);

} // namespace AetherSDR::mobile
