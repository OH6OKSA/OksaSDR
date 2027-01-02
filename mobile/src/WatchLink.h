#pragma once
// The link to OksaSDR on the user's watch (roadmap 531): Bluetooth to a Wear
// OS watch (WatchLink.java), WatchConnectivity to an Apple Watch
// (WatchLink.mm). Lines of JSON both ways (WatchTalk.h).

#include <QByteArray>
#include <functional>

namespace AetherSDR::mobile {

bool watchLinkAvailable();   // Android and iPhone; not iPad, Mac, Linux, Windows
// Both callbacks on the engine's thread. 0 = waiting for the watch, 1 =
// Bluetooth is off, 2 = the permission is missing, 3 = no watch app installed.
int startWatchLink(std::function<void(const QByteArray&)> said, std::function<void(bool)> there);
void stopWatchLink();
void tellWatch(const QByteArray& line);

} // namespace AetherSDR::mobile
