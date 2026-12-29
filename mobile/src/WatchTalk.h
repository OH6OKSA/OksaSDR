#pragma once
// What the watch says and hears (roadmap 531), without the radio or the
// Bluetooth, so that a test can go through it.

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace AetherSDR::mobile {

struct WatchAsk {
    enum class What { Here, Tune, Band, Mode, Mute } what = What::Here;
    double hz = 0;
    QString word;
    bool on = false;
};

struct WatchState {
    bool connected = false, mute = false, tx = false;
    QString radio, mode, band, s;
    double hz = 0, dbm = -127;
    QStringList bands, modes;
};

// One message from the watch; none when it is not one of ours. Nothing in it
// can start a transmission: there is no word for that.
std::optional<WatchAsk> watchAsk(const QByteArray& json);
// The answer; the lists only in the first one and after they have changed.
QByteArray watchTell(const WatchState& state, bool withLists);

} // namespace AetherSDR::mobile
