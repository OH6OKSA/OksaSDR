#pragma once

#include <QString>
#include <QUrl>

#include <functional>

namespace AetherSDR::mobile {

// A spot alert outside the app's own window (roadmaps 132 and 563): the
// notification the app itself posts while it runs in the background, and the
// one the sender of OksaSDR Alert (mobile/alertd) brings through Apple's or
// Google's push service when the app is closed. iPhone, iPad and Mac:
// ios/PushNotes.mm. Android: AlertReceiver.java. Windows and Linux: the
// app's own notifications only (DeskNotes); with the app closed the computer
// watches by itself (DeskWatch).
//
// `link` is a link that tunes (roadmap 559), empty for a test: a tap on the
// notification opens the app with it, and nothing in it can transmit.
struct PushHandlers {
    // The push service's address of this app on this device ("apple" or
    // "google"), or an empty token with why there is none.
    std::function<void(const QString& platform, const QString& token, const QString& why)> address;
    // A push while the app is in front: the system shows nothing, the app
    // does (raiseAlert), as the operator has chosen.
    std::function<void(const QString& title, const QString& body, const QUrl& link)> arrived;
    std::function<void(const QUrl& link)> tapped;
};
// Once, on the app's own thread; every handler is called there. What was
// tapped before this (the tap that started the app) comes right after it.
void setPushHandlers(PushHandlers handlers);

// The system's permission for notifications, asked once by the system.
void requestNotifications();
// Whether this device shows OksaSDR's notifications now, told on the app's
// own thread: an alert that would show nowhere goes on the display instead.
void notificationsAllowed(std::function<void(bool)> then);
// The answer comes to `address`.
void askPushAddress();
// front: the operator wants the alert as a notification while the app itself
// is in front (Setup › Alert › While the app is open): shown over the app, and
// without a sound of its own, as the app plays the alert's.
void postNotification(const QString& title, const QString& body, const QUrl& link, bool front = false);

} // namespace AetherSDR::mobile
