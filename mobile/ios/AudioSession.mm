#include "AudioSession.h"

#import <AVFAudio/AVFAudio.h>
#import <UIKit/UIKit.h>

#include <QLoggingCategory>
#include <QStringList>

Q_LOGGING_CATEGORY(lcAudioSession, "aether.mobile.audiosession")

namespace AetherSDR::mobile {

namespace {

// Whether the last activation took. A launch iOS makes in the background
// (TestFlight update, prewarm) cannot activate a session; it is retried
// when the app comes to the front.
bool g_active = false;
// A playing-only session since an interruption ended in the background
// (roadmap 215). iOS does not let a play-and-record session start there, so
// after a call, an alarm or another app's sound receive stayed silent until
// the app was opened, and with nothing playing iOS suspended the app and the
// radio dropped the connection. Playing alone may start in the background.
// The play-and-record session is taken back when the app is in front, before
// any microphone opens.
bool g_playbackOnly = false;
std::function<void()> g_reactivated;
// Roadmap 290: told when another app takes the audio and when it is ours
// again; while held, receive is not reopened (AudioEngine's watchdog took the
// audio back two seconds into the user's dictation, build 234).
std::function<void(bool)> g_held;
void notifyHeld(bool held)
{
    if (g_held) {
        g_held(held);
    }
}
QString g_outputMode = QStringLiteral("Auto");

// Auto: Bluetooth hands-free (with the headset's microphone) or media,
// else the speaker. Speaker: no Bluetooth route at all. Bluetooth: the media
// link only, so the device's microphone with better receive sound.
AVAudioSessionCategoryOptions categoryOptions()
{
    AVAudioSessionCategoryOptions options = AVAudioSessionCategoryOptionDefaultToSpeaker;
    if (g_outputMode == QLatin1String("Auto")) {
        options |= AVAudioSessionCategoryOptionAllowBluetooth | AVAudioSessionCategoryOptionAllowBluetoothA2DP;
    } else if (g_outputMode == QLatin1String("Bluetooth")) {
        options |= AVAudioSessionCategoryOptionAllowBluetoothA2DP;
    }
    return options;
}

void activate()
{
    AVAudioSession* session = [AVAudioSession sharedInstance];
    NSError* error = nil;
    if (![session setCategory:AVAudioSessionCategoryPlayAndRecord
                         mode:AVAudioSessionModeDefault
                      options:categoryOptions()
                        error:&error]) {
        qCWarning(lcAudioSession) << "setCategory failed:"
                                  << QString::fromNSString(error.localizedDescription);
    }
    // Ask for 48 kHz, the rate the TX voice chain works at: in play-and-record
    // with the built-in mic some iPhones otherwise run the input at a lower
    // rate than the format the app is handed (a tester's iPhone 17 sent 71 %
    // of real time, so speech came out broken).
    error = nil;
    [session setPreferredSampleRate:48000.0 error:&error];
    error = nil;
    if (![session setActive:YES error:&error]) {
        g_active = false;
        const bool background = UIApplication.sharedApplication.applicationState != UIApplicationStateActive;
        if (background) {
            qCInfo(lcAudioSession) << "setActive deferred (app not in front yet):"
                                   << QString::fromNSString(error.localizedDescription)
                                   << "code" << static_cast<qlonglong>(error.code);
        } else {
            qCWarning(lcAudioSession) << "setActive failed:"
                                      << QString::fromNSString(error.localizedDescription)
                                      << "code" << static_cast<qlonglong>(error.code);
        }
    } else {
        g_active = true;
        g_playbackOnly = false;
        notifyHeld(false);
        qCInfo(lcAudioSession) << "play-and-record session active, route"
                               << QString::fromNSString(session.currentRoute.outputs.firstObject.portType)
                               << "rate" << session.sampleRate << "Hz, input channels"
                               << static_cast<int>(session.inputNumberOfChannels) << ", IO buffer"
                               << qRound(session.IOBufferDuration * 1000.0) << "ms";
    }
}

// A playing-only session for the background (roadmap 215): no microphone, so
// iOS lets it start there. It plays where iOS routes media (a Bluetooth
// device's media link, else the speaker): the options of the play-and-record
// session do not exist for it. Mixable (roadmap 283): on the user's iPad a
// session that does not mix was refused in the background ('!int', '!pla')
// after another app's sound ended, and a mixable one may start there
// without taking anything from anyone. True if it took.
bool activatePlaybackOnly()
{
    AVAudioSession* session = [AVAudioSession sharedInstance];
    NSError* error = nil;
    if (![session setCategory:AVAudioSessionCategoryPlayback
                         mode:AVAudioSessionModeDefault
                      options:AVAudioSessionCategoryOptionMixWithOthers
                        error:&error]) {
        qCWarning(lcAudioSession) << "playing-only session: setCategory failed:"
                                  << QString::fromNSString(error.localizedDescription)
                                  << "code" << static_cast<qlonglong>(error.code);
        return false;
    }
    error = nil;
    if (![session setActive:YES error:&error]) {
        qCInfo(lcAudioSession) << "playing-only session not taken either:"
                               << QString::fromNSString(error.localizedDescription)
                               << "code" << static_cast<qlonglong>(error.code);
        return false;
    }
    g_active = true;
    g_playbackOnly = true;
    qCInfo(lcAudioSession) << "playing-only session (mixable) active in the background (play-and-record again when the app is in front), route"
                           << QString::fromNSString(session.currentRoute.outputs.firstObject.portType);
    return true;
}

// Roadmap 283: the other app may still hold the audio hardware a moment
// after iOS says its interruption is over (on the user's iPad both sessions
// were refused 35 ms after the end), so the playing-only session is tried a
// few more times, at 0.5, 1, 2 and 4 s, inside a background task that keeps
// the app running meanwhile. Each try first checks that the app is still in
// the background (in front, DidBecomeActive takes play-and-record) and that
// no other app has started a sound, which is never taken away.
UIBackgroundTaskIdentifier g_resumeTask = UIBackgroundTaskInvalid;

void endResumeTask()
{
    if (g_resumeTask != UIBackgroundTaskInvalid) {
        [UIApplication.sharedApplication endBackgroundTask:g_resumeTask];
        g_resumeTask = UIBackgroundTaskInvalid;
    }
}

void retryResumeInBackground(int attempt)
{
    static const double kDelays[] = {0.5, 1.0, 2.0, 4.0};
    if (attempt >= 4) {
        qCWarning(lcAudioSession) << "receive not resumed in the background after 4 tries: the app is opened again from its icon";
        endResumeTask();
        return;
    }
    if (g_resumeTask == UIBackgroundTaskInvalid) {
        g_resumeTask = [UIApplication.sharedApplication beginBackgroundTaskWithName:@"OksaSDR receive resume"
                                                                  expirationHandler:^{ endResumeTask(); }];
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(kDelays[attempt] * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
        if (g_active || UIApplication.sharedApplication.applicationState != UIApplicationStateBackground) {
            endResumeTask();
            return;
        }
        if ([[AVAudioSession sharedInstance] isOtherAudioPlaying]) {
            qCInfo(lcAudioSession) << "resume try" << attempt + 1 << ": another app's sound plays, left to it";
            endResumeTask();
            return;
        }
        if (activatePlaybackOnly()) {
            qCInfo(lcAudioSession) << "receive resumed in the background on try" << attempt + 1;
            if (g_reactivated) {
                notifyHeld(false);
                g_reactivated();
            }
            endResumeTask();
            return;
        }
        retryResumeInBackground(attempt + 1);
    });
}

} // namespace

void setAudioOutputMode(const QString& mode)
{
    if (mode == g_outputMode) {
        return;
    }
    g_outputMode = mode;
    // A session already running takes the new options now (the route is
    // rebuilt once, on the operator's choice); a playing-only one in the
    // background takes them when the app is in front again.
    if (g_active && !g_playbackOnly) {
        activate();
    }
    qCInfo(lcAudioSession).noquote() << "audio output" << mode << "route"
        << QString::fromNSString([AVAudioSession sharedInstance].currentRoute.outputs.firstObject.portType);
}

namespace {
// Roadmap 444: a port's kind for the Audio output line.
QString routePortKind(NSString* type)
{
    if ([type isEqualToString:AVAudioSessionPortBuiltInSpeaker]) {
        return QStringLiteral("speaker");
    }
    if ([type isEqualToString:AVAudioSessionPortBuiltInReceiver]) {
        return QStringLiteral("earpiece");
    }
    if ([type isEqualToString:AVAudioSessionPortBuiltInMic]) {
        return QStringLiteral("builtin");
    }
    if ([type isEqualToString:AVAudioSessionPortBluetoothHFP] || [type isEqualToString:AVAudioSessionPortBluetoothLE]) {
        return QStringLiteral("bluetooth");
    }
    if ([type isEqualToString:AVAudioSessionPortBluetoothA2DP]) {
        return QStringLiteral("bluetooth-music");
    }
    if ([type isEqualToString:AVAudioSessionPortHeadphones] || [type isEqualToString:AVAudioSessionPortHeadsetMic]) {
        return QStringLiteral("wired");
    }
    if ([type isEqualToString:AVAudioSessionPortUSBAudio]) {
        return QStringLiteral("usb");
    }
    return QStringLiteral("other");
}
} // namespace

// Roadmap 444: the session's route now (read only), and a Bluetooth headset
// iOS offers as an input that the route does not use (Speaker).
QString audioRouteFacts()
{
    AVAudioSession* session = [AVAudioSession sharedInstance];
    AVAudioSessionRouteDescription* route = session.currentRoute;
    AVAudioSessionPortDescription* outPort = route.outputs.firstObject;
    AVAudioSessionPortDescription* inPort = route.inputs.firstObject;
    QString outKind = outPort ? routePortKind(outPort.portType) : QStringLiteral("other");
    // A wired headset's microphone makes the headphones a headset.
    if (outKind == QLatin1String("wired") && inPort && [inPort.portType isEqualToString:AVAudioSessionPortHeadsetMic]) {
        outKind = QStringLiteral("wired-mic");
    }
    QString unused;
    if (outPort && ![outPort.portType isEqualToString:AVAudioSessionPortBluetoothHFP]
        && ![outPort.portType isEqualToString:AVAudioSessionPortBluetoothA2DP]) {
        for (AVAudioSessionPortDescription* p in session.availableInputs) {
            if ([p.portType isEqualToString:AVAudioSessionPortBluetoothHFP]) {
                unused = p.portName.length > 0 ? QString::fromNSString(p.portName) : QStringLiteral("-");
            }
        }
    }
    QString device = QStringLiteral("iPhone");
    if (NSProcessInfo.processInfo.isiOSAppOnMac) {
        device = QStringLiteral("Mac");
    } else if (UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad) {
        device = QStringLiteral("iPad");
    }
    const QStringList facts{outKind, outPort ? QString::fromNSString(outPort.portName) : QString(),
                            inPort ? routePortKind(inPort.portType) : QStringLiteral("none"),
                            inPort ? QString::fromNSString(inPort.portName) : QString(), unused, device};
    return facts.join(QLatin1Char('\t'));
}

void setAudioSessionReactivatedHandler(std::function<void()> handler)
{
    g_reactivated = std::move(handler);
}

void setAudioSessionHeldHandler(std::function<void(bool)> handler)
{
    g_held = std::move(handler);
}

bool audioSessionPlaybackOnly()
{
    return g_playbackOnly;
}

void configureAudioSession()
{
    // Already active as play-and-record: leave it. Re-activating on every PTT
    // press took ~0.6 s before the microphone opened and could be heard as a
    // whoosh while the route was rebuilt.
    AVAudioSession* session = [AVAudioSession sharedInstance];
    // A playing-only session in the background (roadmap 215) is left as it
    // is: asked for there, play-and-record would be refused and receive lost
    // again. In front it gives way, and receive is opened again on the new
    // session.
    const bool wasPlaybackOnly = g_playbackOnly;
    const bool keepPlaybackOnly = g_playbackOnly && g_active
        && UIApplication.sharedApplication.applicationState == UIApplicationStateBackground;
    if (!keepPlaybackOnly
        && (!g_active || ![session.category isEqualToString:AVAudioSessionCategoryPlayAndRecord])) {
        activate();
        if (wasPlaybackOnly && g_active && !g_playbackOnly && g_reactivated) {
            notifyHeld(false);
            g_reactivated();
        }
    }
    static bool observing = false;
    if (observing) {
        return;
    }
    observing = true;
    // After a call, alarm or Siri the system ends the interruption; take the
    // session back so receive audio resumes.
    [[NSNotificationCenter defaultCenter]
        addObserverForName:AVAudioSessionInterruptionNotification
                    object:nil
                     queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification* note) {
                    const auto type = static_cast<AVAudioSessionInterruptionType>(
                        [note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue]);
                    const bool front = UIApplication.sharedApplication.applicationState == UIApplicationStateActive;
                    if (type == AVAudioSessionInterruptionTypeBegan) {
                        // Roadmap 290: why, as iOS says it (0 another app or
                        // a call, 2 the built-in microphone muted, 4 the
                        // route gone), for a log that tells them apart.
                        const NSInteger reason = [note.userInfo[AVAudioSessionInterruptionReasonKey] integerValue];
                        qCInfo(lcAudioSession) << "interruption began, reason" << static_cast<qlonglong>(reason)
                                               << (front ? "(app in front)" : "(app in the background)");
                        g_active = false;
                        notifyHeld(true);
                    } else if (type == AVAudioSessionInterruptionTypeEnded) {
                        const NSUInteger options =
                            [note.userInfo[AVAudioSessionInterruptionOptionKey] unsignedIntegerValue];
                        const bool resume = (options & AVAudioSessionInterruptionOptionShouldResume) != 0;
                        qCInfo(lcAudioSession) << "interruption ended: iOS says resume" << resume
                                               << (front ? "(app in front)" : "(app in the background)");
                        // Roadmap 290 (the user's iPad, build 233): the end of
                        // another app's turn is not always the end of its
                        // recording. Without iOS's word to resume, taking
                        // play-and-record back at once put the radio's sound
                        // in the middle of the user's dictation. So in the
                        // background the session comes back only when iOS
                        // says resume; otherwise receive waits for the app to
                        // be opened (DidBecomeActive below takes it then).
                        if (!resume && !front) {
                            qCInfo(lcAudioSession) << "left silent: iOS did not say resume (another app may still be recording); back when the app is opened";
                            return;
                        }
                        activate();
                        // In the background that is refused (roadmap 215):
                        // playing alone is taken instead, when iOS says to
                        // resume or nothing else is playing, so that receive
                        // is heard again and the app stays running. Only
                        // here, where iOS has said the other sound is over:
                        // a retry on a timer would take another app's sound
                        // away.
                        if (!g_active
                            && UIApplication.sharedApplication.applicationState == UIApplicationStateBackground) {
                            const bool other = [[AVAudioSession sharedInstance] isOtherAudioPlaying] == YES;
                            qCInfo(lcAudioSession) << "interruption ended in the background: iOS says resume"
                                                   << resume << ", other audio playing" << other;
                            if (resume || !other) {
                                // Not yet taken (roadmap 283): a few more
                                // tries while nothing else plays.
                                if (!activatePlaybackOnly()) {
                                    retryResumeInBackground(0);
                                }
                            }
                        }
                        if (g_active && g_reactivated) {
                            notifyHeld(false);
                            g_reactivated();
                        }
                    }
                }];
    // A session that could not start at launch: take it once the app is
    // in front.
    [[NSNotificationCenter defaultCenter]
        addObserverForName:UIApplicationDidBecomeActiveNotification
                    object:nil
                     queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification*) {
                    // Also a playing-only session of the background (roadmap
                    // 215): play-and-record back before a microphone opens.
                    if (!g_active || g_playbackOnly) {
                        qCInfo(lcAudioSession) << (g_playbackOnly
                                                       ? "app in front: play-and-record in place of the playing-only session"
                                                       : "app in front: activating the session");
                        activate();
                        if (g_active && g_reactivated) {
                            notifyHeld(false);
                            g_reactivated();
                        }
                    }
                }];
}

} // namespace AetherSDR::mobile
