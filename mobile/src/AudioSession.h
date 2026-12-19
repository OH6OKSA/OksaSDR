#pragma once

#include <QString>

#include <functional>

namespace AetherSDR::mobile {

// iOS: one play-and-record audio session for the whole app, set up before
// any audio starts. Receive audio keeps playing in the background (with the
// "audio" background mode), the microphone works without a category switch
// mid-stream, output goes to the speaker (or Bluetooth / headphones), and
// the session comes back after a call or Siri. A no-op elsewhere.
void configureAudioSession();

// Called (on the main thread) whenever the session becomes active again
// after an interruption or a launch in the background, so the audio that
// could not open meanwhile can be restarted.
void setAudioSessionReactivatedHandler(std::function<void()> handler);

// iOS (roadmap 290): called with true when an interruption begins (another
// app has the audio: a call, Siri, dictation) and with false when the session
// is ours again, so receive is not reopened in between. A no-op elsewhere.
void setAudioSessionHeldHandler(std::function<void(bool)> handler);

// iOS: the session is a playing-only one, taken when an interruption ended
// while the app was in the background (roadmap 215), until the app is in
// front again: no microphone can be opened on it. False elsewhere.
bool audioSessionPlaybackOnly();

// Where receive audio plays (Audio › Audio output), from the next moment it
// can: "Auto" a connected Bluetooth headset's hands-free link with its
// microphone, else the speaker; "Speaker" the device's own speaker and
// microphone even with Bluetooth connected; "Bluetooth" a Bluetooth device's
// media link (better sound than hands-free) with the device's microphone.
// iOS (AudioSession.mm) and Android (android/ScreenAwake.cpp, while a radio
// is connected); a no-op elsewhere.
void setAudioOutputMode(const QString& mode);

// Roadmap 444: where receive plays and what the microphone is now, read
// only: tab-separated receive kind (speaker, earpiece, bluetooth,
// bluetooth-music, wired, wired-mic, usb, usb-mic, other), receive name,
// microphone kind (builtin, bluetooth, wired, usb, other, none), microphone
// name, a headset connected but not used ("-" with no name), and the
// device's word (iPhone, iPad, Mac, phone, tablet). iOS (AudioSession.mm) and
// Android (android/ScreenAwake.cpp); empty elsewhere and when not known.
QString audioRouteFacts();

#ifdef Q_OS_ANDROID
// Android (android/ScreenAwake.cpp), Auto with a Bluetooth headset: its
// hands-free route taken again, as a connect takes it, after a transmission
// (roadmap 144); returns the route, or "" when no headset route is in use.
QString reassertHeadsetRoute();
// The headset's state for the log: Android's communication device, the
// hands-free link up or down, its media audio on or off, the audio mode.
QString headsetState();
// Whether Auto has a Bluetooth headset's hands-free route while connected.
bool headsetInUse();
// Whether that route is really had: Android's communication device is the
// headset and its hands-free link is up (roadmap 201).
bool headsetRouteOk();
// The headset's route let go, to be taken again (reassertHeadsetRoute) a
// moment later: down and up, as Audio output › Speaker and back to Auto
// does by hand, which brought receive back on the user's phone.
void dropHeadsetRoute();
// The route worked out anew from what is connected now (a headset switched
// off while it was the route).
void reapplyAudioRoute();
// Whether Android lists a Bluetooth headset as a call device now: tells a
// headset that is gone from one Android gave no route this time (roadmap
// 214).
bool headsetListed();
// Android's audio mode (AudioManager.MODE_*): 1 ringing, 2 a phone call,
// 4 call screening; during those the headset's route is the call's.
int androidAudioMode();
// The app's own call mode taken again for the headset's route, just before
// the microphone held for the link is closed: the link then stays up
// through the closing (roadmap 218).
void holdHeadsetMode();
// Whether a call to Android's audio service is still out (roadmap 221: each
// is made on a thread of its own and waited for only a moment; the service
// can take 15 s over one while a headset with a music link goes). While
// true, the questions above answer what they last knew and the requests
// are not made: the keeper skips its tick.
bool androidAudioBusy();
// fn on that thread, in the order asked; true when it finished within
// waitMs. When false it is still out there: nothing it writes may be read,
// so what it fills is shared with it (a shared_ptr), not a local.
bool runAndroidAudioCall(std::function<void()> fn, int waitMs);
// Whether Android's communication route is a Bluetooth headset now; false
// also when it cannot be asked at the moment.
bool headsetIsAndroidsRoute();
#endif

} // namespace AetherSDR::mobile
