#pragma once
// What the watch says and hears (roadmap 531), without the radio or the
// Bluetooth, so that a test can go through it. One JSON object a message:
//
// watch to phone
//   {"here":true}                       every 2 s while its app is in view
//              ,"ear":57               and every 300 ms while its speaker plays: the newest piece that came (1 = none yet)
//   {"hz":14250000} {"band":"20m"} {"mode":"USB"} {"mute":true}
//   {"ptt":true,"over":7,"seen":812}    PTT is held: every 200 ms and at each new state (WatchPtt.h)
//                         ,"tap":810    or tapped on, when "n" was this
//   {"ptt":false,"over":7}              let go or tapped off: until the phone's "over" is another
//   {"voice":"…","over":7}              the watch's microphone (WatchVoice.h), base64
//                         ,"seen":812   and PTT is still held
// phone to watch, 4 times a second while the watch's app is in view, 5 while its PTT is on
//   {"connected":true,"radio":"Home","hz":…,"mode":"USB","band":"20m","s":"S7",
//    "dbm":-85,"mute":false,"tx":false,"n":812, "bands":[…],"modes":[…]}
//   and while PTT on the watch is on in Setup: "over":7, "mine":true (this watch
//   holds the transmitter), "tap":true when Setup says Tap on / off, "left":28
//   the last half minute's seconds before the time limit, "mic":"watch" / "phone"
//   / "radio", "txhz":… when TX is on another slice than the one shown, on the air
//   "w":48 and "swr":1.2, and "why":"…" when a transmission was refused or cut short
//   "late":700 on the air: the watch's newest word is this old (ms); its voice then waits
//   "ear":true when Setup says Listen on: Watch; the watch then gets ready to play, and
//   {"k":57,"sound":"…"}               the receive sound (WatchSound.h), base64, a tenth of a second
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
    qint64 over = 0, seen = 0, tap = 0, ear = 0;
    QByteArray voice;
};

struct WatchState {
    bool connected = false, mute = false, tx = false, ptt = false, tap = false, mine = false, ear = false;
    QString radio, mode, band, s, mic, why;
    double hz = 0, dbm = -127, watts = 0, swr = 0, txHz = 0;
    qint64 n = 0, over = 0;
    int left = -1;      // seconds, or -1
    int late = 0;       // ms; told when it matters
    QStringList bands, modes;
};

// One message from the watch; none when it is not one of ours. PTT without its
// numbers is not one: only WatchPtt says whether it keys.
std::optional<WatchAsk> watchAsk(const QByteArray& json);
// The answer; the lists only in the first one and after they have changed.
QByteArray watchSoundTell(qint64 k, const QByteArray& piece);
QByteArray watchTell(const WatchState& state, bool withLists);

} // namespace AetherSDR::mobile
