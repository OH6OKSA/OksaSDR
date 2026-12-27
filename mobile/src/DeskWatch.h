#pragma once

#include <QJsonObject>

namespace AetherSDR::mobile {

// OksaSDR Alert with the app closed, on Windows and Linux (roadmap 563): the
// program itself without a window, started when the app closes and at the
// sign-in to the computer. It reads the same public sources as the app does
// (SpotWatch), judges by the same rules as the sender (alertd's AlertDesk)
// and shows the desktop's own notifications (DeskNotes). Nothing goes to the
// sender: a computer needs no push service.
//
// What it watches for is a file beside the settings, written by the app: the
// rules and what they need, as the sender would get them, and the cluster.
// The app and the watch never run at the same time.
bool deskWatchPossible();

// The app's part. `wishes` empty: turned off, the file and the start at the
// sign-in are removed.
void deskWatchKeep(const QJsonObject& wishes);
// At the app's start: a watch that runs ends, the app does it now.
void deskWatchEnd();
// At the app's end.
void deskWatchBegin();

// The watch itself, as the program's --alert-watch.
bool deskWatchAsked(int argc, char** argv);
int runDeskWatch(int argc, char** argv);

} // namespace AetherSDR::mobile
