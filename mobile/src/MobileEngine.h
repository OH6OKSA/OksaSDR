#pragma once

#include "LotwUsers.h"
#include "MercuryLux.h"

#include "models/BandPlanManager.h"
#include <QJsonArray>
#include <QJsonObject>
#include "QsoLog.h"
#include "RadioListModel.h"
#include "SpotRules.h"
#include "SpotWatch.h"
#include "TxDeadman.h"
#include "WatchPtt.h"
#include "WatchSound.h"

#include "core/RfkitProtocol.h"
#include "core/TxCoordinator.h"
#include "core/UlanziChordDecoder.h"
#include "core/backends/flex/SmartLinkClient.h"
#include "core/backends/flex/WanConnection.h"
#include "core/backends/RadioCapabilities.h"
#include "models/RadioSession.h"
#include "models/TxController.h"

#include <QHash>
#include <QHostAddress>

#include <functional>
#include <optional>
#include <QSet>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QStringList>
#include <QElapsedTimer>
#include <atomic>
#include <chrono>
#include <QTimer>

#include <algorithm>
#include <utility>
#include <QColor>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include <map>
#include <memory>

class QJSEngine;
class QQmlEngine;
class QThread;
class QSoundEffect;
class QFile;
class Ft8Engine;

namespace AetherSDR {
class PcmFrame;
class AudioEngine;
class RfkitConnection;
class Kpa1500Connection;
class Kpa500Connection;
class Kat500Model;
class AntennaGeniusModel;
class DxClusterClient;
class FreeDvClient;
class CwRxModel;
class RttyDecoder;
class PskDecoder;
class OliviaDecoder;
class RsidDetector;
class SstvDecoder;
class CwxLocalKeyer;
class IambicKeyer;
class DecoderAudioModel;
class TuningIndicatorModel;
class RADEEngine;
class PanadapterModel;
class RadioDiscoverySource;
class SliceModel;
class AgcTCalibrator;
class AdaptiveFilterEngine;
class MidiControlManager;
struct MidiBinding;
class CtyDatParser;
struct DxccEntity;
struct CallsignInfo;
struct PcmFrame;
struct RadioInfo;
struct SpectrumDecodeScale;
struct SpotData;
}

class QKeyEvent;

namespace AetherSDR::mobile {

class AlertPush;
class BlePttButton;
class NtpClock;
class Kpa1500Reader;
class Rotator;
class MiniMqtt;

class QsoLog;

// The spectrum trace's colours (roadmap 163), the first the default.
inline constexpr std::pair<const char*, const char*> kTraceColors[] = {
    {"Blue", "#3fb6ff"}, {"Cyan", "#3ce6e0"}, {"Green", "#5ee06a"}, {"Yellow", "#ffd84a"},
    {"Orange", "#ff9f40"}, {"White", "#e8edf2"}, {"Magenta", "#e46bff"},
};

// Composition root of the touch client: owns the radio session, discovery and
// the audio engine, and exposes the active slice to QML. Lives on the main
// thread, like RadioModel and its sub-models.
class MobileEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(AetherSDR::mobile::RadioListModel* radios READ radios CONSTANT)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY connectionStateChanged)
    // False while the app is in the background, where nobody sees it (roadmap 541).
    Q_PROPERTY(bool displayActive READ displayActive NOTIFY displayActiveChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    // Roadmap 559: what a link opened before the connection asks for
    // ("14.044 MHz CW"), tuned after the connect; empty when nothing waits.
    Q_PROPERTY(QString linkWaitingText READ linkWaitingText NOTIFY linkWaitingChanged)
    // Why the last session with the radio ended, when it was not the
    // operator's Disconnect (roadmap 138); empty after a connect.
    Q_PROPERTY(QString disconnectCause READ disconnectCause NOTIFY disconnectCauseChanged)
    // Band plan strip at the bottom of the spectrum, as the desktop's:
    // which plan ("" = off) and the plans bundled with the app.
    Q_PROPERTY(QString bandPlan READ bandPlan WRITE setBandPlan NOTIFY bandPlanChanged)
    // Button colours (remembered): "lit" (dark, blue when on; the default
    // from build 78), "classic" (light, dark when on, as before) or "light"
    // (dark, light when on).
    Q_PROPERTY(QString buttonStyle READ buttonStyle WRITE setButtonStyle NOTIFY buttonStyleChanged)
    // The page's colours (roadmap 118, 125): "dark" (the default, Classic as
    // it has always been), "light" or "auto" (the device's appearance); the
    // display stays dark in all.
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    // The page light now (Light, or Auto with the device light).
    Q_PROPERTY(bool lightTheme READ lightTheme NOTIFY themeChanged)
    // The look (roadmap 566, 574): Simple (off, the default, the app as it
    // has been) or Real, the controls drawn as a radio's panel.
    Q_PROPERTY(bool realLook READ realLook WRITE setRealLook NOTIFY realLookChanged)
    // The render tool's stand-in for the on-screen keyboard (roadmap 142's
    // Done key shows while one is up; a desktop has none).
    Q_PROPERTY(bool testKeyboard READ testKeyboard NOTIFY testKeyboardChanged)
    // Its height in the window's pixels (0: none drawn), as a phone's
    // keyboard covering the lower part of the window.
    Q_PROPERTY(int testKeyboardHeight READ testKeyboardHeight NOTIFY testKeyboardChanged)
    // The render tool's stand-in for a device's status and navigation bars:
    // the window's safe area at the top and the bottom, in the window's
    // pixels (0: none). A desktop window has none, and Qt lays the page
    // inside them (ApplicationWindow pads its content by the safe area),
    // which no render showed: a drawer's sums counted the bars as a
    // keyboard on every phone and no picture said so (roadmap 169).
    Q_PROPERTY(int testSafeTop READ testSafeTop NOTIFY testSafeAreaChanged)
    Q_PROPERTY(int testSafeBottom READ testSafeBottom NOTIFY testSafeAreaChanged)
    Q_PROPERTY(int testSafeLeft READ testSafeLeft NOTIFY testSafeAreaChanged)
    Q_PROPERTY(int testSafeRight READ testSafeRight NOTIFY testSafeAreaChanged)
    // The developer link's press marks (a plan's "pressmarks on"): each
    // press is written to the log with what is under it and marked on the
    // screen (Main.qml), so a tester sees where the app takes a press
    // against where the finger is.
    Q_PROPERTY(bool pressMarks READ pressMarks NOTIFY pressMarksChanged)
    Q_PROPERTY(QPointF pressMark READ pressMark NOTIFY pressMarked)
    // Text size: "system" follows the system's text size (iOS Dynamic Type,
    // Android's font scale), or "100" / "115" / "130" percent. textScale is
    // the factor every text size in the theme is multiplied by, held to
    // 0.88-1.35 so the layouts still fit (the largest accessibility sizes
    // stop at 135 %).
    Q_PROPERTY(QString textSize READ textSize WRITE setTextSize NOTIFY textScaleChanged)
    Q_PROPERTY(double textScale READ textScale NOTIFY textScaleChanged)
    Q_PROPERTY(double systemTextScale READ systemTextScaleValue NOTIFY textScaleChanged)
    // PTT as a switch (tap on, tap off) instead of hold-to-talk; remembered.
    Q_PROPERTY(bool pttToggle READ pttToggle WRITE setPttToggle NOTIFY pttToggleChanged)
    // A latched transmission stops by itself after pttLimitS seconds: the
    // radio's own Transmit timeout when that is set (pttLimitFromRadio), else
    // three minutes (roadmap 601).
    Q_PROPERTY(int pttLimitS READ pttLimitS NOTIFY pttLimitChanged)
    Q_PROPERTY(bool pttLimitFromRadio READ pttLimitFromRadio NOTIFY pttLimitChanged)
    // A learned PTT key (roadmap 121): any key a button sends, or a key
    // combination (modifiers with a key, or modifiers alone), held = PTT;
    // 0 = none (Space stays PTT either way). Learning takes the next key or
    // combination.
    Q_PROPERTY(int pttKey READ pttKey NOTIFY pttKeyChanged)
    Q_PROPERTY(QString pttKeyName READ pttKeyName NOTIFY pttKeyChanged)
    Q_PROPERTY(bool pttKeyLearning READ pttKeyLearning NOTIFY pttKeyChanged)
    // A Bluetooth push-to-talk button that is not a keyboard (roadmap 567).
    Q_PROPERTY(bool pttButtonAvailable READ pttButtonAvailable CONSTANT)
    Q_PROPERTY(QVariantMap pttButton READ pttButton NOTIFY pttButtonChanged)
    // Space as PTT on a hardware keyboard (roadmap 209): on unless switched
    // off in Setup › Transmit, for a screen reader that presses with Space.
    Q_PROPERTY(bool spaceIsPtt READ spaceIsPtt WRITE setSpaceIsPtt NOTIFY spaceIsPttChanged)
    // Setup › Transmit › T and A transmit (roadmap 227): the keyboard's letter keys that key the radio.
    Q_PROPERTY(bool letterKeysTx READ letterKeysTx WRITE setLetterKeysTx NOTIFY letterKeysTxChanged)
    // Roadmap 203: the main window asks for the whole screen where the
    // system lays every app under its bars anyway (Main.qml's flags).
    Q_PROPERTY(bool windowUnderBars READ windowUnderBars CONSTANT)
    // The tablet page's own-layout editor is open: the PTT key keys nothing.
    Q_PROPERTY(bool layoutEditing READ layoutEditing WRITE setLayoutEditing NOTIFY layoutEditingChanged)
    Q_PROPERTY(bool pttLatched READ pttLatched NOTIFY pttToggleChanged)
    // How long the radio stays on the air after PTT is let go, in ms
    // (roadmap 591 b): 0 to 1000, 200 until it is set.
    Q_PROPERTY(int pttTailMs READ pttTailMs WRITE setPttTailMs NOTIFY pttToggleChanged)
    // Transmit lock (Larry Averbeck: a mistaken touch on PTT or the CW
    // paddles keyed the radio). On, nothing transmits in standby (SB);
    // holding PTT, KEY, TUNE or CQ for a second arms it (OA) for five
    // minutes after the last transmission. Off by default; remembered.
    Q_PROPERTY(bool txLock READ txLock WRITE setTxLock NOTIFY txLockChanged)
    Q_PROPERTY(bool txLocked READ txLocked NOTIFY txLockChanged)
    // With the lock off: in standby (SB) once after each start of the app,
    // until a second's hold arms it for the rest of the run (Larry Averbeck:
    // the operator aware of transmitting from the first press).
    Q_PROPERTY(bool txArmAtStart READ txArmAtStart WRITE setTxArmAtStart NOTIFY txLockChanged)
    // Roadmap 459: the transmitter moves to the slice the operator selects.
    Q_PROPERTY(bool txFollowsSlice READ txFollowsSlice WRITE setTxFollowsSlice NOTIFY txFollowsSliceChanged)
    // Roadmap 463 (Vesa Laulumaa OH6HPS): conditions in the band buttons,
    // Radio Setup › App › Band conditions: 0 off, 1 Stations, 2 MUF, 3 Both.
    Q_PROPERTY(int bandConditions READ bandConditions WRITE setBandConditions NOTIFY bandConditionsChanged)
    // Roadmap 485 (Vesa Laulumaa OH6HPS): the space-weather line on the FTx
    // tab, off at first (nothing fetched while off): local K (Kiruna, near
    // it only) now / the 3 hours before, Kp, MUF near / ~1500 km toward the
    // equator, the age, and in a disturbance what it means for the radio.
    Q_PROPERTY(bool spaceWeatherOn READ spaceWeatherOn WRITE setSpaceWeatherOn NOTIFY spaceWeatherChanged)
    Q_PROPERTY(QVariantMap spaceWeather READ spaceWeather NOTIFY spaceWeatherChanged)
    // Roadmap 486 (Vesa OH6HPS; the user: "sana"): with Band conditions ›
    // Both, each band's estimate in a word in place of the MUF number:
    // {"20m": "good", ...}: good / fair / poor / closed / aurora.
    Q_PROPERTY(QVariantMap bandEstimates READ bandEstimates NOTIFY bandEstimatesChanged)
    // Band ("20m") → stations receivers near this station heard on it in
    // the last 15 min (PSK Reporter's live feed, the squares round myGrid).
    Q_PROPERTY(QVariantMap bandStations READ bandStations NOTIFY bandStationsChanged)
    // The counts are worth a brightness: the feed has run 5 min.
    Q_PROPERTY(bool bandStationsLive READ bandStationsLive NOTIFY bandStationsChanged)
    // The MUF over this station (MHz), 0 while unknown.
    Q_PROPERTY(double bandMuf READ bandMuf NOTIFY bandMufChanged)
    // The MUF is from a fresh ionosonde (90 min) with an F2 value; a stale or
    // missing one dims nothing (Vesa OH6HPS, 2026-12-22).
    Q_PROPERTY(bool bandMufFresh READ bandMufFresh NOTIFY bandMufChanged)
    // How far from this station a receiver may be (km), the user's own.
    Q_PROPERTY(int bandConditionsRadius READ bandConditionsRadius WRITE setBandConditionsRadius NOTIFY bandConditionsChanged)
    // How many receivers within the radius were heard from in the last 15
    // min: with fewer than 3, a band with no stations is not dimmed (no one
    // listening is not a closed band).
    Q_PROPERTY(int bandReceivers READ bandReceivers NOTIFY bandStationsChanged)
    Q_PROPERTY(int txArmedSeconds READ txArmedSeconds NOTIFY txLockChanged)
    Q_PROPERTY(QStringList bandPlans READ bandPlans CONSTANT)
    // Band plan lock (Tyler K0OTC, the user): tuning into a CW or phone part
    // of the band plan below 30 MHz sets CW, or LSB / USB by the band (in an
    // all-mode part too), and a mode the part does not use is refused with
    // a notice. Off by default; PLAN by the mode shows it. bandPlanModes:
    // the modes the part at the slice allows (empty: any, or the lock off).
    Q_PROPERTY(bool bandPlanLock READ bandPlanLock WRITE setBandPlanLock NOTIFY bandPlanChanged)
    Q_PROPERTY(QStringList bandPlanModes READ bandPlanModes NOTIFY bandPlanRegionChanged)
    // Receive audio coding: "Auto" (Opus when remote: SmartLink, a tailnet,
    // or the radio reached through a VPN), "Opus" or "None"; applies from
    // the next connection. audioCodingInUse says what this one uses and why.
    Q_PROPERTY(QString audioCompression READ audioCompression WRITE setAudioCompression NOTIFY audioCompressionChanged)
    Q_PROPERTY(QString audioCodingInUse READ audioCodingInUse NOTIFY audioCompressionChanged)
    // Receive audio buffer: "Low" (100 ms, no prebuffer), "Normal" (200 ms,
    // 60 ms prebuffer after a gap) or "Smooth" (400 ms, 150 ms): steadier
    // audio over a jittery link for a little more delay.
    Q_PROPERTY(QString audioBuffer READ audioBuffer WRITE setAudioBuffer NOTIFY audioCompressionChanged)
    // Where receive audio plays: "Auto" (a Bluetooth headset when one is
    // connected, else the speaker), "Speaker" (even with Bluetooth connected)
    // or "Bluetooth" (a Bluetooth device's media link, the device's own
    // microphone). Remembered; applies at once.
    Q_PROPERTY(QString audioOutput READ audioOutput WRITE setAudioOutput NOTIFY audioCompressionChanged)
    // Roadmap 444 (Ian Gilchrist VK1HF): where receive plays and what the
    // microphone is now, for the line under Audio output: {rx, tx, icon
    // ("headset", "headphones" or "speaker"), headsetNear (a headset is
    // connected, used or not)}. Read by refreshAudioRouteNow(), which the
    // Audio section calls every 2 s while it shows; nothing reads it else.
    Q_PROPERTY(QVariantMap audioRouteNow READ audioRouteNow NOTIFY audioRouteNowChanged)
    // Whether Audio output's three choices act here: a phone or a tablet. A
    // computer plays where Radio Setup › Audio says.
    Q_PROPERTY(bool audioOutputChoosable READ audioOutputChoosable CONSTANT)
    // Network quality as the desktop rates it (Excellent ... Poor, "Off"
    // when not connected) and the round trip in ms, for the header.
    Q_PROPERTY(QString networkQuality READ networkQuality NOTIFY networkChanged)
    Q_PROPERTY(int networkRttMs READ networkRttMs NOTIFY networkChanged)
    // The app's CPU as the desktop's status bar shows it (share of all
    // cores, every 2 s), and frames drawn per second (no public GPU load on
    // iOS: a falling frame rate is what shows the graphics not keeping up).
    Q_PROPERTY(double cpuPercent READ cpuPercent NOTIFY performanceChanged)
    Q_PROPERTY(double cpuPercentOfCore READ cpuPercentOfCore NOTIFY performanceChanged)
    // The app's memory in MB, every 2 s: iOS/macOS physical footprint,
    // Android/Linux resident set; 0 where unknown.
    Q_PROPERTY(double memoryMB READ memoryMB NOTIFY performanceChanged)
    // The app's busiest threads in the last 2 s, "name 48 %" each (% of one
    // core), busiest first; empty where the system does not tell (iOS).
    Q_PROPERTY(QStringList busyThreads READ busyThreads NOTIFY performanceChanged)
    Q_PROPERTY(int cpuCores READ cpuCores CONSTANT)
    Q_PROPERTY(int uiFps READ uiFps NOTIFY performanceChanged)
    // "26.10.1 (54)": app version and TestFlight build, for the header.
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    // A newer Android beta on GitHub (roadmap 111; MobileEngineUpdate.cpp):
    // built into the GitHub APK only (TestFlight, the App Store and Play
    // update theirs). updateCheck is the switch (on by default), ownBeta the
    // app's beta, updateBeta a newer one found (0: none), updateOffered while
    // it is not dismissed, updateStatus the last read in a line.
    Q_PROPERTY(bool updateCheckBuilt READ updateCheckBuilt CONSTANT)
    // Windows from the Microsoft Store (roadmap 526): its page there, which
    // Check now opens instead of asking GitHub. Empty in every other copy.
    Q_PROPERTY(QString updateStorePage READ updateStorePage CONSTANT)
    // Android: whether battery optimization leaves OksaSDR alone
    // (Unrestricted); read at start and each time the app comes back, as it
    // is set in the system's App info page (openBatterySettings, Setup › App
    // › Battery). Always false elsewhere.
    Q_PROPERTY(bool batteryUnrestricted READ batteryUnrestricted NOTIFY batteryUnrestrictedChanged)
    // Android (roadmap 536): the radio was lost in the background with the
    // optimization on, and the app is in front again: BatteryNotice says so,
    // at most once a week.
    Q_PROPERTY(bool batteryNotice READ batteryNotice NOTIFY batteryNoticeChanged)
    // The operator's own layouts of the tablet page (roadmap 113;
    // MobileWorkspace, the desktop's Workspace Canvas model).
    Q_PROPERTY(QObject* workspace READ workspace CONSTANT)
    Q_PROPERTY(bool updateCheck READ updateCheck WRITE setUpdateCheck NOTIFY updateChanged)
    Q_PROPERTY(int ownBeta READ ownBeta CONSTANT)
    Q_PROPERTY(int updateBeta READ updateBeta NOTIFY updateChanged)
    // The offer is a newer build of this same beta number (a preview's APK
    // with the released one out, roadmap 133).
    Q_PROPERTY(bool updateSameBeta READ updateSameBeta NOTIFY updateChanged)
    Q_PROPERTY(bool updateOffered READ updateOffered NOTIFY updateChanged)
    Q_PROPERTY(QString updateApkUrl READ updateApkUrl NOTIFY updateChanged)
    Q_PROPERTY(QString updateNotesUrl READ updateNotesUrl NOTIFY updateChanged)
    Q_PROPERTY(QString updateStatus READ updateStatus NOTIFY updateChanged)
    // A check asked now is running (roadmap 403: Check now, the pull down).
    Q_PROPERTY(bool updateChecking READ updateChecking NOTIFY updateChanged)
    // The online manual (docs/mobile/MANUAL.md on the fork's GitHub).
    Q_PROPERTY(QString manualUrl READ manualUrl CONSTANT)
    // Roadmap 549: both stores ask for the privacy policy inside the app.
    Q_PROPERTY(QString privacyUrl READ privacyUrl CONSTANT)
    // The operator's callsign (the radio's; {CALL} in CW memories).
    Q_PROPERTY(QString callsign READ callsign NOTIFY callsignChanged)
    Q_PROPERTY(QString radioName READ radioName NOTIFY connectionStateChanged)
    // Roadmap 382 (MobileEngineAdaptive.cpp): the desktop's Adaptive RX
    // filter for the app's slice on SSB: on / off (kept), whether it fits
    // now, and its settings {on, minLowCut, maxHighCut, minSnr, response,
    // splatter}.
    Q_PROPERTY(bool adaptiveFilter READ adaptiveFilter WRITE setAdaptiveFilter NOTIFY adaptiveFilterChanged)
    Q_PROPERTY(bool adaptiveFilterActive READ adaptiveFilterActive NOTIFY adaptiveFilterChanged)
    Q_PROPERTY(QVariantMap adaptiveFilterSettings READ adaptiveFilterSettings NOTIFY adaptiveFilterChanged)
    // Roadmap 383 (Larry Averbeck W9FLA): the top row's left. The radio's
    // name (the user's own for a saved address, else what the radio calls
    // itself once connected), or with topRowAddress the address it was
    // reached at; a tap on it switches the two, remembered.
    Q_PROPERTY(QString radioTitle READ radioTitle NOTIFY radioTitleChanged)
    Q_PROPERTY(bool topRowAddress READ topRowAddress WRITE setTopRowAddress NOTIFY radioTitleChanged)
    Q_PROPERTY(double frequencyMhz READ frequencyMhz WRITE setFrequencyMhz NOTIFY frequencyChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QStringList modes READ modes NOTIFY modesChanged)
    Q_PROPERTY(double afGain READ afGain WRITE setAfGain NOTIFY afGainChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double sMeterDbm READ sMeterDbm NOTIFY sMeterChanged)
    Q_PROPERTY(QString sMeterText READ sMeterText NOTIFY sMeterChanged)
    Q_PROPERTY(double panCenterMhz READ panCenterMhz NOTIFY panGeometryChanged)
    Q_PROPERTY(double panBandwidthMhz READ panBandwidthMhz NOTIFY panGeometryChanged)
    Q_PROPERTY(int filterLow READ filterLow NOTIFY filterChanged)
    Q_PROPERTY(int filterHigh READ filterHigh NOTIFY filterChanged)
    Q_PROPERTY(QList<int> filterPresets READ filterPresets NOTIFY modeChanged)
    // The preset nearest the current passband width, or 0 if none is close.
    Q_PROPERTY(int activeFilterPreset READ activeFilterPreset NOTIFY filterChanged)
    Q_PROPERTY(int filterWidth READ filterWidth NOTIFY filterChanged)
    // HF bands, the radio's transverter (XVTR) bands, WWV and GEN.
    // FM repeater and tone of the active slice (FM, NFM, DFM), as the
    // desktop's RX applet: offset direction "simplex" / "down" / "up", the
    // offset in MHz, CTCSS on transmit and its tone ("88.5"). The radio
    // shifts the transmit frequency and sends the tone.
    Q_PROPERTY(bool fmMode READ fmMode NOTIFY modeChanged)
    Q_PROPERTY(QString repeaterDir READ repeaterDir WRITE setRepeaterDir NOTIFY fmChanged)
    Q_PROPERTY(double repeaterOffsetMhz READ repeaterOffsetMhz WRITE setRepeaterOffsetMhz NOTIFY fmChanged)
    Q_PROPERTY(bool ctcssOn READ ctcssOn WRITE setCtcssOn NOTIFY fmChanged)
    Q_PROPERTY(QString ctcssTone READ ctcssTone WRITE setCtcssTone NOTIFY fmChanged)
    Q_PROPERTY(QStringList ctcssTones READ ctcssTones CONSTANT)
    // Roadmap 397 (Larry Averbeck W9FLA): Disconnect sets the amplifier and
    // the tuner to Standby; off by default (Radio Setup › Amp).
    Q_PROPERTY(bool standbyOnDisconnect READ standbyOnDisconnect WRITE setStandbyOnDisconnect NOTIFY standbyOnDisconnectChanged)
    // The FTx decodes' colours of one's own (roadmap 389, Eddie K3CU):
    // highlight key -> "#rrggbb" or "none"; empty = the default. Off: no
    // colours at all.
    Q_PROPERTY(QVariantMap decodeColours READ decodeColours NOTIFY decodeColoursChanged)
    // WSJT-X's default colours (its DecodeHighlightingModel defaults_): the
    // kinds it has on; its New call, New call on band and LoTW user are off,
    // and it has no worked before, confirmed or new mode (none here).
    Q_PROPERTY(QVariantMap decodeColourDefaults READ decodeColourDefaults CONSTANT)
    Q_PROPERTY(bool decodeColoursOn READ decodeColoursOn WRITE setDecodeColoursOn NOTIFY decodeColoursChanged)
    Q_PROPERTY(QStringList bands READ bands NOTIFY bandsChanged)
    // The bands the band rows show (roadmap 392, Ian Gilchrist VK1HF:
    // "hide bands that I NEVER use..like 160 and 60mtrs"): every band but
    // the hidden ones (never none); the band chooser keeps every band.
    Q_PROPERTY(QStringList shownBands READ shownBands NOTIFY bandsChanged)
    Q_PROPERTY(QStringList hiddenBands READ hiddenBands NOTIFY bandsChanged)
    // The band button the active slice's frequency falls in, lit as the
    // desktop's: a transverter's whole band, WWV's frequencies, else GEN.
    Q_PROPERTY(QString activeBand READ activeBand NOTIFY frequencyChanged)
    Q_PROPERTY(bool bandsAvailable READ bandsAvailable NOTIFY connectionStateChanged)
    Q_PROPERTY(QString lastAddress READ lastAddress NOTIFY lastAddressChanged)
    // Radios entered by IP address or host name (Mike Walker VA3MW: several,
    // friends' radios shared over Tailscale too), in the order added:
    // address (as entered, a name looked up at each connect), name (the
    // user's, may be empty), radio (what the radio called itself at the last
    // connect: nickname and model), last (the one connected or tried last).
    Q_PROPERTY(QVariantList savedRadios READ savedRadios NOTIFY savedRadiosChanged)
    // Connect at start to the radio used last (roadmap 189; Setup › App):
    // off unless chosen. startConnectWaiting is that radio's name while the
    // app waits for it at a start, "" otherwise (the Connect page's line).
    Q_PROPERTY(bool connectAtStart READ connectAtStart WRITE setConnectAtStart NOTIFY connectAtStartChanged)
    Q_PROPERTY(QString startConnectWaiting READ startConnectWaiting NOTIFY startConnectChanged)
    Q_PROPERTY(QString smartLinkState READ smartLinkState NOTIFY smartLinkChanged)
    // Forgot password? (roadmap 157, Bob Manley WB3BOB): FlexRadio's sign-in
    // service mails its reset link to the address typed; the app handles no
    // password. {state: "" / "sending" / "sent" / "failed", text}.
    Q_PROPERTY(QVariantMap smartLinkReset READ smartLinkReset NOTIFY smartLinkResetChanged)
    Q_PROPERTY(QString smartLinkAccount READ smartLinkAccount NOTIFY smartLinkChanged)
    Q_PROPERTY(QString smartLinkEmail READ smartLinkEmail NOTIFY smartLinkChanged)
    Q_PROPERTY(QVariantList smartLinkRadios READ smartLinkRadios NOTIFY smartLinkRadiosChanged)
    Q_PROPERTY(QVariantList smartLinkAccounts READ smartLinkAccounts NOTIFY smartLinkChanged)
    Q_PROPERTY(QVariantList smartLinkFavourites READ smartLinkFavourites NOTIFY smartLinkFavouritesChanged)
    // Station buttons (roadmap 413 b, c; MobileEngineStation.cpp): the
    // buttons of each radio, by "address:HOST" (savedRadios) or
    // "smartlink:SERIAL" (smartLinkFavourites): id, name, ask, and host, or
    // steps (ids), pause (s) and wait for a chain. And how the last press
    // went: radio, button, state (busy, wait, ok, fail, off) and text.
    Q_PROPERTY(QVariantMap stationButtons READ stationButtons NOTIFY stationButtonsChanged)
    Q_PROPERTY(QVariantMap stationStatus READ stationStatus NOTIFY stationStatusChanged)
    // The simple start page (Ian Gilchrist VK1HF): the favourite radios alone,
    // one card each, the rest of the radio list behind a menu. Off by
    // default; Setup › App. lastRadioKey is the radio used last as
    // "kind:key" ("smartlink:SERIAL"), for its card's "last used".
    Q_PROPERTY(bool simpleStart READ simpleStart WRITE setSimpleStart NOTIFY simpleStartChanged)
    Q_PROPERTY(QString lastRadioKey READ lastRadioKey NOTIFY lastRadioChanged)
    // Its name as the radio list has it; empty when none has been used.
    Q_PROPERTY(QString lastRadioName READ lastRadioName NOTIFY lastRadioChanged)
    // The calls pad (Ian Gilchrist VK1HF; CallChip.qml): who is being worked
    // on a voice mode, up to five calls in net order, one on the chip, one
    // net control. Kept on the device until cleared, never logged.
    // scratchCalls is its JSON ({"calls":[{"c":"VK3ABC/P","nc":false}],"cur":0}).
    Q_PROPERTY(bool callsPad READ callsPad WRITE setCallsPad NOTIFY callsPadChanged)
    // The CW tuning indicator (roadmap 238, MobileEngineCwTune.cpp): on or
    // off, and its reading {shown, signal, hz (+ = tuned above the signal)}.
    Q_PROPERTY(bool cwTune READ cwTune WRITE setCwTune NOTIFY cwTuneChanged)
    Q_PROPERTY(QVariantMap cwTuneNow READ cwTuneNow NOTIFY cwTuneNowChanged)
    // Roadmap 408 (Ian Gilchrist VK1HF, two FLEX stations: "I would like the
    // frequency and mode to go over with me..ie make that persistent to the
    // device, more than the radio"): on, a connect to another radio within
    // two hours takes the last session's frequency, mode and filter, from
    // whichever radio it was; off by default (each radio keeps its own).
    Q_PROPERTY(bool sliceFollowsMe READ sliceFollowsMe WRITE setSliceFollowsMe NOTIFY sliceFollowsMeChanged)
    Q_PROPERTY(QString scratchCalls READ scratchCalls WRITE setScratchCalls NOTIFY scratchCallsChanged)
    // The connection doctor (MobileEngineDoctor.cpp): what blocks a connection
    // to the last radio tried, step by step in plain words. Each step is
    // {title, state: "running" | "ok" | "warn" | "fail" | "info", detail}.
    Q_PROPERTY(QVariantList connectionCheck READ connectionCheck NOTIFY connectionCheckChanged)
    Q_PROPERTY(bool connectionCheckRunning READ connectionCheckRunning NOTIFY connectionCheckChanged)
    Q_PROPERTY(QString connectionCheckTarget READ connectionCheckTarget NOTIFY connectionCheckChanged)
    Q_PROPERTY(bool remoteSession READ remoteSession NOTIFY connectionStateChanged)
    Q_PROPERTY(bool controlsVisible READ controlsVisible WRITE setControlsVisible NOTIFY controlsVisibleChanged)
    // The Controls drawer's tab and whether the drawer is open, kept while
    // the app runs and the radio stays connected: a foldable turned between
    // its screens (a window crossing the phone / tablet line) builds the page
    // anew, which put the drawer back to DSP and closed it (the user,
    // 2026-11-24, the OnePlus Open with FT8 running: "controls hyppää aina
    // dsp painikkeeseen kun näyttöä vaihdetaan").
    // Roadmap 557: Controls opens as a panel over the display instead of the
    // side drawer (Detach / Dock), and whether it shows; both kept.
    Q_PROPERTY(bool controlsDetached READ controlsDetached WRITE setControlsDetached NOTIFY controlsDetachedChanged)
    Q_PROPERTY(bool controlsFloatOpen READ controlsFloatOpen WRITE setControlsFloatOpen NOTIFY controlsFloatOpenChanged)
    // The detached panel in a window of its own: Windows and Linux only (an
    // iPad's, a Mac's and an Android tablet's app has one window).
    Q_PROPERTY(bool controlsWindowOffered READ controlsWindowOffered CONSTANT)
    Q_PROPERTY(bool controlsOwnWindow READ controlsOwnWindow WRITE setControlsOwnWindow NOTIFY controlsDetachedChanged)
    Q_PROPERTY(QString controlsSection READ controlsSection WRITE setControlsSection NOTIFY controlsSectionChanged)
    Q_PROPERTY(bool controlsDrawerOpen READ controlsDrawerOpen WRITE setControlsDrawerOpen NOTIFY controlsDrawerOpenChanged)
    Q_PROPERTY(bool tuneRowsShown READ tuneRowsShown WRITE setTuneRowsShown NOTIFY tuneRowsChanged)
    Q_PROPERTY(bool radioStepButtons READ radioStepButtons WRITE setRadioStepButtons NOTIFY tuneRowsChanged)
    // Roadmap 407 B (Ian Gilchrist VK1HF: "maybe you could allow me to use
    // the +1 and -1 tuning buttons and reassign those..? I never use them"):
    // the step row's smallest pair as one Mute button; off by default.
    Q_PROPERTY(bool stepMuteButton READ stepMuteButton WRITE setStepMuteButton NOTIFY tuneRowsChanged)
    Q_PROPERTY(bool transmitAvailable READ transmitAvailable NOTIFY transmitStateChanged)
    Q_PROPERTY(QString transmitUnavailableReason READ transmitUnavailableReason NOTIFY transmitStateChanged)
    // Roadmap 246 (Christoph Steinert DM5HF): voice PTT also with the radio's
    // own microphone input, and the line shown by PTT when it is not this
    // device's (empty when this device's microphone is in use).
    Q_PROPERTY(bool pttAvailable READ pttAvailable NOTIFY transmitStateChanged)
    Q_PROPERTY(QString pttLine READ pttLine NOTIFY transmitStateChanged)
    Q_PROPERTY(bool canUseDeviceMicrophone READ canUseDeviceMicrophone NOTIFY transmitStateChanged)
#ifdef OKSASDR_LIVE_TRANSLATION
    // The live translation of received speech (roadmap 585): MobileTranslation.
    // In a build without it Engine.translation is undefined.
    Q_PROPERTY(QObject* translation READ translation CONSTANT)
#endif
    // Receive audio on the radio's own outputs (speaker, headphones, line out)
    // instead of this device: the desktop's PC audio off (Dennis KM6DF: a
    // headset on the radio). Remembered; applied without reconnecting.
    Q_PROPERTY(bool audioOnRadio READ audioOnRadio WRITE setAudioOnRadio NOTIFY audioRouteChanged)
    Q_PROPERTY(bool audioRouteSelectable READ audioRouteSelectable NOTIFY transmitStateChanged)
    // The radio's own microphone input can be chosen (one besides PC).
    Q_PROPERTY(bool canUseRadioMicrophone READ canUseRadioMicrophone NOTIFY transmitStateChanged)
    // The radio's mic input is this device (PC) and it can transmit.
    Q_PROPERTY(bool usingDeviceMicrophone READ usingDeviceMicrophone NOTIFY transmitStateChanged)
    // VOX with this device's microphone (roadmap 19): the radio's VOX is on
    // with mic input PC, so the microphone stays open and streams to the
    // radio, whose VOX keys on it (as SmartSDR's and the desktop's PC mic,
    // which stream all the time). Closed in CW, in standby (the transmit
    // lock) and while the app's own recordings use the microphone.
    Q_PROPERTY(bool voxHoldsMicrophone READ voxHoldsMicrophone NOTIFY txFlagsChanged)
    Q_PROPERTY(bool transmitting READ transmitting NOTIFY transmittingChanged)
    Q_PROPERTY(bool nr READ nr WRITE setNr NOTIFY dspChanged)
    Q_PROPERTY(bool nb READ nb WRITE setNb NOTIFY dspChanged)
    Q_PROPERTY(bool anf READ anf WRITE setAnf NOTIFY dspChanged)
    // The radio-side DSP toggles this radio and mode offer (as the desktop
    // VFO's DSP grid): NR NB ANF, APF in CW, the LMS/FFT and 8000-series sets,
    // and the app's own beat cancel (BC) in voice modes.
    Q_PROPERTY(QStringList dspKeys READ dspKeys NOTIFY dspChanged)
    Q_PROPERTY(QString agcMode READ agcMode WRITE setAgcMode NOTIFY dspChanged)
    // AGC threshold (AGC-T, 0…100) of the active slice.
    Q_PROPERTY(int agcThreshold READ agcThreshold WRITE setAgcThreshold NOTIFY dspChanged)
    // Auto AGC-T (roadmap 32 and 48): the radio's own where its Early Access
    // licence has it (radioAvailable, radioOn, radioPending), else the app's
    // measurement (measuring, progress 0-100), with a note for the AGC panel
    // and the value remembered for this band and mode group (-1 none).
    Q_PROPERTY(QVariantMap agcAuto READ agcAuto NOTIFY agcAutoChanged)
    // A MIDI controller (roadmap 54: Lynovation's CTR2-MIDI over Bluetooth or
    // USB): supported, ports, port (the open one), lastDevice, autoConnect,
    // transmit (TX from MIDI allowed), learning (the function waiting for a
    // control), pairing (Bluetooth pairing offered here), onMac, functions
    // [{id, name, category, source, tx}], import (the last import's result),
    // vfoPosition (the VFO knob sends a position, not turns) and vfoPositionCc;
    // the Ulanzi Dial's dialOn, dialKeys ("all" Android, "side" iOS), dialDevice
    // (Android: the dial connected), dialNote (the last learn's result).
    Q_PROPERTY(QVariantMap midi READ midi NOTIFY midiChanged)
    // Digital max (roadmap 37, Sloan Davis): the highest RF power (the RF
    // power control's own W or %) while the TX slice is in DIGU, DIGL or
    // RTTY; 0 off. digitalMaxNote: what it did last (MobileEngineDigitalMax.cpp).
    Q_PROPERTY(int digitalMax READ digitalMax WRITE setDigitalMax NOTIFY digitalMaxChanged)
    Q_PROPERTY(QString digitalMaxNote READ digitalMaxNote NOTIFY digitalMaxChanged)
    // Big buttons (roadmap 55): the operating page covered by a few large
    // controls (tune down / up by the step, the step, PTT); this session only.
    Q_PROPERTY(bool bigButtons READ bigButtons WRITE setBigButtons NOTIFY bigButtonsChanged)
    // Big buttons tune with a VFO knob instead of − and + (roadmap 289).
    Q_PROPERTY(bool bigKnob READ bigKnob WRITE setBigKnob NOTIFY bigButtonsChanged)
    // The built-in demo radio on the Connect page (Ian Gilchrist VK1HF):
    // shown unless hidden; and the radios on this network besides it.
    Q_PROPERTY(bool showDemoRadio READ showDemoRadio WRITE setShowDemoRadio NOTIFY showDemoRadioChanged)
    Q_PROPERTY(int lanRadioCount READ lanRadioCount NOTIFY lanRadiosChanged)
    // The last MIDI message, e.g. "CC 100 = 65" (its own signal: a knob
    // turning sends tens a second).
    Q_PROPERTY(QString midiActivity READ midiActivity NOTIFY midiActivityChanged)
    // RF gain (preamp/attenuator) of the shown panadapter, in its own steps.
    Q_PROPERTY(int rfGain READ rfGain WRITE setRfGain NOTIFY rfGainChanged)
    Q_PROPERTY(int rfGainLow READ rfGainLow NOTIFY rfGainChanged)
    Q_PROPERTY(int rfGainHigh READ rfGainHigh NOTIFY rfGainChanged)
    Q_PROPERTY(int rfGainStep READ rfGainStep NOTIFY rfGainChanged)
    // The radio's memory channels: {index, name, freq, mode, group}, by frequency.
    Q_PROPERTY(QVariantList memories READ memories NOTIFY memoriesChanged)
    // QSO log (the Log tab): the newest contacts first, how many there are,
    // the callsign lookup for the call being logged (QRZ.com when an account
    // is set, else cty.dat's country), the call of the spot tapped last, the
    // QRZ.com user name, and the operator's grid when the radio has no GPS.
    Q_PROPERTY(QVariantList recentQsos READ recentQsos NOTIFY qsoLogChanged)
    // Where the log file can be found in the system's file app.
    Q_PROPERTY(QString qsoLogLocation READ qsoLogLocation NOTIFY qsoLogChanged)
    // ---- Digi tab: FT8 / FT4 on this device ----
    // Decoding on or off; "FT8" or "FT4"; the transmit audio frequency (Hz).
    Q_PROPERTY(bool digiRunning READ digiRunning WRITE setDigiRunning NOTIFY digiChanged)
    // FT8 / FT4 have the transmitter: decoding runs and the slice they key
    // (the TX slice) is in DIGU or DIGL. Only then do the pages hide PTT
    // and Macros. They hid them whenever decoding ran: with Decode pressed
    // on a slice in LSB (no mode change follows, so decoding stays on) or
    // decoding kept for another slice, a voice slice had no PTT (the user,
    // 2026-11-24, the preview of build 213: "ptt hävisi nyt kokonaan").
    Q_PROPERTY(bool digiOwnsTx READ digiOwnsTx NOTIFY digiChanged)
    // Roadmap 342: the transmit slice is in DIGU or DIGL (where a voice PTT
    // is refused).
    Q_PROPERTY(bool txSliceInDigu READ txSliceInDigu NOTIFY txSliceInDiguChanged)
    Q_PROPERTY(QString digiProtocol READ digiProtocol WRITE setDigiProtocol NOTIFY digiChanged)
    Q_PROPERTY(int digiTxHz READ digiTxHz WRITE setDigiTxHz NOTIFY digiChanged)
    // The transmit audio level in dB below full scale (-20 to 0), as WSJT-X's
    // Pwr: below the radio's full drive the power out falls short of the
    // TX tab's power.
    Q_PROPERTY(int digiTxLevelDb READ digiTxLevelDb WRITE setDigiTxLevelDb NOTIFY digiChanged)
    // Keep calling CQ after a QSO that answered our CQ (until Halt TX or
    // the CQ watchdog); the slot CQ goes out in: "auto", "even" or "odd".
    Q_PROPERTY(bool digiAutoCq READ digiAutoCq WRITE setDigiAutoCq NOTIFY digiChanged)
    // Answer CQ (Kurt DL5EAG): while idle, the app answers a CQ heard on the
    // TX slice by itself (one that the Show filter passes, not worked on
    // this band and mode, the rarest first), digiAnswerCalls calls per
    // station, then another. On for this session only; Halt TX, the transmit lock and
    // the presence limit switch it off.
    Q_PROPERTY(bool digiAutoAnswer READ digiAutoAnswer WRITE setDigiAutoAnswer NOTIFY digiChanged)
    // The presence limit (minutes, 1-60): Answer CQ and Keep CQ start no
    // new QSO after this long without a touch or key on the app.
    Q_PROPERTY(int digiPresenceMin READ digiPresenceMin WRITE setDigiPresenceMin NOTIFY digiChanged)
    // Answer CQ's calls to one station before it moves on (roadmap 102,
    // Kurt DL5EAG: "Sometimes 2 calls are enough, other times 20 might be
    // needed"): 2-20, 5 by default; also how often each later message of an
    // Answer CQ QSO is sent without the reply it waits for.
    Q_PROPERTY(int digiAnswerCalls READ digiAnswerCalls WRITE setDigiAnswerCalls NOTIFY digiChanged)
    // Roadmap 336 (Dean Landis II N7VBN): a CQ answered with the report at
    // once, as WSJT-X's Skip Tx1; off, the first message carries the grid.
    Q_PROPERTY(bool digiSkipTx1 READ digiSkipTx1 WRITE setDigiSkipTx1 NOTIFY digiChanged)
    // Hound (roadmap 10 a): working a DXpedition's Fox in FT8 DXpedition
    // mode, by WSJT-X's rules: calls in the second (odd) slot at 1000-3000
    // Hz, R+report sent by itself on the frequency the Fox called on, the
    // Fox's RR73 ends and logs. FT8 only; on for this session only, off on a
    // band change. digiHoundAllHz: the list shows the pileup above 1000 Hz
    // too (WSJT-X's Rx All Freqs).
    Q_PROPERTY(bool digiHound READ digiHound WRITE setDigiHound NOTIFY digiChanged)
    Q_PROPERTY(bool digiHoundAllHz READ digiHoundAllHz WRITE setDigiHoundAllHz NOTIFY digiChanged)
    // Report decoded stations to PSK Reporter (off by default); the status
    // line under it: what was sent, or why nothing can be.
    Q_PROPERTY(bool pskReporter READ pskReporter WRITE setPskReporter NOTIFY digiChanged)
    // Roadmap 281: an FTx answer and the Digi tab's bands keep TX on the TX
    // slice (a QO-100 or transverter station receiving on another slice).
    Q_PROPERTY(bool ftxKeepTx READ ftxKeepTx WRITE setFtxKeepTx NOTIFY digiChanged)
    Q_PROPERTY(QString pskReporterStatus READ pskReporterStatus NOTIFY digiChanged)
    // Roadmap 507 (Vesa OH6HPS): what PSK Reporter shows with the station:
    // the antenna as typed in Setup › FTx, the rig from the radio's model.
    Q_PROPERTY(QString pskReporterAntenna READ pskReporterAntenna WRITE setPskReporterAntenna NOTIFY digiChanged)
    Q_PROPERTY(QString pskReporterRig READ pskReporterRig NOTIFY pskReporterRigChanged)
    Q_PROPERTY(QString digiCqParity READ digiCqParity WRITE setDigiCqParity NOTIFY digiChanged)
    // Roadmap 487 (Vesa OH6HPS): after the other station's RR73, send 73
    // ("send73", as before) or log and end the QSO ("end"); after RRR 73 always.
    Q_PROPERTY(QString digiAfterRr73 READ digiAfterRr73 WRITE setDigiAfterRr73 NOTIFY digiChanged)
    // A directed CQ (Kurt DL5EAG): "CQ DX CALL GRID"; "" a plain CQ. The
    // choices are the user's own (1-4 letters or 3 digits, as FT8 carries).
    // Only a standard call can send one (digiCqDirectable).
    Q_PROPERTY(QString digiCqTarget READ digiCqTarget WRITE setDigiCqTarget NOTIFY digiChanged)
    Q_PROPERTY(QStringList digiCqTargets READ digiCqTargets NOTIFY digiChanged)
    Q_PROPERTY(bool digiCqDirectable READ digiCqDirectable NOTIFY digiChanged)
    // Beat cancel can run (every audible slice in a voice mode); the BC
    // button shows dimmed when not.
    Q_PROPERTY(bool beatCancelAvailable READ beatCancelMode NOTIFY dspChanged)
    // 381: false while a slice heard is in CW or data (its buttons dimmed).
    Q_PROPERTY(bool clientNrAvailable READ clientNrAvailable NOTIFY dspChanged)
    // 384: the noise reduction chosen ("" for none) and the audio thread's
    // raised priority (Android and Linux), for the developer link's set.
    Q_PROPERTY(QString clientNr READ clientNrChoice WRITE setClientNrKey NOTIFY dspChanged)
    Q_PROPERTY(bool audioPriority READ audioPriority WRITE setAudioPriority NOTIFY audioPriorityChanged)
    // The QSO: state ("idle", "cq", "answer"), dx, next message, status line,
    // transmitting, seconds into the slot, slot parity of our transmissions.
    Q_PROPERTY(QVariantMap digi READ digi NOTIFY digiChanged)
    // Decodes, newest first: utc, snr, dt, freq, text, call, cq, toMe, slotOdd,
    // hl (the WSJT-X highlight), newDxcc (CQ from a DXCC not in the log: 2,
    // not on this band: 1), sliceId, slice.
    Q_PROPERTY(QVariantList digiDecodes READ digiDecodes NOTIFY digiDecodesChanged)
    // Which decodes the list shows: "all", "cq", "new" (a new continent, CQ
    // zone or DXCC, also per band) or "dxcc" (a new DXCC, also per band).
    Q_PROPERTY(QString digiFilter READ digiFilter WRITE setDigiFilter NOTIFY digiFilterChanged)
    // FTx tab in the drawer: the decode list scrolls on its own under fixed
    // main buttons (Michael Whaley's option B), or the whole tab scrolls.
    Q_PROPERTY(bool digiListScroll READ digiListScroll WRITE setDigiListScroll NOTIFY digiListScrollChanged)
    // Whether Scroll has been chosen; before that a phone shows List only (roadmap 193).
    Q_PROPERTY(bool digiListScrollChosen READ digiListScrollChosen NOTIFY digiListScrollChanged)
    // RADE digital voice in the app (FreeDV Radio Autoencoder): on or off,
    // whether this build has it, and its receive state (synced, snr,
    // callsign of the last end of over).
    Q_PROPERTY(bool rade READ radeActive WRITE setRadeActive NOTIFY radeChanged)
    Q_PROPERTY(bool radeAvailable READ radeAvailable CONSTANT)
    Q_PROPERTY(QVariantMap radeStatus READ radeStatus NOTIFY radeStatusChanged)
    // Roadmap 251 (Wolfgang DJ3CW, Scott W5SLS): RADE V1 or V2 (FreeDV 3.0,
    // 2026-12-22): "V1" / "V2", V2 at first. They do not hear each other; V2
    // runs in USB (DIGU) on every band, V1 in the band's voice sideband.
    Q_PROPERTY(QString radeVersion READ radeVersion WRITE setRadeVersion NOTIFY radeChanged)
    // The microphone's shaping before RADE's encoder (roadmap 571): lowCut
    // (Hz, 0 = off), bass and treble (dB).
    Q_PROPERTY(QVariantMap radeVoice READ radeVoice NOTIFY radeVoiceChanged)
    // Colours with a meaning the operator can change, by key ("" or missing:
    // the page's own default).
    Q_PROPERTY(QVariantMap uiColours READ uiColours NOTIFY uiColoursChanged)
    // FreeDV Reporter (qso.freedv.org, the FreeDV tab): report this station
    // while RADE runs (off by default; callsign, grid, frequency, transmit
    // and what RADE hears go to the public map), the message shown there,
    // and the state in words.
    Q_PROPERTY(bool freedvReporter READ freedvReporter WRITE setFreedvReporter NOTIFY freedvChanged)
    Q_PROPERTY(QString freedvMessage READ freedvMessage WRITE setFreedvMessage NOTIFY freedvChanged)
    Q_PROPERTY(QString freedvStatus READ freedvStatus NOTIFY freedvChanged)
    // Reporting now: connected and reporting this station (status in green).
    Q_PROPERTY(bool freedvLive READ freedvLive NOTIFY freedvChanged)
    // The stations FreeDV Reporter lists, on this band or all bands, by
    // frequency: {callsign, grid, km, mhz, mode, tx, rxOnly, heard, snr,
    // message, you}. Fetched while the FreeDV tab shows or RADE reports.
    Q_PROPERTY(QVariantList freedvStations READ freedvStations NOTIFY freedvStationsChanged)
    // Which of them (roadmap 543): "freq" (the transmit slice's own
    // frequency), "band" or "all"; and their order (545): "air" (on the
    // air first), "call" or "near" (the shortest distance first).
    Q_PROPERTY(QString freedvShow READ freedvShow WRITE setFreedvShow NOTIFY freedvStationsChanged)
    Q_PROPERTY(QString freedvOrder READ freedvOrder WRITE setFreedvOrder NOTIFY freedvStationsChanged)
    // Only those active now (roadmap 589): on the air, hearing someone, or
    // on the air within five minutes. And where they are from the slice's
    // frequency: lower, higher (this band), up, down (the bands above and
    // below): {count, mhz, mode, call} of the nearest; and here, a count.
    Q_PROPERTY(bool freedvNow READ freedvNow WRITE setFreedvNow NOTIFY freedvStationsChanged)
    Q_PROPERTY(QVariantMap freedvActivity READ freedvActivity NOTIFY freedvStationsChanged)
    // The frequency the FreeDV tab goes by: RADE's slice while RADE is on,
    // else the selected one.
    Q_PROPERTY(double freedvMhz READ freedvMhz NOTIFY freedvMhzChanged)
    // Who hears this station's RADE and how well (roadmap 547), the newest
    // first, at most two: {call, snr, agoMin}. From their own reports.
    Q_PROPERTY(QVariantList freedvHeardBy READ freedvHeardBy NOTIFY freedvHeardByChanged)
    // Another station asks this one to its frequency: call, mhz, sideband,
    // message; empty when none waits.
    Q_PROPERTY(QVariantMap freedvQsy READ freedvQsy NOTIFY freedvQsyChanged)
    // Dial frequencies of the protocol on each band: band, mhz.
    Q_PROPERTY(QVariantList digiFrequencies READ digiFrequencies NOTIFY digiChanged)
    Q_PROPERTY(int qsoCount READ qsoCount NOTIFY qsoLogChanged)
    // Roadmap 244: the log in use by name (empty: never named), and the
    // logs filed away by New log (name, file, count, modified).
    Q_PROPERTY(QString qsoLogName READ qsoLogName NOTIFY qsoLogChanged)
    Q_PROPERTY(QVariantList qsoLogFiles READ qsoLogFiles NOTIFY qsoLogFilesChanged)
    // The Log tab: after logging, the cursor back in the call field (off: the
    // keyboard goes, so Space is PTT again; roadmap 141).
    Q_PROPERTY(bool logBackToCall READ logBackToCall WRITE setLogBackToCall NOTIFY logBackToCallChanged)
    // An edit or deletion being written (roadmap 130).
    Q_PROPERTY(bool qsoLogBusy READ qsoLogBusy NOTIFY qsoLogBusyChanged)
    Q_PROPERTY(QVariantMap callLookup READ callLookup NOTIFY callLookupChanged)
    // Who a decode in the FTx list is from (roadmap 534): the same fields as
    // callLookup, apart from it so the Log tab's own look-up stays.
    Q_PROPERTY(QVariantMap stationInfo READ stationInfo NOTIFY stationInfoChanged)
    Q_PROPERTY(QString lastSpotCall READ lastSpotCall NOTIFY lastSpotCallChanged)
    // The park of the spot tuned to last (POTA / WWFF and its reference, or
    // empty), for the Log tab's Their park (roadmap 109).
    Q_PROPERTY(QString lastSpotSig READ lastSpotSig NOTIFY lastSpotCallChanged)
    Q_PROPERTY(QString lastSpotRef READ lastSpotRef NOTIFY lastSpotCallChanged)
    Q_PROPERTY(QString qrzUser READ qrzUser NOTIFY qrzChanged)
    // The sign-in check after Save: the text, and "checking", "ok", "failed"
    // (refused), "unreachable" (QRZ.com did not answer) or "" (not checked
    // this session).
    Q_PROPERTY(QString qrzStatus READ qrzStatus NOTIFY qrzChanged)
    Q_PROPERTY(QString qrzStatusKind READ qrzStatusKind NOTIFY qrzChanged)
    Q_PROPERTY(QString myGrid READ myGrid WRITE setMyGrid NOTIFY qrzChanged)
    // Sending each logged QSO to a Wavelog or Cloudlog logbook (the same
    // API): url, stationId, hasKey, enabled, pending (queued, unsent),
    // status and statusKind ("checking", "ok", "failed" or "").
    Q_PROPERTY(QVariantMap onlineLog READ onlineLog NOTIFY onlineLogChanged)
    // QRZ.com Logbook both ways (MobileEngineQrzLog.cpp): hasKey, pending,
    // status, statusKind; read, reading, known, readStatus, readStatusKind.
    Q_PROPERTY(QVariantMap qrzLog READ qrzLog NOTIFY qrzLogChanged)
    // Roadmap 5 (Ranjith VU2OY): LoTW's confirmations (user, passwordSaved,
    // status, statusKind, count, dxcc) and whether New DXCC means not
    // confirmed (LoTW or a QSL card, also those the logbooks read carry)
    // rather than not worked.
    Q_PROPERTY(QVariantMap lotw READ lotw NOTIFY lotwChanged)
    Q_PROPERTY(bool newDxccConfirmed READ newDxccConfirmed WRITE setNewDxccConfirmed NOTIFY lotwChanged)
    // The shared ADIF file both ways (MobileEngineSharedAdif.cpp): set, name,
    // known, pending, reading, status, statusKind.
    Q_PROPERTY(QVariantMap sharedAdif READ sharedAdif NOTIFY sharedAdifChanged)
    // Logger32 on the operator's PC: each logged QSO as an ADIF record over
    // TCP (MobileEngineLogger32.cpp).
    Q_PROPERTY(QVariantMap logger32 READ logger32 NOTIFY logger32Changed)
    // A logging program on the network (RUMlogNG, MacLoggerDX, Log4OM, N1MM+
    // ...): each logged QSO as WSJT-X's UDP messages (MobileEngineLoggerUdp.cpp).
    Q_PROPERTY(QVariantMap loggerUdp READ loggerUdp NOTIFY loggerUdpChanged)
    // An RF-KIT RF2K-S amplifier over its REST API (MobileEngineAmp.cpp):
    // set, address, on, control (commands allowed), state ("off",
    // "connecting", "connected", "failed"), error, target, pending (the
    // command waiting for the amplifier's answer: "operate", "standby",
    // "antenna N", "reset"), result / resultOk (the last command's outcome);
    // tune ("", "standby": asking for STANDBY, "carrier": the tune carrier
    // on), tuneLeft (s), tunePower (W);
    // once read: device, name, firmware, operate ("OPERATE" / "STANDBY"),
    // fwd, refl (W), swr, temp (°C), volts, amps, band, freq, status, tuner,
    // tunerSetup, iface, ifaceError, antenna, antennas, antennaList ({label,
    // type, number, state} each). A reading not in yet is absent.
    Q_PROPERTY(QVariantMap amp READ amp NOTIFY ampChanged)
    // An Elecraft KPA1500 read over its UDP server (MobileEngineKpa.cpp):
    // set, model ("KPA1500"), device, address, on, control, state, error,
    // target, pending ("operate", "standby", "ANT2", "atu in", "atu
    // bypass", "clear"), result / resultOk, tune ("" or "carrier"),
    // tuneLeft, tunePower as amp's; link / linkError (the TCP control link:
    // "off", "connecting", "connected", "failed"); once read: fwd, refl (W),
    // swr, drive (W in), temp (°C), volts, amps, band ("20 m"), antenna
    // ("ANT1"), atu ("INLINE" / "BYPASS"), tuner, tuning, operate
    // ("OPERATE" / "STANDBY" / "POWER OFF"), fault (its text and code),
    // firmware. A reading not in yet is absent.
    Q_PROPERTY(QVariantMap kpa READ kpa NOTIFY kpaChanged)
    // Elecraft's KPA500 and KAT500 over a raw TCP serial bridge
    // (MobileEngineElecraft.cpp). kpa500: set, model ("KPA500"), device,
    // address, on, control, state, error, target, pending ("operate",
    // "standby", "clear", "fan minimum N"), result / resultOk, busy (the
    // KAT500's tune holds it), bandTracking; once read: fwd, swr, refl (from
    // the two), temp, volts, amps, band, operate, fault, firmware, fanMin.
    // kat500: the same first fields, tune ("", "standby", "atu", "frequency",
    // "search", "carrier", "result"), tuneLeft, tunePower, busy; once read:
    // firmware, power, mode ("AUTO" / "MANUAL" / "BYPASS"), antenna (1-3),
    // bypassed, tuning, swr, bypassSwr, band, freq (kHz), ampKey, fault,
    // antennas (enabled on this band: true / false / null not read).
    Q_PROPERTY(QVariantMap kpa500 READ kpa500 NOTIFY kpa500Changed)
    // Roadmap 480 (Dan Weite): a KM3KM Mercury LUX on this computer's USB
    // serial port, experimental (MobileEngineLux.cpp); desktop only.
    Q_PROPERTY(QVariantMap lux READ lux NOTIFY luxChanged)
    Q_PROPERTY(bool hasLux READ hasLux NOTIFY luxChanged)
    Q_PROPERTY(QStringList luxPorts READ luxPorts NOTIFY luxChanged)
    Q_PROPERTY(bool serialSupported READ serialSupported CONSTANT)
    Q_PROPERTY(QVariantMap kat500 READ kat500 NOTIFY kat500Changed)
    // 4O3A's Power Genius XL and Tuner Genius XL, as the radio reports and
    // relays them and as the app reads them directly (MobileEngine4o3a.cpp).
    Q_PROPERTY(QVariantMap pgxl READ pgxl NOTIFY pgxlChanged)
    Q_PROPERTY(QVariantMap tgxl READ tgxl NOTIFY tgxlChanged)
    // Roadmap 496 (Larry Averbeck): the tuner's last SWR read in transmit,
    // for Tuner SWR in receive: {swr, age (min)}; empty until read on this
    // band in this session (the meter then says "not read yet").
    Q_PROPERTY(QVariantMap tunerSwrLast READ tunerSwrLast NOTIFY tunerSwrLastChanged)
    // 4O3A Antenna Genius (MobileEngine4o3a.cpp): read at the address set in
    // Radio Setup › Amp, its two radio ports' band and antennas.
    Q_PROPERTY(QVariantMap ag READ ag NOTIFY agChanged)
    // Roadmap 313: which devices are there, as bools that change only when
    // one comes, goes or starts / stops operating. A QML read of a device's
    // map (Engine.pgxl.present) turns the whole map into a JS object and
    // follows every reading (8 a second from a PGXL), on closed pages too.
    Q_PROPERTY(bool hasAmp READ hasAmp NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasKpa READ hasKpa NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasKpa500 READ hasKpa500 NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasKat500 READ hasKat500 NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasPgxl READ hasPgxl NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasTgxl READ hasTgxl NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool hasAg READ hasAg NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool agAddressSet READ agAddressSet NOTIFY deviceFlagsChanged)
    Q_PROPERTY(bool ampOperating READ ampOperating NOTIFY deviceFlagsChanged)
    // Roadmap 425: a club station's drive limit (Radio Setup › Amp).
    Q_PROPERTY(QVariantMap driveLimit READ driveLimit NOTIFY driveLimitChanged)
    Q_PROPERTY(QString pgxlAlert READ pgxlAlert NOTIFY deviceFlagsChanged)
    Q_PROPERTY(QString tgxlAlert READ tgxlAlert NOTIFY deviceFlagsChanged)
    // The amplifiers' and the KAT500's fault and interface error texts
    // ({amp: {fault, ifaceError}, kpa, kpa500, kat500}) for the spoken notices.
    Q_PROPERTY(QVariantMap deviceFaults READ deviceFaults NOTIFY deviceFlagsChanged)
    // APD (adaptive pre-distortion) on a radio that offers it (FLEX-8000,
    // Aurora; the radio's "apd configurable=1"): configurable, enabled,
    // equalizerActive, samplers [{ant, selected, available}] for ANT1, ANT2,
    // XVTA, XVTB, as the desktop's TX applet and Radio Setup › APD.
    Q_PROPERTY(QVariantMap apd READ apd NOTIFY apdChanged)
    Q_PROPERTY(bool memoriesWritable READ memoriesWritable NOTIFY memoriesChanged)
    // The radio's tracking notch filters (Flex TNF): {id, freq (MHz),
    // width (Hz), depth 1-3, permanent}; tnfEnabled is the global switch.
    Q_PROPERTY(QVariantList tnfs READ tnfs NOTIFY tnfsChanged)
    Q_PROPERTY(bool tnfEnabled READ tnfEnabled WRITE setTnfEnabled NOTIFY tnfsChanged)
    Q_PROPERTY(bool tnfAvailable READ tnfAvailable NOTIFY tnfsChanged)
    Q_PROPERTY(bool canAddTnf READ canAddTnf NOTIFY tnfsChanged)
    Q_PROPERTY(bool tnfHasDepth READ tnfHasDepth NOTIFY tnfsChanged)
    // Spots the radio holds (from every client, and from this app's DX
    // cluster connection): {index, call, freq (MHz), mode, comment, spotter,
    // color, background (#AARRGGBB, empty when it has none), source, park,
    // newPark, need (a needed DXCC with spotDxcc on: 2 a new one, 1 new on
    // needBand, 3 new there in needMode, 0 not needed or not known), needMode
    // (CW, PHONE or DATA), modeGuessed (needMode is by the frequency), needColor, plainColor (By my log,
    // in place of a source's colour; else empty), parkOutline (a needed one
    // keeps the park's colour around it), parkColor (a needed one in a park
    // not hunted: the strip at its foot), mark (issue 39: 1 worked, 2
    // confirmed on the band) with markColor, faint (its text and outline),
    // worked (as mark, for the words: 0 not worked, -1 say nothing), kind
    // (spotSourceKind), and with the LoTW mark on (issue 50) lotw ("recent",
    // "old", "none" or "home", the call's upload to LoTW; else empty) with
    // lotwDate and lotwHome, lotwMark (the corner) with lotwColor}; empty
    // while showSpots is off.
    Q_PROPERTY(QVariantList spots READ spots NOTIFY spotsChanged)
    Q_PROPERTY(bool showSpots READ showSpots WRITE setShowSpots NOTIFY spotsChanged)
    // Spot filters (remembered): modes "all", "cw", "phone" or "digital"
    // (the spot's mode, else its comment's, else an FT8 / FT4 frequency or
    // the band plan, as the spot alerts tell it) and the newest only, 0 (any)
    // or 5/15/30 minutes.
    Q_PROPERTY(QString spotModes READ spotModes WRITE setSpotModes NOTIFY spotsChanged)
    // Which spots the display shows by where they came from (roadmap 131):
    // "cluster" (a DX cluster's, source DXCluster), "pota", "wwff" and
    // "other" (SmartSDR's, another program's). showSpots is any of them.
    Q_PROPERTY(QStringList spotSources READ spotSources NOTIFY spotsChanged)
    // Roadmap 555 (issue 33): what the spots' colours tell: {on (By my log;
    // else By source), dxcc, dxccBand, dxccMode, other, worked, lotw, pota and wwff
    // (their colours, #rrggbb), potaOwn and wwffOwn (chosen, not the default), wait
    // (why the app cannot tell a needed DXCC now, empty when it can)}.
    Q_PROPERTY(QVariantMap spotDxcc READ spotDxcc NOTIFY spotDxccChanged)
    // Issue 50: the LoTW mark on a needed DXCC: {on (with By my log), days (no
    // upload for so many: 90, 180, 365 or 730), canUpdate, status (of ARRL's
    // list, in words)}.
    Q_PROPERTY(QVariantMap spotLotw READ spotLotw NOTIFY spotLotwChanged)
    // How many of the radio's spots each source has now (cluster, pota,
    // wwff, other), whatever is shown: a 0 tells a chosen source brings
    // nothing (the user, build 201's preview).
    Q_PROPERTY(QVariantMap spotCounts READ spotCounts NOTIFY spotsChanged)
    // Roadmap 561: the cluster's spots From leaves out while none passes.
    Q_PROPERTY(int spotsLeftOutByFrom READ spotsLeftOutByFrom NOTIFY spotsChanged)
    // Spots by the spotter's place (roadmap 132): anywhere, continent,
    // country (this station's, by the cty lookup of the spotter's call).
    Q_PROPERTY(QString spotFrom READ spotFrom WRITE setSpotFrom NOTIFY spotsChanged)
    // Spot alerts (132): {watch, dxcc (off / band / any), sound, notify,
    // from, ownPrefix, ownContinent, ownCountry, active}; and the alert shown
    // now: {call, mhz, mode, band, country, why, spotter, index, time,
    // more} (empty: none).
    Q_PROPERTY(QVariantMap spotAlertSettings READ spotAlertSettings NOTIFY spotAlertSettingsChanged)
    // OksaSDR Alert's rules (roadmap 563), as Setup › Alert shows them.
    Q_PROPERTY(QVariantList alertRules READ alertRules NOTIFY alertRulesChanged)
    Q_PROPERTY(QString alertStatus READ alertStatus NOTIFY alertStatusChanged)
    Q_PROPERTY(bool alertClosedPossible READ alertClosedPossible CONSTANT)
    Q_PROPERTY(bool alertClosedHere READ alertClosedHere CONSTANT)
    Q_PROPERTY(QVariantMap spotAlert READ spotAlert NOTIFY spotAlertChanged)
    // The alerts waiting behind the one shown, newest first (roadmap 172: a list to pick from).
    Q_PROPERTY(QVariantList spotAlertQueue READ spotAlertQueue NOTIFY spotAlertChanged)
    // Roadmap 136: RBN through the DX cluster, PSK Reporter's live feed and
    // Heard me (by band: who heard this station in the last half hour).
    Q_PROPERTY(QVariantMap spotFeeds READ spotFeeds NOTIFY spotFeedsChanged)
    Q_PROPERTY(QVariantList heardMe READ heardMe NOTIFY heardMeChanged)
    Q_PROPERTY(int spotMaxAgeMin READ spotMaxAgeMin WRITE setSpotMaxAgeMin NOTIFY spotsChanged)
    // DX cluster: {host, port, callsign (the radio's when not set),
    // callsignFromRadio, autoConnect, state off/connecting/connected, error}.
    Q_PROPERTY(QVariantMap dxCluster READ dxCluster NOTIFY dxClusterChanged)
    // The cluster connection in words (connected to which server as whom,
    // the spots so far and the latest one's time), as the logbook's and PSK
    // Reporter's status lines; kind "ok", "failed" or "" (on the way, off).
    // Its own signal: spots arrive often, and the server fields must not be
    // refreshed under the user's fingers each time.
    Q_PROPERTY(QString dxClusterStatus READ dxClusterStatus NOTIFY dxClusterStatusChanged)
    Q_PROPERTY(QString dxClusterStatusKind READ dxClusterStatusKind NOTIFY dxClusterStatusChanged)
    // The last spot sent from the Log tab (roadmap 67): sent, seen back on
    // the cluster, refused by it, or not seen back yet; empty two minutes
    // after the outcome.
    Q_PROPERTY(QString dxSpotStatus READ dxSpotStatus NOTIFY dxSpotStatusChanged)
    // The Log tab's My park, kept for the session (shared with Big buttons'
    // log and the POTA self-spot), and the self-spot's outcome (roadmap 67 b).
    Q_PROPERTY(QString mySig READ mySig WRITE setMySig NOTIFY myParkChanged)
    Q_PROPERTY(QString myRef READ myRef WRITE setMyRef NOTIFY myParkChanged)
    Q_PROPERTY(QString potaSpotStatus READ potaSpotStatus NOTIFY potaSpotChanged)
    Q_PROPERTY(bool potaSpotOk READ potaSpotOk NOTIFY potaSpotChanged)
    // POTA and WWFF activators' spots to the radio, read every minute
    // (roadmap 109): {pota, wwff (switched on), status, ok}.
    Q_PROPERTY(QVariantMap parkSpots READ parkSpots NOTIFY parkSpotsChanged)
    // The parks hunted (roadmap 274), in a line for Setup › Spots: how many,
    // and from where (pota.app's Hunter Log pasted, the log, the logbooks).
    Q_PROPERTY(QString huntedParksStatus READ huntedParksStatus NOTIFY huntedParksChanged)
    // Logging by voice (roadmap 79): idle, listening or recognizing, and
    // what the last listen gave (or why it could not).
    Q_PROPERTY(QString voiceInputState READ voiceInputState NOTIFY voiceInputChanged)
    Q_PROPERTY(QString voiceInputStatus READ voiceInputStatus NOTIFY voiceInputChanged)
    Q_PROPERTY(bool voiceInputOffered READ voiceInputOffered CONSTANT)
    Q_PROPERTY(QStringList agcModes READ agcModes CONSTANT)
    Q_PROPERTY(int stepHz READ stepHz NOTIFY stepChanged)
    // The slice's step list from the radio (Hz), for the step chooser.
    Q_PROPERTY(QList<int> stepList READ stepList NOTIFY stepChanged)
    Q_PROPERTY(bool ritOn READ ritOn WRITE setRitOn NOTIFY ritXitChanged)
    Q_PROPERTY(int ritHz READ ritHz WRITE setRitHz NOTIFY ritXitChanged)
    Q_PROPERTY(bool xitOn READ xitOn WRITE setXitOn NOTIFY ritXitChanged)
    Q_PROPERTY(int xitHz READ xitHz WRITE setXitHz NOTIFY ritXitChanged)
    Q_PROPERTY(bool squelchAvailable READ squelchAvailable NOTIFY modeChanged)
    Q_PROPERTY(bool squelchOn READ squelchOn WRITE setSquelchOn NOTIFY squelchChanged)
    Q_PROPERTY(int squelchLevel READ squelchLevel WRITE setSquelchLevel NOTIFY squelchChanged)
    Q_PROPERTY(QString rxAntenna READ rxAntenna WRITE setRxAntenna NOTIFY antennaChanged)
    Q_PROPERTY(QStringList rxAntennas READ rxAntennas NOTIFY antennaChanged)
    // Roadmap 50 (model C): the saved KiwiSDR receivers ({name, address}),
    // offered as KIWI:<name> in a slice's RX antenna list.
    Q_PROPERTY(QVariantList kiwiReceivers READ kiwiReceivers NOTIFY kiwiChanged)
    // Roadmap 413 (d): the operator's other FlexRadios ({name, address}),
    // offered as FLEX:<name> in the same list.
    Q_PROPERTY(QVariantList flexReceivers READ flexReceivers NOTIFY kiwiChanged)
    // Roadmap 413 (a), two radios at once (MobileEngineTwo.cpp): the other
    // radio's engine (null with one radio), the engine whose radio has TX
    // (this one with one radio), whether this is the second radio's, the
    // radio's name on slice buttons and displays, and the radios to choose from.
    Q_PROPERTY(QObject* other READ other NOTIFY otherChanged)
    Q_PROPERTY(QObject* txRadio READ txRadio NOTIFY txRadioChanged)
    Q_PROPERTY(bool txHere READ txHere NOTIFY txRadioChanged)
    Q_PROPERTY(bool second READ second CONSTANT)
    Q_PROPERTY(QString radioLabel READ radioLabel NOTIFY radioTitleChanged)
    Q_PROPERTY(QString radioModelText READ radioModelText NOTIFY radioTitleChanged)
    // The receiver playing on a slice now ("" none) and its state in words.
    Q_PROPERTY(QString kiwiActive READ kiwiActive NOTIFY kiwiChanged)
    Q_PROPERTY(QString kiwiStatus READ kiwiStatus NOTIFY kiwiChanged)
    // Roadmap 341 (Ian Gilchrist VK1HF): the sleep timer; minutes left, 0 off.
    Q_PROPERTY(int sleepLeft READ sleepLeft NOTIFY sleepChanged)
    Q_PROPERTY(QString txAntenna READ txAntenna WRITE setTxAntenna NOTIFY antennaChanged)
    Q_PROPERTY(QStringList txAntennas READ txAntennas NOTIFY antennaChanged)
    // Roadmap 564 (Stephen Mitchell K7CB): the user's own names for this
    // radio's antenna ports, {port: name}, and every port that can have one.
    // The radio is told nothing: its commands carry ANT1 and the rest.
    Q_PROPERTY(QVariantMap antennaNames READ antennaNames NOTIFY antennaNamesChanged)
    Q_PROPERTY(QStringList antennaPorts READ antennaPorts NOTIFY antennaPortsChanged)
    Q_PROPERTY(QVariantList slices READ slices NOTIFY slicesChanged)
    // The slices' ids in slices' order, changed only when a slice comes,
    // goes or is re-lettered: a Repeater keyed on it keeps its delegates
    // through tuning (slicesChanged comes with every frequency step).
    Q_PROPERTY(QVariantList sliceIds READ sliceIds NOTIFY sliceIdsChanged)
    // Every GUI client on the radio (multiFLEX), this app's marked: handle,
    // station, program, ours.
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    // A radio that takes one station at a time (multiFLEX off, or a
    // one-client licence over SmartLink) with another station on it: the
    // connect waits for an answer. Empty when none; else open, radio, wan and
    // clients [{handle, program, station}].
    Q_PROPERTY(QVariantMap stationConflict READ stationConflict NOTIFY stationConflictChanged)
    Q_PROPERTY(int activeSliceId READ activeSliceId NOTIFY slicesChanged)
    Q_PROPERTY(bool canAddSlice READ canAddSlice NOTIFY slicesChanged)
    // Split, as SmartSDR/AetherSDR: a TX slice beside the RX slice.
    Q_PROPERTY(bool splitActive READ splitActive NOTIFY slicesChanged)
    Q_PROPERTY(bool splitAvailable READ splitAvailable NOTIFY slicesChanged)
    // How split transmits: "slice" (a second slice, as SmartSDR) or "xit"
    // (this slice's XIT, as a Maestro user does it: no second slice, for a
    // radio whose slices other programs hold).
    Q_PROPERTY(QString splitMethod READ splitMethod WRITE setSplitMethod NOTIFY slicesChanged)
    Q_PROPERTY(bool canAddPanadapter READ canAddPanadapter NOTIFY slicesChanged)
    // This computer's speaker and microphone, chosen in Radio Setup › Audio
    // (the Linux build, roadmap 91 e; phones and tablets route audio
    // themselves). Each {id, name, current}; id "" is the system default.
    Q_PROPERTY(bool audioDevicesChoosable READ audioDevicesChoosable CONSTANT)
    Q_PROPERTY(QVariantList audioOutputs READ audioOutputs NOTIFY audioDevicesChanged)
    Q_PROPERTY(QVariantList audioInputs READ audioInputs NOTIFY audioDevicesChanged)
    // This client's panadapters. The app shows one; the others still stream.
    Q_PROPERTY(int panCount READ panCount NOTIFY slicesChanged)
    // Roadmap 269: several panadapters on a large screen, each in a view of
    // its own. panIds: this client's pans in the views' order (by the first
    // slice letter on each, A first; changed only when a pan comes, goes or
    // its slices are re-lettered). shownPanId: the pan in focus (the active
    // slice's), the one the main display, the bottom row, Band and the chips
    // act on. panViews: each pan's {id, centerMhz, bandwidthMhz, rfGain} for
    // the views not in focus (read only there). severalPanViews: set by the
    // tablet page while two or more views show. sideViews3D: how many of the
    // views not in focus may be 3D too (roadmap 602): all of them until this
    // device turned out too slow for that many. panSideBySide: two pans side by
    // side instead of over each other (Controls › View). panOneView: one view
    // even with several pans, as before (the user's choice, 2026-12-18:
    // foldables and large screens alike; the fit rule still applies).
    Q_PROPERTY(QStringList panIds READ panIds NOTIFY panIdsChanged)
    Q_PROPERTY(QString shownPanId READ shownPanId NOTIFY shownPanChanged)
    Q_PROPERTY(QVariantList panViews READ panViews NOTIFY panViewsChanged)
    Q_PROPERTY(bool severalPanViews READ severalPanViews WRITE setSeveralPanViews NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool spectrum3DShown READ spectrum3DShown NOTIFY displayLevelsChanged)
    Q_PROPERTY(int sideViews3D READ sideViews3D NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool panSideBySide READ panSideBySide WRITE setPanSideBySide NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool panOneView READ panOneView WRITE setPanOneView NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool cwMode READ cwMode NOTIFY modeChanged)
    // RTTY (Ben van Schoor): the radio's RTTY mode decoded on the device,
    // as the desktop does (RttyDecoder on the slice's receive audio).
    Q_PROPERTY(bool rttyMode READ rttyMode NOTIFY modeChanged)
    // RTTY received now: the radio's RTTY mode, or DIGL / DIGU chosen for
    // RTTY on the RTTY tab (rttyVia: "RTTY", "DIGL", "DIGU" or "").
    Q_PROPERTY(bool rttyActive READ rttyActive NOTIFY rttyDecoderChanged)
    Q_PROPERTY(bool rttyDecoderEnabled READ rttyDecoderEnabled WRITE setRttyDecoderEnabled NOTIFY rttyDecoderChanged)
    Q_PROPERTY(QString rttyDecodedText READ rttyDecodedText NOTIFY rttyDecoderChanged)
    Q_PROPERTY(QString rttyStrip READ rttyStrip NOTIFY rttyDecoderChanged)
    Q_PROPERTY(qint64 rttyStripStart READ rttyStripStart NOTIFY rttyDecoderChanged)
    // mark / shift (0 = the radio's), baud, reverse, and what is in use:
    // markHz / shiftHz, snr, locked.
    Q_PROPERTY(QVariantMap rtty READ rtty NOTIFY rttyDecoderChanged)
    // PSK31 / PSK63 on the Digi tab (G3PLX's BPSK, in DIGU as the standard
    // has it): the mode chosen ("RTTY", "PSK31", "PSK63"; the radio's RTTY
    // mode is always RTTY), whether PSK is received now (DIGU / DIGL, FT8 /
    // FT4 off), and its state: mode, baud, carrierHz (the audio frequency
    // set, a tap on a signal), trackedHz (where AFC holds it), carrierMhz
    // (its radio frequency), afc, quality (0-100), locked, via.
    Q_PROPERTY(QString textMode READ textMode NOTIFY rttyDecoderChanged)
    // Roadmap 327: SSTV, the Digi tab's fourth mode: the picture being
    // received ({active, running, receiving, modeId, modeName, vis, line,
    // lines, width, height, offsetHz, mhz, version, lock, lastFile}), the
    // pictures kept (newest first) and the modes.
    Q_PROPERTY(QVariantMap sstv READ sstv NOTIFY sstvChanged)
    Q_PROPERTY(QVariantList sstvGallery READ sstvGallery NOTIFY sstvGalleryChanged)
    Q_PROPERTY(QVariantList sstvModes READ sstvModes CONSTANT)
    // The eight Send slots ({name, url, file}), the mode they go in and the
    // text put on the picture; whether this device has a camera for them.
    Q_PROPERTY(QVariantList sstvSlots READ sstvSlots NOTIFY sstvChanged)
    Q_PROPERTY(QString sstvTxMode READ sstvTxMode WRITE setSstvTxMode NOTIFY sstvChanged)
    Q_PROPERTY(QString sstvTxText READ sstvTxText WRITE setSstvTxText NOTIFY sstvChanged)
    // Roadmap 405: a CW ID after the picture ("DE " and the call), its
    // speed and tone.
    Q_PROPERTY(bool sstvCwId READ sstvCwId WRITE setSstvCwId NOTIFY sstvChanged)
    Q_PROPERTY(int sstvCwIdWpm READ sstvCwIdWpm WRITE setSstvCwIdWpm NOTIFY sstvChanged)
    Q_PROPERTY(int sstvCwIdHz READ sstvCwIdHz WRITE setSstvCwIdHz NOTIFY sstvChanged)
    Q_PROPERTY(bool sstvCamera READ sstvCamera CONSTANT)
    Q_PROPERTY(bool pskActive READ pskActive NOTIFY rttyDecoderChanged)
    Q_PROPERTY(QVariantMap psk READ psk NOTIFY rttyDecoderChanged)
    // RTTY or PSK received now: what the macros and the text field send in.
    // Roadmap 468 (Ian Gilchrist VK1HF): JS8 (Normal, 15 s) on the Digi tab:
    // the band activity [{utc, freq, snr, text, from, tx}] newest last, the
    // calls heard [{call, snr, freq, age}] newest first, where it transmits
    // (Hz) and to whom ("" or @ALLCALL: everyone).
    Q_PROPERTY(QVariantList js8Lines READ js8Lines NOTIFY js8Changed)
    Q_PROPERTY(QVariantList js8Heard READ js8Heard NOTIFY js8Changed)
    Q_PROPERTY(int js8TxHz READ js8TxHz WRITE setJs8TxHz NOTIFY js8Changed)
    Q_PROPERTY(QString js8To READ js8To WRITE setJs8To NOTIFY js8Changed)
    Q_PROPERTY(bool js8Waiting READ js8Waiting NOTIFY js8Changed)
    Q_PROPERTY(bool textModeActive READ textModeActive NOTIFY rttyDecoderChanged)
    // The Digi tab's keyboard modes (RTTY, PSK31, PSK63): macros [{label,
    // text}] as the CW memories ({CALL}, {HIS}, {NAME}, {RST}, {GRID}), the
    // calls the received text holds (after DE, or twice), and whether text
    // is going out.
    Q_PROPERTY(QVariantList textMacros READ textMacros NOTIFY textMacrosChanged)
    Q_PROPERTY(QStringList textCalls READ textCalls NOTIFY textCallsChanged)
    Q_PROPERTY(bool textTransmitting READ textTransmitting NOTIFY textTxChanged)
    Q_PROPERTY(bool cwKeyAvailable READ cwKeyAvailable NOTIFY transmitStateChanged)
    Q_PROPERTY(bool cwxAvailable READ cwxAvailable NOTIFY transmitStateChanged)
    // Roadmap 411 (Ian Gilchrist VK1HF, as fldigi: "when characters are
    // actually sent, they change color"): the CW text in the radio's keyer
    // now (Send's and Live's, upper case, as typed; empty when it is done or
    // stopped) and how many of its characters the radio has keyed.
    Q_PROPERTY(QString cwxTxText READ cwxTxText NOTIFY cwxTxChanged)
    Q_PROPERTY(int cwxTxSent READ cwxTxSent NOTIFY cwxTxChanged)
    // The colours of the letters waiting and keyed, the operator's own
    // (Setup › Phone/CW; blue and red by default, Ian's wish).
    Q_PROPERTY(QString cwxQueuedColour READ cwxQueuedColour WRITE setCwxQueuedColour NOTIFY cwxColoursChanged)
    Q_PROPERTY(QString cwxSentColour READ cwxSentColour WRITE setCwxSentColour NOTIFY cwxColoursChanged)
    Q_PROPERTY(bool cwKeyDown READ cwKeyDown NOTIFY cwKeyDownChanged)
    // CW keying on the screen: a straight key (KEY) or paddles (dit, dah)
    // driving the app's iambic keyer (the desktop's IambicKeyer: mode,
    // speed and swapped paddles follow the radio's settings). Remembered.
    Q_PROPERTY(bool cwPaddles READ cwPaddles WRITE setCwPaddles NOTIFY cwChanged)
    // Paddles on a hardware keyboard: "ctrl" (left and right Ctrl, as USB
    // paddle adapters send; the default), "alt" (left and right Alt / Option,
    // for keyboards with no right Ctrl), "brackets" ([ and ]) or "off".
    // Remembered.
    Q_PROPERTY(QString cwKeyboardPaddles READ cwKeyboardPaddles WRITE setCwKeyboardPaddles NOTIFY cwChanged)
    // The radio's iambic mode (0 = A, 1 = B) and swapped paddles, which the
    // app's keyer follows. The radio's own iambic on/off (its key jack) is
    // left alone.
    // iOS: left and right Control / Option come from GameController, as Qt
    // cannot tell them apart there; the engine keys them itself.
    Q_PROPERTY(bool nativeKeyboardSides READ nativeKeyboardSides CONSTANT)
    // The CW keyboard paddles' left and right Control / Alt come from the
    // platform, not Qt's key events (iOS and Android, roadmap 354).
    Q_PROPERTY(bool nativePaddleSides READ nativePaddleSides CONSTANT)
    // The tablet page has the keyboard (no dialog, no text entry): only then
    // does Space from GameController key PTT (iOS). Set by OperatePage.
    Q_PROPERTY(bool keyboardOnPage READ keyboardOnPage WRITE setKeyboardOnPage NOTIFY keyboardOnPageChanged)
    // The Controls drawer has it: a Space already held to talk holds on
    // (roadmap 600), a new one keys nothing.
    Q_PROPERTY(bool keyboardInDrawer READ keyboardInDrawer WRITE setKeyboardInDrawer NOTIFY keyboardOnPageChanged)
    Q_PROPERTY(int cwIambicMode READ cwIambicMode WRITE setCwIambicMode NOTIFY cwChanged)
    Q_PROPERTY(bool cwSwapPaddles READ cwSwapPaddles WRITE setCwSwapPaddles NOTIFY cwChanged)
    Q_PROPERTY(int cwSpeed READ cwSpeed WRITE setCwSpeed NOTIFY cwChanged)
    // Roadmap 256 (Ian Gilchrist VK1HF, CQ QRS): Farnsworth for sent CW
    // text: the letters at Speed and the gaps for this overall speed (0 off,
    // or at Speed and above), made of spaces the radio times itself.
    Q_PROPERTY(int cwFarnsworthWpm READ cwFarnsworthWpm WRITE setCwFarnsworthWpm NOTIFY cwChanged)
    // Roadmap 252 (Sebastian Schumann DG5CST): a tap on a CW, RTTY or PSK
    // spot also sends the answer (true) or only tunes and sets the call.
    Q_PROPERTY(bool spotTapAnswers READ spotTapAnswers WRITE setSpotTapAnswers NOTIFY spotTapAnswersChanged)
    Q_PROPERTY(int cwPitch READ cwPitch WRITE setCwPitch NOTIFY cwChanged)
    Q_PROPERTY(bool cwBreakIn READ cwBreakIn WRITE setCwBreakIn NOTIFY cwChanged)
    // Roadmap 419 (Ian Gilchrist VK1HF): the radio's break-in delay, kept by
    // this device over speed changes (the radio sets its own floor on each).
    Q_PROPERTY(int cwBreakInDelay READ cwBreakInDelay WRITE setCwBreakInDelay NOTIFY cwChanged)
    // The radio's CW sidetone and its level (mon_gain_cw), apart from the
    // receive volume; the local sidetone plays at the same level.
    Q_PROPERTY(bool cwSidetone READ cwSidetone WRITE setCwSidetone NOTIFY cwChanged)
    Q_PROPERTY(int cwSidetoneGain READ cwSidetoneGain WRITE setCwSidetoneGain NOTIFY cwChanged)
    Q_PROPERTY(bool cwDecoderEnabled READ cwDecoderEnabled WRITE setCwDecoderEnabled NOTIFY cwDecoderChanged)
    // Decoder sensitivity 0-100 (the desktop's Sens): letters whose cost is at
    // or above 1 - 0.9 x sens/100 are not shown (band noise decodes as such).
    Q_PROPERTY(int cwDecoderSensitivity READ cwDecoderSensitivity WRITE setCwDecoderSensitivity NOTIFY cwDecoderChanged)
    // Tuning lock of the active slice (the radio's slice lock; SliceModel
    // refuses tuning while it is on). tuneBlocked fires on a refused tune.
    Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY lockedChanged)
    // The radio's quick record and playback on the active slice (SmartSDR's
    // REC / PLAY): playAvailable once something has been recorded.
    Q_PROPERTY(bool recordOn READ recordOn NOTIFY recordPlayChanged)
    Q_PROPERTY(bool playOn READ playOn NOTIFY recordPlayChanged)
    Q_PROPERTY(bool playAvailable READ playAvailable NOTIFY recordPlayChanged)
    // Roadmap 454 (the user: as SmartSDR and AetherSDR; AetherSDR's PLAY
    // menu "TX Playback"): the radio's recording sent on the air, keyed for
    // it and unkeyed at its end, the microphone silent meanwhile.
    Q_PROPERTY(bool txPlaybackOn READ txPlaybackOn NOTIFY recordPlayChanged)
    // The radio's profiles (as SmartSDR/AetherSDR): global (band, pans,
    // slices…), transmit and mic. Type is "global", "transmit" or "mic".
    Q_PROPERTY(QStringList globalProfiles READ globalProfiles NOTIFY profilesChanged)
    Q_PROPERTY(QString activeGlobalProfile READ activeGlobalProfile NOTIFY profilesChanged)
    Q_PROPERTY(QStringList txProfiles READ txProfiles NOTIFY profilesChanged)
    Q_PROPERTY(QString activeTxProfile READ activeTxProfile NOTIFY profilesChanged)
    Q_PROPERTY(QStringList micProfiles READ micProfiles NOTIFY profilesChanged)
    // Named app setups (Larry Averbeck W9FLA, roadmap 17): the app's own
    // settings under a name, switched on the Prof tab, exported as a file
    // and imported on another device. The last one used, "" when none.
    Q_PROPERTY(QStringList appSetups READ appSetups NOTIFY appSetupsChanged)
    Q_PROPERTY(QString activeAppSetup READ activeAppSetup NOTIFY appSetupsChanged)
    Q_PROPERTY(QString activeMicProfile READ activeMicProfile NOTIFY profilesChanged)
    // Roadmap 380 (Joe N9VX, 356): the radio's own profile auto-save, which
    // writes every change into the TX and Mic profiles in use.
    Q_PROPERTY(bool profileAutoSave READ profileAutoSave WRITE setProfileAutoSave NOTIFY profilesChanged)
    // TX audio passband (radio: transmit filter_low/filter_high).
    Q_PROPERTY(int txFilterLow READ txFilterLow WRITE setTxFilterLow NOTIFY txFilterChanged)
    Q_PROPERTY(int txFilterHigh READ txFilterHigh WRITE setTxFilterHigh NOTIFY txFilterChanged)
    // Radio's 8-band RX/TX equalizer (63 Hz … 8 kHz, −10…+10 dB).
    Q_PROPERTY(QStringList eqBandLabels READ eqBandLabels CONSTANT)
    Q_PROPERTY(bool eqTxEnabled READ eqTxEnabled NOTIFY eqChanged)
    Q_PROPERTY(bool eqRxEnabled READ eqRxEnabled NOTIFY eqChanged)
    Q_PROPERTY(QVariantList eqTxBands READ eqTxBands NOTIFY eqChanged)
    Q_PROPERTY(QVariantList eqRxBands READ eqRxBands NOTIFY eqChanged)
    // CW memories (nine, remembered): sent through CWX; {CALL} becomes the
    // radio's callsign.
    Q_PROPERTY(QStringList cwMemories READ cwMemories NOTIFY cwMemoriesChanged)
    // Roadmap 8 (Sebastian Schumann DG5CST): the contest serial number the
    // CW memories' {NR} sends, on or off, and the next one; a logged CW QSO
    // keeps it as STX and takes the next.
    Q_PROPERTY(bool cwSerialOn READ cwSerialOn WRITE setCwSerialOn NOTIFY cwSerialChanged)
    // Roadmap 334 A: contest mode (Setup › Logging › Contest): the contest's
    // name (Cabrillo CONTEST / ADIF CONTEST_ID), the exchange sent ({NR} the
    // serial number) and whether a dupe counts per band or per band and mode.
    Q_PROPERTY(bool contestOn READ contestOn WRITE setContestOn NOTIFY contestChanged)
    Q_PROPERTY(QString contestName READ contestName WRITE setContestName NOTIFY contestChanged)
    Q_PROPERTY(QString contestExchange READ contestExchange WRITE setContestExchange NOTIFY contestChanged)
    Q_PROPERTY(QString contestExchangeText READ contestExchangeText NOTIFY contestChanged)
    Q_PROPERTY(bool contestDupePerMode READ contestDupePerMode WRITE setContestDupePerMode NOTIFY contestChanged)
    // Whether the exchange holds a report (59 / 599): No for CWT, Field Day.
    Q_PROPERTY(bool contestReport READ contestReport WRITE setContestReport NOTIFY contestChanged)
    Q_PROPERTY(int cwSerialNext READ cwSerialNext WRITE setCwSerialNext NOTIFY cwSerialChanged)
    Q_PROPERTY(QString cwSerialText READ cwSerialText NOTIFY cwSerialChanged)
    // Display levels (remembered, client-side like the desktop's SW auto
    // black): the waterfall's black level and colour gain shift and stretch
    // the auto-tracked range (Auto off freezes it); the trace is auto-ranged
    // or set by reference level (top) and range.
    Q_PROPERTY(bool wfAutoLevel READ wfAutoLevel WRITE setWfAutoLevel NOTIFY displayLevelsChanged)
    // The display's corner buttons mirrored for a right hand (Larry
    // Averbeck): zoom, Band and B/S at the right, + Slice / + Pan at the left.
    Q_PROPERTY(bool displayButtonsRight READ displayButtonsRight WRITE setDisplayButtonsRight NOTIFY displayLevelsChanged)
    // Distances in miles instead of kilometres (roadmap 361, Sloan Davis):
    // FT8 / FT4 decodes, FreeDV Reporter, the Log tab's call card, Spots.
    // Until chosen in Setup › App, by the device's region (the US: miles).
    Q_PROPERTY(bool distanceMiles READ distanceMiles WRITE setDistanceMiles NOTIFY displayLevelsChanged)
    // The mouse wheel's tuning the other way round (roadmap 360, Joe N9VX's
    // trackball: clockwise tuned down); zoom with Ctrl / Cmd as it was.
    Q_PROPERTY(bool wheelReversed READ wheelReversed WRITE setWheelReversed NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool centreLock READ centreLock WRITE setCentreLock NOTIFY displayLevelsChanged)
    // Where a phone's PTT sits (roadmap 191, Antonio Ferrulli IZ7LDG: a big
    // phone in the left hand does not reach PTT at the right): "right" as
    // it has always been, "left" with the bottom row mirrored, "wide" across
    // the page upright with Controls and Macros in a row above it.
    Q_PROPERTY(QString pttPlace READ pttPlace WRITE setPttPlace NOTIFY displayLevelsChanged)
    Q_PROPERTY(int wfBlackLevel READ wfBlackLevel WRITE setWfBlackLevel NOTIFY displayLevelsChanged)
    Q_PROPERTY(int wfColorGain READ wfColorGain WRITE setWfColorGain NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool traceAutoRange READ traceAutoRange WRITE setTraceAutoRange NOTIFY displayLevelsChanged)
    Q_PROPERTY(int traceRefDbm READ traceRefDbm WRITE setTraceRefDbm NOTIFY displayLevelsChanged)
    Q_PROPERTY(int traceRangeDb READ traceRangeDb WRITE setTraceRangeDb NOTIFY displayLevelsChanged)
    // 3D stacked trace (the desktop's 3DSS, CPU-drawn) in place of the
    // 2D waterfall.
    Q_PROPERTY(bool spectrum3D READ spectrum3D WRITE setSpectrum3D NOTIFY displayLevelsChanged)
    // The noise floor as its own dashed line with its dBm (roadmap 48, as
    // Thetis's "Show noise floor on panadapter"); off by default.
    Q_PROPERTY(bool noiseFloorLine READ noiseFloorLine WRITE setNoiseFloorLine NOTIFY displayLevelsChanged)
    // The spectrum trace's colour (roadmap 163, Larry Averbeck W9FLA): an
    // index into traceColors(), 0 the desktop's blue.
    Q_PROPERTY(int traceColorIndex READ traceColorIndex WRITE setTraceColorIndex NOTIFY displayLevelsChanged)
    Q_PROPERTY(QColor traceColor READ traceColor NOTIFY displayLevelsChanged)
    // Roadmap 163: the picture behind the spectrum (a file URL, "" none) and
    // how much it is dimmed (0-90 %).
    Q_PROPERTY(QString displayPicture READ displayPicture NOTIFY displayPictureChanged)
    Q_PROPERTY(int displayPictureDim READ displayPictureDim WRITE setDisplayPictureDim NOTIFY displayLevelsChanged)
    // The noise floor the line shows: the averaged FFT frame's noise
    // estimate (the one Auto AGC-T reads), not the display's auto-level
    // anchor, which sits a few dB under the noise.
    Q_PROPERTY(double noiseFloorEstimateDbm READ noiseFloorEstimateDbm NOTIFY noiseFloorEstimateChanged)
    // The spectrum's share of the display in percent (the desktop's
    // draggable divider, 10-90); 0 is automatic. Remembered.
    Q_PROPERTY(int spectrumSplit READ spectrumSplit WRITE setSpectrumSplit NOTIFY displayLevelsChanged)
    Q_PROPERTY(int spectrum3DFloorDepth READ spectrum3DFloorDepth WRITE setSpectrum3DFloorDepth NOTIFY displayLevelsChanged)
    Q_PROPERTY(int spectrum3DGain READ spectrum3DGain WRITE setSpectrum3DGain NOTIFY displayLevelsChanged)
    Q_PROPERTY(int spectrum3DSmoothing READ spectrum3DSmoothing WRITE setSpectrum3DSmoothing NOTIFY displayLevelsChanged)
    // FFT Smooth and De-comb (roadmap 22, the desktop's Display panel): the
    // 2D trace only, display only. Smooth: each point the linear-power mean
    // of its neighbours within N logical px (0 off); De-comb: an SSB voice's
    // comb of pitch harmonics up to N Hz apart drawn as its envelope (0 off).
    Q_PROPERTY(int fftSmoothing READ fftSmoothing WRITE setFftSmoothing NOTIFY displayLevelsChanged)
    Q_PROPERTY(int fftDecombHz READ fftDecombHz WRITE setFftDecombHz NOTIFY displayLevelsChanged)
    // Each meter's style, remembered: "analog" (arc and needle, also while
    // transmitting), "bar" (one bar) or "two" (two bars, one over the
    // other, each with its own receive and transmit choice: three or four
    // readings at once) or "analog2" (the same two readings as two analog
    // faces side by side where the width allows, else two bars), "analog3"
    // and "analog4", "bars3" and "bars4" (three and four of them), or "all"
    // (roadmap 582: one face with every scale, the needle on the chosen
    // reading).
    // analogMeters sets both to analog or bar (true only when both are
    // analog).
    Q_PROPERTY(QString meterStyleLeft READ meterStyleLeft NOTIFY displayLevelsChanged)
    Q_PROPERTY(QString meterStyleRight READ meterStyleRight NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool analogMeters READ analogMeters WRITE setAnalogMeters NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool analogLeft READ analogLeft NOTIFY displayLevelsChanged)
    // Both meters' peak hold, as the desktop S meter's decay choice:
    // 0 off, 1 fast, 2 medium (the default), 3 slow. Remembered.
    Q_PROPERTY(int meterPeakHold READ meterPeakHold WRITE setMeterPeakHold NOTIFY displayLevelsChanged)
    Q_PROPERTY(bool analogRight READ analogRight NOTIFY displayLevelsChanged)
    // Sections shown, one under another, in the pinned iPad control panel
    // (as AetherSDR's applet buttons), remembered.
    Q_PROPERTY(QStringList pinnedSections READ pinnedSections WRITE setPinnedSections NOTIFY displayLevelsChanged)
    Q_PROPERTY(QString cwDecodedText READ cwDecodedText NOTIFY cwDecoderChanged)
    // The decoded CW for the strip over the waterfall: whitespace runs as
    // one space; cwStripStart is its first character's place in the whole
    // stream, so lines break at the same characters as text is dropped.
    Q_PROPERTY(QString cwStrip READ cwStrip NOTIFY cwDecoderChanged)
    // The station being worked: the Log tab's Call field, which the CW tab
    // sets too (a heard call); CW memories send it for {HIS}.
    Q_PROPERTY(QString workedCall READ workedCall WRITE setWorkedCall NOTIFY workedCallChanged)
    Q_PROPERTY(qint64 cwStripStart READ cwStripStart NOTIFY cwDecoderChanged)
    Q_PROPERTY(QString cwDecoderStats READ cwDecoderStats NOTIFY cwDecoderChanged)
    // Callsigns in the decoded CW (after DE, or heard twice), newest first,
    // at most three: the Log tab offers them for its Call field.
    // Roadmap 328: the calls from the text's last part, worked out at most
    // twice a second and signalled only when they change (they were parsed
    // from the whole 2000 characters for every letter, three times over:
    // a Tab A9's GUI thread climbed to 99 % in a quarter of an hour).
    Q_PROPERTY(QStringList cwCalls READ cwCalls NOTIFY cwCallsChanged)
    // The CW tab's text box shows the last part only (a 2000-character
    // wrapped, left-elided label laid out again for every letter).
    Q_PROPERTY(QString cwDecodedTail READ cwDecodedTail NOTIFY cwDecoderChanged)
    Q_PROPERTY(int rfPower READ rfPower WRITE setRfPower NOTIFY rfPowerChanged)
    // This device's microphone gain in dB (-20 .. +30), applied before the
    // audio is sent: the radio has no gain stage for its PC input, so its
    // mic level does nothing to this microphone.
    Q_PROPERTY(double micGainDb READ micGainDb WRITE setMicGainDb NOTIFY micGainChanged)
    Q_PROPERTY(double micLevelDbfs READ micLevelDbfs NOTIFY txMetersChanged)
    Q_PROPERTY(double micPeakDbfs READ micPeakDbfs NOTIFY txMetersChanged)
    // Whether the Mic level reads now: the radio meters a mic on its own
    // jacks all the time; this device's microphone is measured here, while
    // it is sent (on the air).
    Q_PROPERTY(bool micMeterLive READ micMeterLive NOTIFY txFlagsChanged)
    // This device's microphone processing before it is sent (AetherSDR's
    // client-side TX chain): gateOn, gateThreshold (dB), eqOn, lowCut (Hz,
    // 0 = off), bass, presence (dB), compOn, compThreshold, compRatio,
    // compMakeup. compReductionDb: the compressor's gain reduction now (<= 0).
    Q_PROPERTY(QVariantMap txChain READ txChain NOTIFY txChainChanged)
    Q_PROPERTY(double compReductionDb READ compReductionDb NOTIFY txMetersChanged)
    Q_PROPERTY(double forwardPowerW READ forwardPowerW NOTIFY txMetersChanged)
    // The power the radio is rated for, for the Power meter's scale (Sloan
    // Davis: on an Aurora it turned red past 100 W): the radio's
    // max_power_level, 500 W for an Aurora (AU-), whose max_power_level
    // reports only the exciter's 100 W, as the desktop's gauge (#484).
    Q_PROPERTY(int ratedPowerW READ ratedPowerW NOTIFY ratedPowerChanged)
    Q_PROPERTY(double swr READ swr NOTIFY txMetersChanged)
    Q_PROPERTY(bool swrValid READ swrValid NOTIFY txMetersChanged)
    Q_PROPERTY(bool radioTransmitting READ radioTransmitting NOTIFY txFlagsChanged)
    // The radio's RF power setting is a percentage, not watts: an Aurora
    // (AU-510 / AU-520, a 500 W PA) where 29 gives about 145 W.
    // Changes at the connect and when the radio's info names its model
    // (roadmap 406: the previous radio's model stayed until a refresh).
    Q_PROPERTY(bool rfPowerIsPercent READ rfPowerIsPercent NOTIFY rfPowerUnitChanged)
    Q_PROPERTY(double compressionDb READ compressionDb NOTIFY txMetersChanged)
    Q_PROPERTY(double alcDbfs READ alcDbfs NOTIFY txMetersChanged)
    Q_PROPERTY(bool alcAvailable READ alcAvailable NOTIFY txMetersChanged)
    Q_PROPERTY(double paTempC READ paTempC NOTIFY txMetersChanged)
    Q_PROPERTY(bool hasPaTemp READ hasPaTemp NOTIFY txMetersChanged)
    Q_PROPERTY(double supplyVolts READ supplyVolts NOTIFY txMetersChanged)
    Q_PROPERTY(bool hasSupplyVolts READ hasSupplyVolts NOTIFY txMetersChanged)
    // The radio's main fan (roadmap 213): whether the radio reports it (the
    // meters then offer it), its speed, the top of the scale shown for it
    // (2000 RPM, growing when the fan runs faster), and whether a reading has
    // come.
    Q_PROPERTY(bool hasMainFan READ hasMainFan NOTIFY meterSelectionChanged)
    Q_PROPERTY(double mainFanRpm READ mainFanRpm NOTIFY txMetersChanged)
    Q_PROPERTY(double mainFanMaxRpm READ mainFanMaxRpm NOTIFY txMetersChanged)
    Q_PROPERTY(bool mainFanLive READ mainFanLive NOTIFY txMetersChanged)
    Q_PROPERTY(QStringList meterKinds READ meterKinds CONSTANT)
    Q_PROPERTY(QString meterLeft READ meterLeft WRITE setMeterLeft NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight READ meterRight WRITE setMeterRight NOTIFY meterSelectionChanged)
    // While transmitting the faces show their own TX choices (default SWR and
    // Power), so receive keeps S while transmit shows SWR.
    Q_PROPERTY(QString meterLeftTx READ meterLeftTx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRightTx READ meterRightTx NOTIFY meterSelectionChanged)
    // The lower bars of the two-bar style, receive and transmit: with two
    // bars at the left, Power, SWR and Mic all show (asked by VA3MW).
    Q_PROPERTY(QString meterLeft2 READ meterLeft2 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterLeft2Tx READ meterLeft2Tx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight2 READ meterRight2 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight2Tx READ meterRight2Tx NOTIFY meterSelectionChanged)
    // Roadmap 424: the third and fourth meter at each end (3 / 4 analog,
    // 3 / 4 bars), each with its own receive and transmit reading.
    Q_PROPERTY(QString meterLeft3 READ meterLeft3 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterLeft3Tx READ meterLeft3Tx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterLeft4 READ meterLeft4 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterLeft4Tx READ meterLeft4Tx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight3 READ meterRight3 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight3Tx READ meterRight3Tx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight4 READ meterRight4 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterRight4Tx READ meterRight4Tx NOTIFY meterSelectionChanged)
    // Big buttons' two bars (roadmap 58), their own choices: S and the
    // supply voltage in receive, power and SWR in transmit.
    Q_PROPERTY(QString meterBig1 READ meterBig1 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterBig1Tx READ meterBig1Tx NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterBig2 READ meterBig2 NOTIFY meterSelectionChanged)
    Q_PROPERTY(QString meterBig2Tx READ meterBig2Tx NOTIFY meterSelectionChanged)
    // Development (--preview-tx): the meters as while transmitting, nothing
    // keyed (screenshots of the transmit layout).
    Q_PROPERTY(bool previewTx MEMBER m_previewTx NOTIFY meterSelectionChanged)
    Q_PROPERTY(bool tuning READ tuning NOTIFY tuneStateChanged)
    Q_PROPERTY(bool tuneAvailable READ tuneAvailable NOTIFY tuneStateChanged)
    Q_PROPERTY(int tunePower READ tunePower WRITE setTunePower NOTIFY tuneStateChanged)
    Q_PROPERTY(bool hasTuner READ hasTuner NOTIFY atuChanged)
    Q_PROPERTY(bool hasTunerMemories READ hasTunerMemories NOTIFY atuChanged)
    Q_PROPERTY(QString atuStatusText READ atuStatusText NOTIFY atuChanged)
    Q_PROPERTY(bool atuTuned READ atuTuned NOTIFY atuChanged)
    Q_PROPERTY(bool atuMemories READ atuMemories WRITE setAtuMemories NOTIFY atuChanged)
    Q_PROPERTY(bool procEnabled READ procEnabled WRITE setProcEnabled NOTIFY txAudioChanged)
    // Phone transmit extras, as the desktop's Phone applet: voxOn, voxLevel,
    // voxDelay, dexpOn, dexpLevel, amCarrier (levels 0-100).
    Q_PROPERTY(QVariantMap phone READ phone NOTIFY phoneChanged)
    Q_PROPERTY(QVariantMap panDisplay READ panDisplay NOTIFY panDisplayChanged)
    // The radio's voice keyer (DVK): 12 slots of up to 10 s, kept in the
    // radio. Each: id, name, seconds (0 = empty).
    Q_PROPERTY(QVariantList dvkSlots READ dvkSlots NOTIFY dvkChanged)
    // Roadmap 450 (Joe Word; the user's B, 2026-12-20): the eSSB recorder.
    // Four slots A-D ({index, letter, name, seconds, has}); Rec records the
    // eSSB chain's output (and the microphone before it) into the target
    // slot without transmitting; a slot plays on this device as recorded
    // or, with essbPlayCurrent, its speech through the chain as set now.
    Q_PROPERTY(QVariantList essbSlots READ essbSlots NOTIFY essbRecorderChanged)
    Q_PROPERTY(bool essbRecording READ essbRecording NOTIFY essbRecorderChanged)
    Q_PROPERTY(int essbTarget READ essbTarget NOTIFY essbRecorderChanged)
    Q_PROPERTY(int essbPlaying READ essbPlaying NOTIFY essbRecorderChanged)
    Q_PROPERTY(bool essbPlayCurrent READ essbPlayCurrent WRITE setEssbPlayCurrent NOTIFY essbRecorderChanged)
    // Roadmap 462: with the radio's own microphone, Rec records what the
    // radio transmits (its quick record while keyed at 0 W, then its
    // playback saved here); essbRadioSaving while that playback is saved.
    Q_PROPERTY(bool essbRadioSource READ essbRadioSource NOTIFY essbRadioSourceChanged)
    // Roadmap 490 (Joe Word N9VX, the user): Rec with the radio's microphone
    // keys at 0 W (at first) or at the RF power set (into a dummy load).
    Q_PROPERTY(bool essbRecZeroW READ essbRecZeroW WRITE setEssbRecZeroW NOTIFY essbRecorderChanged)
    Q_PROPERTY(bool essbRadioSaving READ essbRadioSaving NOTIFY essbRecorderChanged)
    // Roadmap 489 (Joe Word N9VX): recordings saved from A-D under their
    // names, kept on this device: [{id, name, date, seconds}], newest first;
    // the one playing ("" none).
    Q_PROPERTY(QVariantList essbSaved READ essbSaved NOTIFY essbRecorderChanged)
    // Roadmap 509: the receive recordings kept on this device (MobileEngineRxRec.cpp).
    Q_PROPERTY(bool rxRecKeepCopy READ rxRecKeepCopy WRITE setRxRecKeepCopy NOTIFY rxRecChanged)
    Q_PROPERTY(QVariantList rxRecordings READ rxRecordings NOTIFY rxRecChanged)
    Q_PROPERTY(QString rxRecPlaying READ rxRecPlaying NOTIFY rxRecChanged)
    Q_PROPERTY(bool rxRecCopying READ rxRecCopying NOTIFY rxRecChanged)
    Q_PROPERTY(QString essbSavedPlaying READ essbSavedPlaying NOTIFY essbRecorderChanged)
    // "idle", "recording", "preview", "playback", "unavailable".
    Q_PROPERTY(QString dvkState READ dvkState NOTIFY dvkChanged)
    Q_PROPERTY(int dvkActiveId READ dvkActiveId NOTIFY dvkChanged)
    // True: the radio's DVK (licensed); false: the app's own voice macros,
    // recorded and kept on this device and played into the TX audio.
    Q_PROPERTY(bool dvkOnRadio READ dvkOnRadio NOTIFY dvkChanged)
    // Macros panel › Repeat (Robin Bishop, roadmap 33): a voice keyer slot or
    // a CW memory sent again every macroRepeatGap seconds after it ends,
    // until PTT, KEY, Stop, any key, another slot or the switch. The switch
    // starts off at every launch and goes off on disconnect; the gap is kept.
    Q_PROPERTY(bool macroRepeat READ macroRepeat WRITE setMacroRepeat NOTIFY macroRepeatChanged)
    Q_PROPERTY(int macroRepeatGap READ macroRepeatGap WRITE setMacroRepeatGap NOTIFY macroRepeatChanged)
    // The slot repeating ("F2" voice, "M3" CW), "" when none.
    Q_PROPERTY(QString macroRepeatSlot READ macroRepeatSlot NOTIFY macroRepeatChanged)
    // When the next send is due (ms since the epoch, Date.now()), 0 while
    // the slot is being sent or nothing repeats.
    Q_PROPERTY(double macroRepeatDueAt READ macroRepeatDueAt NOTIFY macroRepeatChanged)
    Q_PROPERTY(int procLevel READ procLevel WRITE setProcLevel NOTIFY txAudioChanged)
    Q_PROPERTY(int procLevelMax READ procLevelMax NOTIFY txAudioChanged)
    Q_PROPERTY(bool monitor READ monitor WRITE setMonitor NOTIFY txAudioChanged)
    // The radio's DAX transmit audio (dax=1): a computer program's audio is
    // sent instead of the microphone.
    Q_PROPERTY(bool dax READ dax WRITE setDax NOTIFY txAudioChanged)
    Q_PROPERTY(int monitorGain READ monitorGain WRITE setMonitorGain NOTIFY txAudioChanged)
    Q_PROPERTY(int radioMicLevel READ radioMicLevel WRITE setRadioMicLevel NOTIFY txAudioChanged)

public:
    explicit MobileEngine(QObject* parent = nullptr);
    // Roadmap 413 (a): the engine of a second radio, beside the first one's
    // (MobileEngineTwo.cpp). What belongs to the app and not to a radio (the
    // log, the controllers, the alerts, the cluster) stays with the first.
    MobileEngine(MobileEngine* first, QObject* parent);
    void setPeer(MobileEngine* peer);
    ~MobileEngine() override;

    // The instance main() constructed; QML's Engine singleton resolves to it.
    static MobileEngine* instance();

    RadioListModel* radios() { return &m_radios; }
    QString connectionState() const { return m_connectionState; }
    bool displayActive() const { return m_displayActive; }
    QString lastError() const { return m_lastError; }
    QString disconnectCause() const { return m_disconnectCause; }
    QString callsign() const;
    QString bandPlan() const;
    void setBandPlan(const QString& name);
    QString buttonStyle() const;
    QString theme() const;
    bool lightTheme() const;
    // The render tool: the device's appearance as 1 light, 2 dark, 0 Qt's own.
    void setTestSystemScheme(int scheme);
    QString textSize() const;
    void setTextSize(const QString& size);
    double textScale() const;
    double systemTextScaleValue() const { return m_systemTextScale; }
    void setButtonStyle(const QString& style);
    void setTheme(const QString& theme);
    bool realLook() const;
    void setRealLook(bool on);
    bool pttToggle() const;
    static constexpr int kPttTailMs = 200;      // OH6OKSA's choice, 2026-12-28
    static constexpr int kPttTailMaxMs = 1000;  // and 2027-01-02
    int pttTailMs() const;
    int pttTailNowMs() const;
    void setPttTailMs(int ms);
    void setPttToggle(bool on);
    bool pttLatched() const { return m_pttLatched; }
    int pttLimitS() const;
    bool pttLimitFromRadio() const;
    // Toggle-mode PTT: keys when not transmitting, unkeys when it is.
    Q_INVOKABLE void togglePtt();
    // Roadmap 455 (the user's Maestro C layout, as the Maestro's user guide,
    // chapter 33, has its controls): slices A and B by letter.
    // The state for the Maestro blocks ({A: {...}, B: {...}, bank, keys, ...}).
    Q_INVOKABLE QVariantMap maestroState() const;
    // A slice's own knob by its letter (the Maestro's VFO B; 412's MIDI rule).
    Q_INVOKABLE void tuneSliceSteps(const QString& letter, int steps) { midiTuneSlice(letter, steps); }
    // A knob turned: WHAT af, agc (squelch in FM), low, high, shift, width,
    // mic (CW speed in CW), power; STEPS detents, clockwise positive.
    Q_INVOKABLE void maestroKnob(const QString& letter, const QString& what, int steps);
    // A knob pressed: af (solo; HOLD mute), filter (the next preset; HOLD
    // low / high <-> centre / width), tx (the TX tab), vfo (Menu / Clr).
    Q_INVOKABLE void maestroPress(const QString& letter, const QString& what, bool hold);
    // A key: rx, tx, ab (HOLD A<>B), step, lock, mox, tune, atu, f (INDEX
    // 0-2 of the bank shown; HOLD switches F1-F3 / F4-F6).
    Q_INVOKABLE void maestroKey(const QString& key, const QString& letter, bool hold, int index = 0);
    // The functions an F key can take (the MIDI map's buttons and switches):
    // {id, name, category}.
    Q_INVOKABLE QVariantList maestroFunctions() const;
    // Key 0-5 the Maestro's F1-F6, 6 and 7 the KX3's PF1 and PF2.
    Q_INVOKABLE void setMaestroFunction(int key, const QString& id);
    Q_INVOKABLE QString functionKeyId(int key) const;
    // Roadmap 558: the KX3 layout's keys (MobileEngineKx3.cpp): KEY tapped or
    // held; and what of theirs is on.
    Q_INVOKABLE void kx3Key(const QString& key, bool hold);
    Q_INVOKABLE QVariantMap kx3State() const;
    int pttKey() const;
    QString pttKeyName() const;
    bool pttKeyLearning() const;
    bool spaceIsPtt() const { return m_spaceIsPtt; }
    bool letterKeysTx() const { return m_letterKeysTx; }
    // Android 15 and later draw an app targeting them under the status and
    // navigation bars whatever it asks. Qt 6.12.0 left the window there, and
    // the page sits inside by Qt's safe areas; Qt 6.12.1 lays the window
    // inside the bars instead (QtRootLayout insets its content), which left
    // the bars' strips showing the activity's white background and put the
    // page wrong on a turned phone (the user's OnePlus, the preview of beta
    // 135), unless the window asks for the expanded client area. Older
    // Android versions and the other platforms stay as they were.
    bool windowUnderBars() const;
    void setLetterKeysTx(bool on);
    void setSpaceIsPtt(bool on);
    // Whether a Space pressed with these keyboard modifiers (Qt's, as the key
    // event has them) is held back from PTT: with Control and Option (Alt)
    // together, VoiceOver's own keys for "press this", or with Command (the
    // Meta key elsewhere), the system's. A paddle key alone (CW paddles on
    // the Control or the Option keys) holds nothing back.
    Q_INVOKABLE bool spaceHeldBack(int modifiers) const;
    // The same for either way Qt hands the keys on: on Apple's systems
    // Command reads as Control and Control as Meta.
    static bool spaceHeldBackWith(int modifiers, bool appleKeys);
    // A Space that was not PTT, for the log (the first few): switched off,
    // or held back by the keys pressed with it.
    Q_INVOKABLE void noteSpaceNotPtt(bool switchedOff);
    // A test's side key, as GameController reports one on an iPad (SideKey).
    void testSideKey(int key, bool pressed) { onSideKey(key, pressed); }
    Q_INVOKABLE void learnPttKey();
    Q_INVOKABLE void cancelPttKeyLearn();
    Q_INVOKABLE void clearPttKey();
    // The Bluetooth button (MobileEnginePttButton.cpp): {state, name,
    // battery (-1 not told), found, pressed, note, kept: [{name, used}]}.
    bool pttButtonAvailable() const;
    QVariantMap pttButton() const;
    Q_INVOKABLE void findPttButton();
    Q_INVOKABLE void cancelPttButton();
    Q_INVOKABLE void forgetPttButton();
    // One of the two kept buttons into use, by its place in kept.
    Q_INVOKABLE void usePttButton(int index);
    bool layoutEditing() const { return m_layoutEditing; }
    void setLayoutEditing(bool editing);
    // The learned key's press or release (PttKeyFilter, every window): true = taken.
    bool pttKeyEvent(QKeyEvent* event);
    // Own keys for the MIDI functions (roadmap 210, MobileEngineKeyMap.cpp):
    // a learned key's press or release, or the key a Learn waits for.
    bool keyMapEvent(QKeyEvent* event);
    // A file to open through Android's own picker (roadmap 129): true when it
    // opened (documentPicked follows), false where QML's FileDialog serves.
    Q_INVOKABLE bool pickDocument(const QString& purpose);
    void documentPickedNative(int purpose, const QString& uri);
    bool txLock() const;
    void setTxLock(bool on);
    bool txArmAtStart() const;
    void setTxArmAtStart(bool on);
    bool txFollowsSlice() const;
    void setTxFollowsSlice(bool on);
    int bandConditions() const;
    void setBandConditions(int mode);
    QVariantMap bandStations() const { return m_bandStations; }
    bool bandStationsLive() const;
    double bandMuf() const { return m_bandMuf; }
    bool bandMufFresh() const;
    int bandConditionsRadius() const;
    void setBandConditionsRadius(int km);
    int bandReceivers() const { return m_bandReceivers; }
    // Tests and pictures (the render tool's bandmuf verb): a MUF as if just
    // measured, 0 for none.
    void setTestBandMuf(double mhz);
    // Tests and pictures (bandstations "20m=12,15m=0,r=8"): the counts and
    // receivers as if the feed had run; "off" for the feed's own again.
    void setTestBandStations(const QString& spec);
    // The lock on and not armed: transmitting is refused.
    bool txLocked() const;
    // Nothing transmits while on, and no hold arms it (the developer link's
    // test plans: the link must not be able to key the radio).
    void setTransmitBlocked(bool on);
    bool transmitBlocked() const { return m_txBlocked; }
    // Armed: the seconds left (0 in standby or with the lock off).
    int txArmedSeconds() const;
    // Arms at once (a held TUNE or CQ), or after a second held (PTT, KEY,
    // the Space key: down starts it, up before the second cancels it).
    Q_INVOKABLE void armTransmit();
    Q_INVOKABLE void armHold(bool down);
    // Back to standby at once.
    Q_INVOKABLE void standbyTransmit();
    QStringList bandPlans() const;
    // The active plan's segments (empty when off), for the spectrum.
    QVector<BandPlanManager::Segment> bandPlanSegments() const;
    // ATU band pre-tune (roadmap 296, upstream's Tools › Pre-tune ATU
    // Bands): each HF / 6 m band of the band plan in IARU R1 segments, the
    // points where the tuner is to find a match: [{name, points: [MHz…]}].
    Q_INVOKABLE QVariantList atuPreTuneBands() const;
    // Roadmap 499 (Pentti Pärnänen OH6PP): the SWR across this band, the
    // antenna alone (ATU bypassed) and with the ATU's memories.
    Q_PROPERTY(QVariantMap swrSweep READ swrSweep NOTIFY swrSweepChanged)
    QVariantMap swrSweep() const;
    Q_INVOKABLE QString swrSweepStart();
    Q_INVOKABLE void swrSweepStop();
    Q_INVOKABLE void swrSweepClear();
    Q_INVOKABLE void swrSweepShare();
    bool rxRecKeepCopy() const;
    void setRxRecKeepCopy(bool on);
    QVariantList rxRecordings() const;
    QString rxRecPlaying() const { return m_rxRecPlaying; }
    bool rxRecCopying() const { return m_rxRecFile != nullptr; }
    Q_INVOKABLE void rxRecPlay(const QString& id);
    Q_INVOKABLE void rxRecShare(const QString& id);
    Q_INVOKABLE void rxRecDelete(const QString& id);
    // The run (roadmap 296; the TX tab's ATU pre-tune): the transmit slice
    // stepped through the chosen bands' points; at each the ATU's tune
    // cycle, its result awaited (30 s at most); Ask at each point waits for
    // preTuneTune() first. Start answers why not, empty once started. Stop,
    // PTT and a lost connection end it; the frequency is put back.
    Q_PROPERTY(QVariantMap preTune READ preTune NOTIFY preTuneChanged)
    QVariantMap preTune() const;
    Q_INVOKABLE QString preTuneStart(const QStringList& bands, bool askFirst);
    Q_INVOKABLE void preTuneTune();
    Q_INVOKABLE void preTuneSkip();
    Q_INVOKABLE void preTuneStop();
    // Roadmap 274: whether this station has hunted the park (POTA / WWFF
    // reference); the park an activator on the lists is in, empty if none.
    bool parkHunted(const QString& ref) const;
    QString activatorPark(const QString& call) const;
    // The program ("POTA" or "WWFF") of that park, empty if none.
    QString activatorProgram(const QString& call) const;
    QString huntedParksStatus() const;
    // (Roadmap 314: the Hunter Log paste of 274 / 297 and its ADIF share
    // removed, the CSV below reads every park; a Hunter Log pasted before
    // still counts until Forget.)
    // Roadmap 305 (Tyler K0OTC, 12,470 parks): pota.app's My Hunted Parks
    // CSV (My Stats) read whole as the parks hunted, in place of the list
    // read before; answers in a line what it read.
    Q_INVOKABLE QString importHuntedParks(const QUrl& url);
    // Drops the imported Hunted Parks (and a Hunter Log pasted before 314).
    Q_INVOKABLE void forgetHunterLog();
    bool bandPlanLock() const;
    void setBandPlanLock(bool on);
    // The mode the band plan gives a frequency ("CW", "LSB", "USB"), or empty
    // where it gives none (data, beacons, mixed segments, VHF and up), and
    // the modes it allows there (empty: any).
    QString bandPlanMode(double mhz, QString* region = nullptr) const;
    QStringList bandPlanModesAt(double mhz) const;
    QStringList bandPlanModes() const;
    // The mode chooser's choice: refused with a notice where the band plan
    // lock does not allow it.
    Q_INVOKABLE bool chooseMode(const QString& mode);
    QString audioCompression() const;
    void setAudioCompression(const QString& mode);
    QString audioCodingInUse() const { return m_audioCodingInUse; }
    QString audioBuffer() const;
    void setAudioBuffer(const QString& mode);
    void applyAudioBuffer();
    // Android: the devices the receive and microphone streams open on, from
    // the operator's Audio output choice (see the .cpp).
    void applyAudioOutputDevice();
    // Android, Auto with a Bluetooth headset: receive opens again once the
    // headset's hands-free link is up, when it opened before the link.
    void watchHeadsetLink();
    QString audioOutput() const;
    void setAudioOutput(const QString& mode);
    QVariantMap audioRouteNow() const { return m_audioRouteNow; }
    bool audioOutputChoosable() const;
    Q_INVOKABLE void refreshAudioRouteNow();
    QString networkQuality() const;
    double cpuPercent() const { return m_cpuPercent; }
    double cpuPercentOfCore() const { return m_cpuPercentOfCore; }
    double memoryMB() const { return m_memoryMB; }
    QStringList busyThreads() const { return m_busyThreads; }
    int cpuCores() const;
    int uiFps() const { return m_uiFps; }
    // Counts drawn frames (main.cpp connects the window's frameSwapped).
    void countFrame() { ++m_framesThisPeriod; }
    int networkRttMs() const;
    // The details behind it (link timing, packet integrity per stream,
    // traffic), as the desktop's network diagnostics; the dialog polls it.
    Q_INVOKABLE QVariantMap networkDetails();
    // Radio Setup (as SmartSDR's and the desktop's): the radio's own settings
    // a radio needs on first use. radioSetup() reads them (the page polls);
    // setRadioSetup() writes one by key. They change the radio, not the app.
    Q_INVOKABLE QVariantMap radioSetup() const;
    // USB cables in the radio's USB ports (FTDI serial adapters), as
    // SmartSDR's and the desktop's USB Cables: frequency and band data for an
    // amplifier, a tuner or an antenna switch. Each {sn, type (cat, bcd,
    // vbcd, bcd_vbcd, bit, ldpa, passthrough, invalid), enabled, present,
    // name, speed, dataBits, parity, stopBits, flow, source, sourceRxAnt,
    // sourceTxAnt, sourceSlice, autoReport, activeHigh, ldpaBand, preamp,
    // bits: 8 x {enabled, source, sourceRxAnt, sourceTxAnt, sourceSlice,
    // output, band, lowMhz, highMhz, activeHigh, pttDependent, pttDelay,
    // txDelay}}; antennas and slices list the sources' choices.
    Q_INVOKABLE QVariantMap usbCables();
    // One setting as the radio's usb_cable command takes it (FlexLib's
    // names: type, enable, name, speed, data_bits, parity, stop_bits,
    // flow_control, source, source_rx_ant, source_tx_ant, source_slice,
    // auto_report, polarity, band, preamp); a bit's with its index 0-7.
    Q_INVOKABLE void setUsbCable(const QString& sn, const QString& key, const QString& value);
    Q_INVOKABLE void setUsbCableBit(const QString& sn, int bit, const QString& key, const QString& value);
    // Forgets an unplugged cable's settings on the radio.
    Q_INVOKABLE void removeUsbCable(const QString& sn);
    QVariantMap pgxl() const;
    QVariantMap tgxl() const;
    QVariantMap tunerSwrLast() const;
    void sampleTunerSwr();
    // Render tests: as if the tuner had read this SWR in transmit just now.
    void setTestTunerSwr(double swr);
    bool hasAmp() const { return m_devFlags.amp; }
    bool hasKpa() const { return m_devFlags.kpa; }
    bool hasKpa500() const { return m_devFlags.kpa500; }
    bool hasKat500() const { return m_devFlags.kat500; }
    bool hasPgxl() const { return m_devFlags.pgxl; }
    bool hasTgxl() const { return m_devFlags.tgxl; }
    bool hasAg() const { return m_devFlags.ag; }
    bool agAddressSet() const { return m_devFlags.agAddress; }
    bool ampOperating() const { return m_devFlags.operating; }
    QVariantMap driveLimit() const;
    // Roadmap 425: the admin PIN unlocks the limits until Lock (or a restart).
    Q_INVOKABLE bool driveLimitUnlock(const QString& pin);
    Q_INVOKABLE bool driveLimitSetPin(const QString& pin);
    Q_INVOKABLE void driveLimitLock();
    Q_INVOKABLE void setDriveLimitOn(bool on);
    Q_INVOKABLE void setDriveLimitWatts(const QString& key, int watts);
    QString pgxlAlert() const { return m_devFlags.pgxlAlert; }
    QString tgxlAlert() const { return m_devFlags.tgxlAlert; }
    QVariantMap deviceFaults() const { return m_devFlags.faults; }
    QVariantMap ag() const;
    // The antenna for an AG radio port (1 = A, 2 = B): RX, and TX where the
    // antenna may transmit on the port's band. Control on, not while that
    // port or the radio transmits.
    Q_INVOKABLE void agSelectAntenna(int port, int antenna);
    // An SO2R TGXL's active channel (1 = A, 2 = B): the one its meters and
    // Tune belong to ("activate ch=").
    Q_INVOKABLE void tgxlActivateChannel(int channel);
    // Each confirmed on the page; refused unless control is on (Radio Setup
    // › Amp), the tuner's relays and antenna also while the radio transmits.
    Q_INVOKABLE void pgxlSetOperate(bool on);
    Q_INVOKABLE void pgxlSetFanMode(const QString& mode);
    Q_INVOKABLE void tgxlSetOperate(bool on);
    Q_INVOKABLE void tgxlSetBypass(bool on);
    Q_INVOKABLE void tgxlTune();
    Q_INVOKABLE void tgxlAdjustRelay(int relay, int direction);
    Q_INVOKABLE void tgxlSetAntenna(int antenna);
    // device "pgxl" / "tgxl"; key "control" (bool), "address" (empty: the
    // radio's), "authCode" (the device's remote code, kept once accepted).
    Q_INVOKABLE void setGeniusSetting(const QString& device, const QString& key, const QVariant& value);
    QVariantMap apd() const;
    Q_INVOKABLE void setApdEnabled(bool on);
    Q_INVOKABLE void setApdSampler(const QString& txAntenna, const QString& port);
    Q_INVOKABLE void resetApdEqualizer();
    // The render tool's stand-in for a radio status line ("amplifier 0x1
    // model=PowerGeniusXL ip=... state=IDLE"): fed to the radio model as if
    // the radio had sent it, for devices the test radio does not have.
    void injectRadioMessage(int severity, const QString& text);
    void injectRadioStatus(const QString& line);
    // The render tool's network change (netchange): as the system reporting
    // the device on another network, after the settling wait.
    void testNetworkChange()
    {
        m_dxNetworkMoved.start();
        m_netChangePackets = m_connected ? m_session.radioModel().packetTotalCount() : -1;
        m_networkChangeTimer.start();
    }
    // The render tool's netdrop (roadmap 366): the session taken down as a
    // network change did before 366 (not the operator's Disconnect), so the
    // app connects again by itself, RADE's resume with it.
    // The render tool's rxfail N (roadmap 357): receive opened again with
    // its next N opens failing, as a broken Bluetooth route did.
    void testReceiveFailures(int n);
    // The Connect page with a made-up SmartLink radio (roadmap 596 (b)):
    // own (its address known), new (not known), away, clear.
    void testSmartLink(const QString& how);
    // The render tool's midiaction ID [VALUE] (roadmap 358): a bound MIDI
    // control's action, as the controller fires it.
    void testMidiAction(const QString& paramId, float value) { midiAction(paramId, value); }
    // The render tool's clientnr KEY (roadmap 381): this device's own noise
    // reduction on receive (NR2, NR4, RN2, NNR; off: none), as the chooser's
    // buttons choose it, to measure its cost.
    void testClientNr(const QString& key);
    void testNetworkDrop()
    {
        m_disconnectWhy = QStringLiteral("the app: a test network drop, connecting again");
        m_session.radioModel().disconnectFromRadio();
    }
    // The render tool's DX cluster at HOST:PORT for this run only (the
    // settings untouched): a stand-in cluster that refuses logins.
    void testDxConnect(const QString& host, quint16 port);
    // The render tool's slice recovery: this app's slice and pan removed and
    // made again, as after a reconnect the radio gave no slice.
    void testSliceRecovery();
    // Tests (roadmap 235): the slice the session has when it is lost next.
    void testLostSlice(double mhz, const QString& mode);
    Q_INVOKABLE void setRadioSetup(const QString& key, const QVariant& value);
    // Receive › Calibration's Start, as the desktop's: the cal frequency
    // set, freq_error_ppb cleared, radio pll_start, done when the radio's
    // pll_done goes 0 then 1 (calState: "", "starting", "running", "done",
    // "error", "timeout"; radioSetup() carries it).
    Q_INVOKABLE void startCalibration();
    // Radio › Restart the radio (asked first on the page): radio reboot, and
    // the app disconnects as the radio goes away.
    Q_INVOKABLE void rebootRadio();
    // The radio's transverters (Radio Setup › XVTR, as the desktop's tab):
    // index, name, rfMhz, ifMhz, loMhz, loErrorMhz, rxGain, maxPowerDbm,
    // maxPowerMin/Max (the radio's range for that IF), rxOnly, valid.
    // set keys: name, rf_freq, if_freq, lo_error, rx_gain, max_power,
    // rx_only.
    Q_INVOKABLE QVariantList transverters() const;
    Q_INVOKABLE void addTransverter();
    Q_INVOKABLE void setTransverter(int index, const QString& key, const QVariant& value);
    Q_INVOKABLE void removeTransverter(int index);
    // A radio with no callsign looks new: offer setup once per radio.
    Q_INVOKABLE bool setupSuggested() const;
    // First-run hints (HintsDialog): shown once; View › Hints shows them
    // again (hintsRequested).
    Q_PROPERTY(bool hintsShown READ hintsShown WRITE setHintsShown NOTIFY hintsChanged)
    bool hintsShown() const;
    void setHintsShown(bool shown);
    Q_INVOKABLE void showHints();
    Q_INVOKABLE void dismissSetupSuggestion();
    QString appVersion() const;
    bool updateCheckBuilt() const;
    QString updateStorePage() const;
    QObject* workspace() const;
    bool updateCheck() const;
    void setUpdateCheck(bool on);
    int ownBeta() const;
    int ownRun() const;
    int updateBeta() const { return m_updateBeta; }
    bool updateSameBeta() const { return m_updateSameBeta; }
    bool updateOffered() const;
    QString updateApkUrl() const { return m_updateApkUrl; }
    QString updateNotesUrl() const { return m_updateNotesUrl; }
    QString updateStatus() const { return m_updateStatus; }
    bool updateChecking() const { return m_updateChecking; }
    Q_INVOKABLE void checkForUpdate();
    // Roadmap 403 (Ian Gilchrist VK1HF, who follows every beta): asks GitHub
    // at once, also with the daily check Off (asked by hand), from Setup ›
    // App › Check now or a pull down on the radio list.
    Q_INVOKABLE void checkForUpdateNow();
    // Later on the offer: not offered again until a newer beta.
    Q_INVOKABLE void dismissUpdate();
    bool batteryUnrestricted() const { return m_batteryUnrestricted; }
    bool batteryNotice() const { return m_batteryNotice; }
    Q_INVOKABLE void dismissBatteryNotice();
    // The link went without the operator asking (Android; a test elsewhere).
    void batteryLinkLost();
    // Android: OksaSDR's App info page, where Battery › Unrestricted is
    // (Google Play allows a ham radio app no dialog asking the exemption).
    Q_INVOKABLE void openBatterySettings();
    QString manualUrl() const;
    QString privacyUrl() const;
    // Writes the callsign to the radio (`radio callsign`, as SmartSDR's Radio
    // Setup) and keeps the client-side copy in step.
    Q_INVOKABLE void setCallsign(const QString& callsign);
    QString radioName() const { return m_radioName; }
    QString radioTitle() const;
    bool topRowAddress() const;
    void setTopRowAddress(bool on);

    double frequencyMhz() const;
    void setFrequencyMhz(double mhz);
    QString mode() const;
    void setMode(const QString& mode);
    QStringList modes() const;
    double afGain() const;
    void setAfGain(double gain);
    bool muted() const;
    void setMuted(bool muted);
    // While FreeDV runs its slice is muted (the modem's own sound): mute and
    // the volume are then the decoded speech's (roadmap 589 e).
    bool sliceMuted(const SliceModel* s) const;
    void muteSlice(SliceModel* s, bool muted);
    double sMeterDbm() const { return m_sMeterDbm; }
    QString sMeterText() const;
    double panCenterMhz() const;
    double panBandwidthMhz() const;

    int filterLow() const;
    int filterHigh() const;
    // Passband widths (Hz) offered for the current mode.
    QList<int> filterPresets() const;
    int activeFilterPreset() const;
    int filterWidth() const;
    QStringList bands() const;
    QStringList shownBands() const;
    bool standbyOnDisconnect() const;
    QVariantMap decodeColours() const;
    QVariantMap decodeColourDefaults() const;
    bool decodeColoursOn() const;
    void setDecodeColoursOn(bool on);
    Q_INVOKABLE void setDecodeColour(const QString& key, const QString& colour);
    Q_INVOKABLE void resetDecodeColours();
    void setStandbyOnDisconnect(bool on);
    QStringList hiddenBands() const;
    Q_INVOKABLE void setBandShown(const QString& band, bool shown);
    bool bandsAvailable() const;
    QString lastAddress() const;
    QVariantList savedRadios() const;
    bool connectAtStart() const;
    void setConnectAtStart(bool on);
    QString startConnectWaiting() const { return m_startConnectName; }
    Q_INVOKABLE void cancelStartConnect();
    QVariantList connectionCheck() const { return m_check; }
    bool connectionCheckRunning() const { return m_checkRunning; }
    QString connectionCheckTarget() const { return m_checkTarget; }
    // Runs the doctor for the last radio tried (or an address given).
    Q_INVOKABLE void checkConnection(const QString& target = QString());
    // Entry `index` gets a new address (an IP address or host name, else
    // false) and the user's name for it (empty: the radio's own).
    Q_INVOKABLE bool editSavedRadio(int index, const QString& address, const QString& name);
    Q_INVOKABLE void removeSavedRadio(int index);
    QVariantMap stationButtons() const;
    QVariantMap stationStatus() const { return m_stationStatus; }
    Q_INVOKABLE static QString savedStationKey(const QString& address);
    // The whole address, key and all: for the button's own editor only.
    Q_INVOKABLE QString stationAddress(const QString& id) const;
    // values: name, ask, and address, or steps, pause and wait. A new button
    // has an empty id. Returns what is wrong, "" when it was saved.
    Q_INVOKABLE QString saveStationButton(const QString& radio, const QString& id, const QVariantMap& values);
    Q_INVOKABLE void removeStationButton(const QString& radio, const QString& id);
    Q_INVOKABLE void pressStationButton(const QString& radio, const QString& id);
    Q_INVOKABLE void stopStation();

    // SmartLink (remote access through FlexRadio's service). State is
    // "signedOut", "signingIn", "signedIn" or "offline" (signed in, server
    // not reachable), for the active account. Each account's sign-in (its
    // refresh token) lives in the platform's secure store.
    QString smartLinkState() const { return m_smartLinkState; }
    QString smartLinkAccount() const;
    QString smartLinkEmail() const;
    QVariantList smartLinkRadios() const;
    // The SmartLink accounts signed in on this device (roadmap 62): label
    // (callsign and name, else the e-mail), email, active, signedIn (a
    // sign-in kept). One is active at a time.
    QVariantList smartLinkAccounts() const;
    // Favourite SmartLink radios of any account: name, account (its label),
    // serial, online (in the active account's list now), canConnect.
    QVariantList smartLinkFavourites() const;
    bool remoteSession() const;
    // Whether the operate page shows its control panel or gives the spectrum
    // the room (PTT always stays). Remembered on the device.
    bool controlsVisible() const;
    void setControlsVisible(bool visible);
    bool controlsDetached() const;
    void setControlsDetached(bool detached);
    static bool controlsWindowOffered();
    bool controlsOwnWindow() const;
    void setControlsOwnWindow(bool own);
    // Its place on the screens and its size; placed false until it was moved.
    Q_INVOKABLE QVariantMap controlsWindowRect() const;
    Q_INVOKABLE void setControlsWindowRect(int x, int y, int w, int h);
    bool controlsFloatOpen() const;
    void setControlsFloatOpen(bool open);
    // The floating panel's place (fx, fy: 0-1 of the room left over) and size
    // (w, h, points) for an orientation ("land" / "port").
    Q_INVOKABLE QVariantMap controlsFloatRect(const QString& orientation) const;
    Q_INVOKABLE void setControlsFloatRect(const QString& orientation, double fx, double fy, double w, double h);
    QString controlsSection() const { return m_controlsSection; }
    void setControlsSection(const QString& name)
    {
        if (name != m_controlsSection) {
            m_controlsSection = name;
            emit controlsSectionChanged();
        }
    }
    bool controlsDrawerOpen() const { return m_controlsDrawerOpen; }
    void setControlsDrawerOpen(bool open)
    {
        if (open != m_controlsDrawerOpen) {
            m_controlsDrawerOpen = open;
            emit controlsDrawerOpenChanged();
        }
    }
    // The band row and the step buttons, or hidden behind B/S on the display
    // so the waterfall has their height (Larry Averbeck); remembered.
    bool tuneRowsShown() const;
    void setTuneRowsShown(bool shown);
    // The step buttons from the radio's STEP (±STEP, ×10, ×100), or 1 Hz to
    // 1 kHz (Larry Averbeck); remembered.
    bool radioStepButtons() const;
    void setRadioStepButtons(bool radio);
    bool stepMuteButton() const;
    void setStepMuteButton(bool on);

    // PTT is offered only when connected, the radio can transmit and its mic
    // input is this device (mic_selection=PC); the reason says which is missing.
    bool transmitAvailable() const;
    QString transmitUnavailableReason() const;
    // Voice PTT: this device's microphone (transmitAvailable), or the
    // radio's own mic input keyed from here (roadmap 246: "xmit 1" only, no
    // audio sent from this device). FT8 / FT4, the text modes and RADE still
    // need this device's microphone.
    bool pttAvailable() const;
    bool radioMicPttReady() const;
    QString pttLine() const;
    bool canUseDeviceMicrophone() const;
    bool transmitting() const;
    bool nr() const;
    void setNr(bool on);
    bool nb() const;
    void setNb(bool on);
    bool anf() const;
    void setAnf(bool on);
    QStringList dspKeys() const;
    Q_INVOKABLE bool dspOn(const QString& key) const;
    // Roadmap 416: false for the radio's SmartSDR+ noise filters (NRL, ANFL,
    // ANFT, NRS, RNN, NRF) when the radio reports its NOISE_REDUCTION licence
    // off; an unknown licence keeps them.
    Q_INVOKABLE bool dspLicensed(const QString& key) const;
    Q_INVOKABLE void setDsp(const QString& key, bool on);
    // Levels of the radio's DSP (0-100), as the desktop's DSP popups: NR, NB,
    // ANF, APF and the 8000-series filters per slice, WNB per panadapter.
    Q_INVOKABLE bool dspHasLevel(const QString& key) const;
    Q_INVOKABLE int dspLevel(const QString& key) const;
    // The slider's top: 100, NRS 50 on firmware 4.3.16+ (the engine's).
    Q_INVOKABLE int dspLevelMaximum(const QString& key) const;
    Q_INVOKABLE void setDspLevel(const QString& key, int level);
    // Beat cancel (BC, client-side): remembered; runs in voice modes only.
    bool beatCancelSetting() const;
    bool beatCancelMode() const;
    void applyBeatCancel();
    // Roadmap 381: this device's own noise reduction on receive (the
    // desktop's AetherDSP NR2, NR4, RN2, NNR, DFNR), one at a time; the choice is
    // kept, and in CW and data modes (the desktop's AetherDspModePolicy) it
    // is off until a voice mode again.
    QString clientNrChoice() const;
    bool clientNrAvailable() const;
    void setClientNr(const QString& key, bool on);
    void setClientNrKey(const QString& key);
    bool audioPriority() const;
    void setAudioPriority(bool on);
    bool adaptiveFilter() const;
    void setAdaptiveFilter(bool on);
    bool adaptiveFilterActive() const;
    QVariantMap adaptiveFilterSettings() const;
    Q_INVOKABLE void setAdaptiveFilterSetting(const QString& key, int value);
    void applyAudioPriority();
    void applyClientNrPolicy();
    int clientNrLevel(const QString& key) const;
    bool m_clientNrRestricted{false};
    // AGC by mode: when this app changes the mode (mode chooser, band
    // button, FT8 band, RADE), the slice takes the AGC kept for that kind of
    // mode: fast for data and CW, slow for voice, until the user picks
    // another one for it. Another client's mode changes are left alone.
    static QString agcModeClass(const QString& mode);
    void armModeAgc() { m_modeAgcUntilMs = QDateTime::currentMSecsSinceEpoch() + 4000; }
    void applyModeAgc();
    qint64 m_modeAgcUntilMs{0};
    QString agcMode() const;
    void setAgcMode(const QString& mode);
    QStringList agcModes() const;
    // RIT / XIT of the active slice, Hz (clamped to +/-9999 like the desktop).
    bool ritOn() const;
    void setRitOn(bool on);
    int ritHz() const;
    void setRitHz(int hz);
    bool xitOn() const;
    void setXitOn(bool on);
    int xitHz() const;
    void setXitHz(int hz);
    // Squelch is offered outside digital and CW modes (desktop rule).
    bool squelchAvailable() const;
    bool squelchOn() const;
    void setSquelchOn(bool on);
    int squelchLevel() const;
    void setSquelchLevel(int level);
    // Antennas of the active slice; lists come from the radio.
    QString rxAntenna() const;
    void setRxAntenna(const QString& antenna);
    QStringList rxAntennas() const;
    QVariantList kiwiReceivers() const;
    Q_INVOKABLE bool addKiwiReceiver(const QString& name, const QString& address);
    Q_INVOKABLE void removeKiwiReceiver(int index);
    QVariantList flexReceivers() const;
    QObject* other() const;
    QObject* txRadio() const;
    bool txHere() const { return m_txHere; }
    bool second() const { return m_first != nullptr; }
    QString radioLabel() const;
    QString radioModelText() const;
    Q_INVOKABLE QVariantList secondCandidates() const;
    QVariantList otherRadios(const QVariantList& taken) const;
    Q_INVOKABLE void openSecondRadio(const QString& name, const QString& address);
    Q_INVOKABLE void closeSecondRadio();
    // Of the radio whose page is to come into view: its slice SLICEID chosen
    // (-1: the one it has).
    Q_INVOKABLE void showRadio(int sliceId = -1);
    // SLOT, an item of the other radio's page, holds this radio's display.
    Q_INVOKABLE void placeDisplay(QQuickItem* slot);
    // This engine's radio connected by its place in secondCandidates.
    void connectAsSecond(const QString& name, const QString& address);
    void setOutOfView(bool on);
    // The operator ended this radio's session (not a lost link).
    bool disconnectAsked() const { return !m_connected && m_disconnectAsked; }
    // Why the second radio did not come or went, on the first one's page.
    void noteFromOther(const QString& text) { setLastError(text); }
    void refreshAll();
    // True while refreshAll tells the page of everything: no press was made.
    Q_INVOKABLE bool refreshing() const { return m_refreshing; }
    Q_INVOKABLE bool addFlexReceiver(const QString& name, const QString& address);
    Q_INVOKABLE void removeFlexReceiver(int index);
    // The radios that can still be added: My radios and those on this
    // network, without the one in use ({name, address}).
    Q_INVOKABLE QVariantList flexCandidates() const;
    // Opens the public receiver list in the browser (no list in the app:
    // roadmap 50, the user's option 1).
    Q_INVOKABLE void findKiwiReceivers();
    QString kiwiActive() const { return m_kiwiActive; }
    QString kiwiStatus() const { return m_kiwiStatus; }
    int sleepLeft() const;
    // 0 stops it; else disconnects after that many minutes.
    Q_INVOKABLE void setSleepTimer(int minutes);
    // The same in ms (the render tool's "sleeptimer MS" test).
    void setSleepTimerMs(qint64 ms);
    void startKiwi(const QString& name);
    void stopKiwi();
    void startFlexReceiver(const QString& name);
    QString txAntenna() const;
    void setTxAntenna(const QString& antenna);
    QStringList txAntennas() const;
    QVariantMap antennaNames() const;
    QStringList antennaPorts() const;
    Q_INVOKABLE void setAntennaName(const QString& port, const QString& name);
    // All slices: {id, letter, frequency, mode, active, tx, panId}.
    QVariantList slices() const;
    QVariantList sliceIds() const { return m_sliceIds; }
    int activeSliceId() const;
    bool canAddSlice() const;
    bool canAddPanadapter() const;
    int panCount() const;
    // Roadmap 269 (see the properties).
    QStringList panIds() const { return m_panIds; }
    QString shownPanId() const;
    QVariantList panViews() const;
    bool severalPanViews() const { return m_severalPanViews; }
    void setSeveralPanViews(bool on);
    bool spectrum3DShown() const { return spectrum3D(); }
    static constexpr int kMaxSideViews3D = 7;
    int sideViews3D() const { return spectrum3D() ? displayInt("Mobile3DSideViews", kMaxSideViews3D) : 0; }
    bool panSideBySide() const { return displayInt("MobilePanSideBySide", 0) != 0; }
    void setPanSideBySide(bool on) { setDisplayInt("MobilePanSideBySide", on ? 1 : 0); }
    bool panOneView() const { return displayInt("MobilePanOneView", 0) != 0; }
    void setPanOneView(bool on) { setDisplayInt("MobilePanOneView", on ? 1 : 0); }
    // A pan's geometry and RF gain by its id (0 when there is no such pan),
    // for a view of a pan not in focus.
    double panCenterMhzOf(const QString& panId) const;
    double panBandwidthMhzOf(const QString& panId) const;
    int panRfGainOf(const QString& panId) const;
    // A view of a pan not in focus shows `width` px of it (0: no longer
    // shown): the radio streams that pan at that width, and narrow again
    // once no view shows it (narrowHiddenPans).
    void setPanViewPixels(const QString& panId, int width);
    // A tap on a view not in focus: its pan in focus, by the slice last
    // active there (else its first by letter); nothing is tuned.
    Q_INVOKABLE void focusPan(const QString& panId);
    // For the shot plan's panviews: the pans, the one in focus, the widths
    // the views reported and the widths sent.
    QString panViewsReport() const;
    // CW: straight key (hold), CWX text through the radio's keyer, speed,
    // pitch, break-in, and the receive decoder (ggmorse, CW modes only).
    bool cwMode() const;
    bool cwKeyAvailable() const;
    bool cwxAvailable() const;
    QString cwxTxText() const { return m_cwxTxText; }
    int cwxTxSent() const;
    QString cwxQueuedColour() const;
    void setCwxQueuedColour(const QString& colour);
    QString cwxSentColour() const;
    void setCwxSentColour(const QString& colour);
    bool cwKeyDown() const { return m_cwKeyHeld || m_paddleKeyDown.load(std::memory_order_relaxed); }
    bool cwPaddles() const;
    void setCwPaddles(bool on);
    // A tap in CW with autotune on: tunes to the CW signal the display found
    // near the tap (SpectrumItem::cwPeakNear), or to the tapped point, to the
    // hertz rather than the step grid (which can be wider than the CW
    // filter): the slice on a CW signal hears it at the pitch. The radio's
    // own autotune (slice auto_tune) needs SmartSDR+ (the radio answers
    // 50004001 without it), so it is not used.
    Q_INVOKABLE void tuneToCw(double mhz, bool onSignal);
    // Autotune now (the CW tab's Autotune): the slice onto peakMhz, the
    // display's strongest CW signal in the passband (SpectrumItem::
    // cwPeakNear at the slice; <= 0: none found), where it is heard at the
    // pitch whatever the pitch is; with none, a notice. The decoder's pitch
    // is not used: it reports one from band noise too (stuck at its range's
    // bottom) and the offset needs the radio's pitch, which this radio
    // reports as 0.
    Q_INVOKABLE void cwAutotuneNow(double peakMhz);
    // The CW tab's Autotune pressed: the display answers with its peak in
    // the passband (cwAutotuneRequested -> cwAutotuneNow).
    Q_INVOKABLE void requestCwAutotune() { emit cwAutotuneRequested(); }
    QString cwKeyboardPaddles() const;
    void setCwKeyboardPaddles(const QString& keys);
    int cwIambicMode() const;
    void setCwIambicMode(int mode);
    bool nativeKeyboardSides() const;
    bool nativePaddleSides() const;
    bool keyboardOnPage() const { return m_keyboardOnPage; }
    void setKeyboardOnPage(bool on);
    bool keyboardInDrawer() const { return m_keyboardInDrawer; }
    void setKeyboardInDrawer(bool on);
    bool cwSwapPaddles() const;
    void setCwSwapPaddles(bool on);
    // A typed frequency in MHz (0 when it is none): with a decimal point
    // MHz if the radio can tune it there, else kHz ("14.074", "439.000" on a
    // transverter, "14074.5"); digits alone MHz on a transverter's band or
    // below 100, else kHz ("439", "7", "14074").
    Q_INVOKABLE double frequencyFromEntry(const QString& entry) const;
    QString activeBand() const;
    bool fmMode() const;
    QString repeaterDir() const;
    void setRepeaterDir(const QString& dir);
    double repeaterOffsetMhz() const;
    // The signed TX offset the slice carries (for the log and dev tests).
    double txOffsetMhz() const;
    void setRepeaterOffsetMhz(double mhz);
    bool ctcssOn() const;
    void setCtcssOn(bool on);
    QString ctcssTone() const;
    void setCtcssTone(const QString& tone);
    QStringList ctcssTones() const;
    // The paddles as held now; the keyer forms the elements.
    Q_INVOKABLE void setCwPaddleState(bool dit, bool dah);
    // Keyboard paddles' diagnostics to the app log (QML's console output
    // does not reach it).
    Q_INVOKABLE void logKeyboardPaddles(const QString& what);
    // A line from the QML side into the engine's log (the developer link
    // and Send to the developer carry only the engine's categories).
    Q_INVOKABLE void logUi(const QString& what);
    int cwSpeed() const;
    void setCwSpeed(int wpm);
    int cwFarnsworthWpm() const;
    void setCwFarnsworthWpm(int wpm);
    bool spotTapAnswers() const;
    void setSpotTapAnswers(bool answers);
    int cwPitch() const;
    void setCwPitch(int hz);
    bool cwBreakIn() const;
    void setCwBreakIn(bool on);
    int cwBreakInDelay() const;
    void setCwBreakInDelay(int ms);
    bool cwSidetone() const;
    void setCwSidetone(bool on);
    int cwSidetoneGain() const;
    void setCwSidetoneGain(int gain);
    bool cwDecoderEnabled() const;
    bool rttyMode() const;
    bool rttyActive() const;
    QString rttyVia() const;
    // The RTTY tab's mode row: "RTTY" (the radio's RTTY mode, lower
    // sideband: the standard), "DIGL" or "DIGU" (AFSK, the decoder's
    // polarity following the sideband); FT8 / FT4 decoding stops for DIGx.
    Q_INVOKABLE void setRttyVia(const QString& via);
    bool rttyDecoderEnabled() const;
    void setRttyDecoderEnabled(bool on);
    QString rttyDecodedText() const { return m_rttyDecodedText; }
    QString rttyStrip() const { return m_rttyStrip; }
    qint64 rttyStripStart() const { return m_rttyStripStart; }
    QVariantMap rtty() const;
    // key: mark (Hz, 0 = the radio's), shift (Hz, 0 = the radio's), baud,
    // reverse (bool), squelch (bool). Remembered.
    Q_INVOKABLE void setRtty(const QString& key, const QVariant& value);
    Q_INVOKABLE void clearRttyText();
    // A tap in RTTY: onto the mark of the RTTY signal the display found near
    // the tap (SpectrumItem::rttyMarkNear), to the hertz; with none, the
    // tapped point on the step grid.
    Q_INVOKABLE void tuneToRtty(double mhz, bool onSignal);
    // The RTTY panel's Autotune: asks the display for the mark of the
    // signal in the passband (rttyAutotuneRequested), then
    // rttyAutotuneNow.
    Q_INVOKABLE void rttyAutotune();
    // The slice onto markMhz (<= 0: none found; with notify, a notice says
    // so).
    Q_INVOKABLE void rttyAutotuneNow(double markMhz, bool notify);
    // Tests (render tool rttyfeed): TEXT as RTTY audio at the decoder's
    // mark, shift and speed (Baudot, continuous-phase FSK, a little noise),
    // fed in real time to the running decoder.
    QVariantList textMacros() const;
    // Saved as given; the default's own name and text keep no setting, so
    // the macro follows the default.
    Q_INVOKABLE void setTextMacro(int index, const QString& label, const QString& text);
    // Its default {label, text} (fldigi's set, as bpsk31.com writes a QSO),
    // for the editor to show before Save.
    Q_INVOKABLE QVariantMap defaultTextMacro(int index) const;
    QStringList textCalls() const { return m_textCallsCache; }
    bool textTransmitting() const { return m_textTransmitting; }
    // Transmit text in the mode received (RTTY: AFSK at the way's tones,
    // the mark the higher radio frequency; PSK: on the frequency it is
    // received on, as fldigi) from the slice, which must be the TX slice.
    // Sent while text is going out, it follows without unkeying. False (and
    // a notice) when it cannot go.
    Q_INVOKABLE bool sendText(const QString& text);
    Q_INVOKABLE bool sendTextMacro(int index);
    // What text would send now, its placeholders filled (the macro editor's
    // preview), or why it could not.
    Q_INVOKABLE QString previewText(const QString& text) const;
    // Stops at once, the rest of the queue dropped.
    Q_INVOKABLE void stopTextTx();
    // Roadmap 452 (Ian Gilchrist VK1HF): the customary dial frequency of a
    // text mode (RTTY, PSK31, PSK63) on each band, by the IARU region of the
    // band plan chosen in Setup › App ({band, mhz}); the plan is passed only
    // so a QML binding follows it. textTune goes there in the mode.
    Q_INVOKABLE QVariantList textFrequencies(const QString& mode, const QString& plan) const;
    Q_INVOKABLE void textTune(double mhz);
    void testRttyFeed(const QString& text);
    QString textMode() const;
    bool pskActive() const;
    bool textModeActive() const { return rttyActive() || pskActive() || sstvActive() || js8Active(); }
    bool js8Active() const;
    QVariantList js8Lines() const;
    QVariantList js8Heard() const;
    int js8TxHz() const { return m_js8TxHz; }
    void setJs8TxHz(int hz);
    QString js8To() const;
    void setJs8To(const QString& to);
    bool js8Waiting() const { return m_js8TxTimer.isActive(); }
    Q_INVOKABLE void js8Heartbeat();
    Q_INVOKABLE void js8Cq();
    Q_INVOKABLE void js8ClearActivity();
    bool sstvActive() const;
    QVariantMap sstv() const;
    QVariantList sstvGallery() const { return m_sstvGallery; }
    QVariantList sstvModes() const;
    // "" Auto, else only that mode is taken.
    Q_INVOKABLE void setSstvLock(const QString& id);
    // The picture being received ends now (kept as far as it came).
    Q_INVOKABLE void sstvStop();
    Q_INVOKABLE bool deleteSstvPicture(const QString& file);
    Q_INVOKABLE void shareSstvPicture(const QString& file);
    QImage sstvLiveImage() const;
    void testSstvFeed(const QString& modeId);
    // Sends the picture in FILE in that mode, TEXT ({CALL} ...) put on it,
    // from the TX slice as the text modes send; false and lastError when it
    // cannot. The radio's power under Digital max while it goes, in any mode.
    Q_INVOKABLE bool sstvSend(const QString& file, const QString& modeId, const QString& text);
    Q_INVOKABLE void sstvTxStop();
    QVariantList sstvSlots() const;
    QString sstvTxMode() const;
    void setSstvTxMode(const QString& id);
    QString sstvTxText() const;
    void setSstvTxText(const QString& text);
    bool sstvCwId() const;
    void setSstvCwId(bool on);
    int sstvCwIdWpm() const;
    void setSstvCwIdWpm(int wpm);
    int sstvCwIdHz() const;
    void setSstvCwIdHz(int hz);
    bool sstvCamera() const;
    // A slot's picture: from a file or content URL (the file dialog's, or
    // Android's picker), copied in; or chosen in the device's own photo
    // picker or camera (false: not here, the caller opens its file dialog).
    Q_INVOKABLE bool setSstvSlotPicture(int slot, const QUrl& url);
    Q_INVOKABLE bool pickSstvSlotPicture(int slot, bool camera);
    Q_INVOKABLE void setSstvSlotName(int slot, const QString& name);
    Q_INVOKABLE void clearSstvSlot(int slot);
    // Sends the slot's picture in the Send mode with the text.
    Q_INVOKABLE bool sendSstvSlot(int slot);
    // The text a sent picture would carry, as the caption over the field
    // shows it: {"text": expanded} or {"error": why it cannot be}.
    Q_INVOKABLE QVariantMap sstvTextPreview(const QString& text) const;
    QVariantMap psk() const;
    // The Digi tab's mode row: RTTY (then Receive in picks the way), or
    // PSK31 / PSK63, which put the slice in DIGU and FT8 / FT4 off.
    Q_INVOKABLE void setTextMode(const QString& mode);
    // "carrier" (the audio frequency, Hz), "afc" (bool).
    Q_INVOKABLE void setPsk(const QString& key, const QVariant& value);
    // A tap on the display in PSK: the carrier there (mhz, the signal's
    // centre the display found, SpectrumItem::pskCentreNear, or the tap).
    Q_INVOKABLE void pskTap(double mhz);
    // Roadmap 464: Olivia's Lock (MobileOliviaLock).
    bool oliviaLocked() const;
    // Roadmap 467: RSID on (MobileRsid); tests: a burst of MODE at HZ fed to
    // the detector as if heard (the render tool's rsidtest).
    bool rsidOn() const;
    void testRsid(const QString& mode, double hz);
    // Tests (render tool pskfeed): TEXT as a PSK signal at the decoder's
    // carrier plus offsetHz, fed to the running decoder.
    void testPskFeed(const QString& text, double offsetHz);
    bool locked() const;
    bool recordOn() const;
    bool playOn() const;
    bool playAvailable() const;
    int agcThreshold() const;
    void setAgcThreshold(int value);
    int rfGain() const;
    // The radio's FFT encoding for the log: "ypixels N, scale A..B dBm".
    QString panScaleInfo() const;
    void setRfGain(int gain);
    int rfGainLow() const;
    int rfGainHigh() const;
    int rfGainStep() const;
    QVariantList memories() const;
    QVariantList recentQsos() const;
    int qsoCount() const;
    // The run being worked (roadmap 141): {count, perHour} of the newest
    // contacts back to a gap of an hour; empty when none is under an hour old.
    Q_INVOKABLE QVariantMap qsoRun() const;
    bool logBackToCall() const;
    void setLogBackToCall(bool on);
    bool qsoLogBusy() const;
    QVariantMap callLookup() const { return m_callLookup; }
    QVariantMap stationInfo() const { return m_stationInfo; }
    QString lastSpotCall() const { return m_lastSpotCall; }
    QString lastSpotSig() const { return m_lastSpotSig; }
    QString lastSpotRef() const { return m_lastSpotRef; }
    QString qrzUser() const;
    QString qrzStatus() const;
    QString qrzStatusKind() const;
    QString myGrid() const;
    void setMyGrid(const QString& grid);
    // Looks the call up (debounced by the caller); the answer arrives in
    // callLookup. An empty call clears it.
    Q_INVOKABLE void lookupCallsign(const QString& call);
    // The same for one station of the FTx list; the answer in stationInfo.
    Q_INVOKABLE void lookupStation(const QString& call);
    // The call a decoded FTx message is from; empty when it names none.
    Q_INVOKABLE QString digiSender(const QString& message) const;
    // What a contact logged now would carry from the radio: freq (MHz), band,
    // mode, rst (59 or 599), power (W), utc ("HH:MM"), myCall, myGrid.
    Q_INVOKABLE QVariantMap qsoDefaults() const;
    // Logs a contact: fields from the form (call, rstSent, rstRcvd, comment,
    // sig, sigInfo, mySig, mySigInfo, timeOn "HHmm" optional); the radio's
    // frequency, band, mode and power and the lookup's name, QTH, grid and
    // country are added. True when it was written to the log file.
    Q_INVOKABLE bool logQso(const QVariantMap& fields);
    // A logged contact edited or deleted in the app's own log (roadmap 78);
    // changes: call, date, time, freq, mode, rstSent, rstRcvd, name,
    // comment, sigInfo, mySigInfo.
    Q_INVOKABLE bool editQso(const QVariantMap& original, const QVariantMap& changes);
    Q_INVOKABLE bool deleteQso(const QVariantMap& original);
    // Roadmap 332 (Christoph Steinert DM5HF): the whole log, newest first
    // (at most limit rows; a search narrows it by call), each row's full
    // record for the edit dialog, and a contact sent again to the logging
    // programs (WSJT-X UDP, Logger32; not the online logbooks, which keep
    // their own queue). resendQso says whether one was set.
    Q_INVOKABLE QVariantList allQsos(const QString& search, int limit = 500) const;
    Q_INVOKABLE QVariantMap qsoFull(const QVariantMap& row) const;
    Q_INVOKABLE bool resendQso(const QVariantMap& record);
    Q_INVOKABLE QStringList qsoLogbooks() const;

    bool digiRunning() const;
    bool digiOwnsTx() const;
    bool txSliceInDigu() const { return m_txSliceInDigu; }
    void setDigiRunning(bool on);
    // The active slice's FT8 / FT4 (the FTx tab's buttons and bands); each
    // slice has its own (roadmap 96), the TX by the TX slice's.
    QString digiProtocol() const;
    void setDigiProtocol(const QString& protocol);
    QString digiTxProtocol() const;
    bool digiSliceIsFt4(const SliceModel* slice) const;
    // FT4 or FT8 chosen per slice id while connected (a slice on a
    // protocol's dial frequency starts in that protocol).
    QHash<int, bool> m_sliceFt4;
    int digiTxHz() const { return m_digiTxHz; }
    void setDigiTxHz(int hz);
    int digiTxLevelDb() const { return m_digiTxLevelDb; }
    void setDigiTxLevelDb(int db);
    bool digiAutoCq() const { return m_digiAutoCq; }
    bool pskReporter() const { return m_pskReporterOn; }
    bool ftxKeepTx() const;
    void setFtxKeepTx(bool on);
    void setPskReporter(bool on);
    QString pskReporterStatus() const;
    QString pskReporterAntenna() const;
    void setPskReporterAntenna(const QString& text);
    QString pskReporterRig() const;
    void setDigiAutoCq(bool on);
    bool digiAutoAnswer() const { return m_digiAutoAnswer; }
    void setDigiAutoAnswer(bool on);
    int digiPresenceMin() const { return m_digiPresenceMin; }
    void setDigiPresenceMin(int minutes);
    int digiAnswerCalls() const { return m_digiAnswerCalls; }
    bool digiSkipTx1() const { return m_digiSkipTx1; }
    void setDigiSkipTx1(bool on);
    void setDigiAnswerCalls(int calls);
    bool digiHound() const { return m_digiHound; }
    void setDigiHound(bool on);
    bool digiHoundAllHz() const { return m_digiHoundAllHz; }
    void setDigiHoundAllHz(bool on);
    // Seconds left before the presence limit stops the automatic QSOs.
    Q_INVOKABLE int digiPresenceLeft() const;
    // A touch, a click or a key on the app: the operator is there.
    void noteOperator();
    QString digiCqParity() const { return m_digiCqParity; }
    void setDigiCqParity(const QString& parity);
    QString digiAfterRr73() const;
    void setDigiAfterRr73(const QString& value);
    QString digiCqTarget() const { return m_digiCqTarget; }
    void setDigiCqTarget(const QString& target);
    QStringList digiCqTargets() const { return m_digiCqTargets; }
    bool digiCqDirectable() const;
    // Adds a choice (false if FT8 cannot carry it), or removes one.
    Q_INVOKABLE bool addDigiCqTarget(const QString& target);
    Q_INVOKABLE void removeDigiCqTarget(const QString& target);
    QVariantMap digi() const;
    QVariantList digiDecodes() const { return m_digiDecodes; }
    // The FTx tab's Clear (roadmap 369, Ranjith VU2OY; JTDX's Erase): every
    // decode goes from the list; decoding goes on.
    Q_INVOKABLE void clearDigiDecodes();
    QString digiFilter() const { return m_digiFilter; }
    void setDigiFilter(const QString& filter);
    bool digiListScroll() const;
    void setDigiListScroll(bool on);
    bool digiListScrollChosen() const;
    QVariantList digiFrequencies() const;
    // Calls CQ in the next slot, and keeps calling until someone answers.
    Q_INVOKABLE void digiCallCq();
    // Tests: transmissions only simulated (no PTT, no audio: the QSO logic
    // runs against real decodes without RF), and decodes fed in by hand
    // (on the TX slice unless they say otherwise).
    void setDigiDryRun(bool on) { m_digiDryRun = on; }
    void digiInjectDecodes(QVariantList rows);
    // Answers the station of a decode (an index into digiDecodes).
    Q_INVOKABLE void digiAnswer(int index);
    // Stops transmitting at once and ends the QSO.
    Q_INVOKABLE void digiHalt();
    void haltAutoTransmit(const QString& why);  // roadmap 514
    // Tunes to the protocol's dial frequency on a band, in DIGU.
    Q_INVOKABLE void digiTune(double mhz);
    // A test: one decode as if heard now (ShotPlan's digiheard), `ago` whole
    // periods back.
    void testDigiHeard(const QString& text, int freqHz, int snr, int ago);
    // Fits the display to the audio band (4 kHz), for picking a TX tone.
    Q_INVOKABLE void digiZoom();
    // Moves the TX audio frequency to the clearest spot (200-2800 Hz) among
    // the stations heard in the last minute on the TX slice, in the slot CQ
    // goes out in when one is chosen; says where on the status line.
    Q_INVOKABLE void digiFindFreeTx();
    // Moves FT8 / FT4 to the active slice by making it the TX slice (a tap
    // in its passband, a band button).
    Q_INVOKABLE void digiBindActiveSlice();

    bool radeAvailable() const;
    bool radeActive() const;
    void setRadeActive(bool on);
    QVariantMap radeStatus() const;
    QString radeVersion() const;
    QVariantMap radeVoice() const;
    Q_INVOKABLE void setRadeVoice(const QString& key, int value);
    QVariantMap uiColours() const { return m_uiColours; }
    Q_INVOKABLE void setUiColour(const QString& key, const QString& colour);
    void setRadeVersion(const QString& version);
    bool freedvReporter() const { return m_freedvReporterOn; }
    void setFreedvReporter(bool on);
    QString freedvMessage() const { return m_freedvMessage; }
    void setFreedvMessage(const QString& message);
    QString freedvStatus() const;
    QVariantList freedvStations() const { return m_freedvStations; }
    QString freedvShow() const { return m_freedvShow; }
    QString freedvOrder() const { return m_freedvOrder; }
    bool freedvNow() const { return m_freedvNow; }
    void setFreedvNow(bool now);
    QVariantMap freedvActivity() const { return m_freedvActivity; }
    double freedvMhz() const;
    // For the test plans: a made-up station; an empty call takes them away.
    void freedvTestStation(const QString& call, double mhz, const QString& state, const QString& mode);
    QVariantList freedvHeardBy() const { return m_freedvHeardBy; }
    QVariantMap freedvQsy() const { return m_freedvQsy; }
    void setFreedvShow(const QString& show);
    void setFreedvOrder(const QString& order);
    void freedvHeard(const QString& call, int snr, const QDateTime& at);
    // Why the station SID cannot be asked to this frequency now ("" when it
    // can), and the asking.
    Q_INVOKABLE QString freedvAskBlocked(const QString& sid) const;
    Q_INVOKABLE void freedvAsk(const QString& sid);
    // The waiting request: tuned to, or put away.
    Q_INVOKABLE void freedvQsyDone(bool tune);
    void freedvQsyReceived(const QString& call, double mhz, const QString& sideband, const QString& message);
    // A FreeDV tab shown or hidden (the drawer's and the pinned panel's
    // counted apart): the station list is fetched only while one shows.
    Q_INVOKABLE void freedvViewer(bool shown);
    bool spaceWeatherOn() const;
    void setSpaceWeatherOn(bool on);
    QVariantMap spaceWeather() const { return m_swState; }
    // The FTx tab shown / hidden: the line's data is fetched only meanwhile.
    Q_INVOKABLE void spaceWeatherViewer(bool shown);
    // A hold on the line: where each number comes from and how old it is,
    // as the notice.
    Q_INVOKABLE void showSpaceWeatherSources();
    QVariantMap bandEstimates() const;
    // Render tests: the local K now / before and Kp as if read just now.
    // blockMin: minutes of data in the current 3-hour block (517), -1 the real clock's.
    void setTestSpaceWeather(int kNow, int kPrev, double kp, int blockMin = -1);
    bool freedvLive() const;
    // Tunes to a listed station; RADE comes on when the station uses it.
    Q_INVOKABLE void freedvTune(double mhz, const QString& mode);
    // Contacts with this call before, and whether it is a dupe on this band
    // and mode: {worked, dupe}.
    Q_INVOKABLE QVariantMap workedInfo(const QString& call) const;
    // QRZ.com account for the lookup: the password goes to the platform's
    // secure store, never to the settings. Empty user removes it.
    Q_INVOKABLE void setQrzAccount(const QString& user, const QString& password);
    // Saves the logbook (an empty url turns it off; an empty key keeps the
    // saved one), checks the key and sends what is queued.
    Q_INVOKABLE void setOnlineLog(const QString& url, const QString& key, const QString& stationId);
    // One of the logbook's own stations picked from the list (roadmap 250 b):
    // saved as the Station ID at once and checked as a typed one is.
    Q_INVOKABLE void setOnlineLogStation(const QString& stationId);
    QVariantMap onlineLog() const;
    // Reading the logbook back (Wavelog 1.8 and newer): its QSOs, from every
    // station location, count as worked before. On reads it all, then at
    // each start only the new ones; off forgets them. onlineLogRead() reads
    // what is new now.
    Q_INVOKABLE void setOnlineLogRead(bool on);
    Q_INVOKABLE void onlineLogRead();
    // Roadmap 307 (Ranjith VU2OY): the QSOs waiting for Wavelog / Cloudlog,
    // QRZ.com's logbook and Logger32 sent now (Send now); they are also
    // tried every 5 minutes and when the network changes (a VPN coming up).
    Q_INVOKABLE void sendWaitingQsos();
    // QRZ.com Logbook: the logbook's API key (an empty one keeps the saved
    // key) is checked, then each logged QSO goes there; clearQrzLog() stops
    // it all. Reading back as for Wavelog.
    Q_INVOKABLE void setQrzLogKey(const QString& key);
    Q_INVOKABLE void clearQrzLog();
    Q_INVOKABLE void setQrzLogRead(bool on);
    Q_INVOKABLE void qrzLogRead();
    QVariantMap qrzLog() const;
    // A shared ADIF file picked in the system's picker (iCloud Drive, Google
    // Drive, OneDrive...): read for worked before, each logged QSO added to
    // its end. clearSharedAdif() forgets it (the file stays); sharedAdifRead()
    // reads it again now.
    Q_INVOKABLE void setSharedAdif(const QUrl& url);
    Q_INVOKABLE void clearSharedAdif();
    Q_INVOKABLE void sharedAdifRead();
    QVariantMap sharedAdif() const;
    // "host" or "host:port" (52001 when not given); empty turns it off.
    Q_INVOKABLE void setLogger32(const QString& hostPort);
    QVariantMap logger32() const;
    // "host" or "host:port" (2237 when not given); empty turns it off.
    Q_INVOKABLE void setLoggerUdp(const QString& hostPort);
    QVariantMap loggerUdp() const;
    // One QSO's datagrams: Heartbeat, QSO Logged, Logged ADIF.
    static QList<QByteArray> loggerUdpMessages(const QVariantMap& record);
    // The amplifier's "host" or "host:port" (8080 when not given); empty
    // forgets it. A new address turns reading on.
    Q_INVOKABLE void setAmpAddress(const QString& hostPort);
    Q_INVOKABLE void setAmpOn(bool on);
    // Commands to the amplifier (off by default): only with this on does
    // anything but a reading reach it.
    Q_INVOKABLE void setAmpControl(bool on);
    // Each asks once (the page confirms first) and is refused while the
    // radio transmits; the amplifier's own readback shows the result.
    Q_INVOKABLE void ampSetOperate(bool operate);
    Q_INVOKABLE void ampSelectAntenna(int number);
    Q_INVOKABLE void ampResetError();
    // A tune carrier for the amplifier's own tuner (its API cannot start a
    // tune): STANDBY first, then the radio's TUNE at 4-39 W for up to 20 s,
    // kept on while the app is away (the amplifier's screen over VNC), off
    // once the amplifier has tuned. Asked on the page first.
    Q_INVOKABLE void ampTune();
    Q_INVOKABLE void ampTuneStop();
    QVariantMap amp() const;
    // The KPA1500's "host" or "host:port" (1500 when not given); empty
    // forgets it. A new address turns reading on.
    Q_INVOKABLE void setKpaAddress(const QString& hostPort);
    Q_INVOKABLE void setKpaOn(bool on);
    // Commands to the KPA1500 (off by default) over its TCP connection, as
    // the RF2K-S's: each confirmed on the page first, refused while the
    // radio transmits, shown only as the amplifier reads it back.
    Q_INVOKABLE void setKpaControl(bool on);
    Q_INVOKABLE void kpaSetOperate(bool operate);
    Q_INVOKABLE void kpaSelectAntenna(int number);
    Q_INVOKABLE void kpaSetAtu(bool inLine);
    Q_INVOKABLE void kpaClearFault();
    // The fans' minimum speed, 0-5 (roadmap 103, Rich Yost N2RY): the only
    // command without a question and allowed while transmitting (the fans
    // only cool; the amplifier still speeds them up by its temperature).
    Q_INVOKABLE void kpaSetFanMinimum(int speed);
    // The ATU's full-search tune with the radio's TUNE carrier (10-50 W)
    // until the amplifier shows it done, 20 s at most.
    Q_INVOKABLE void kpaTune();
    Q_INVOKABLE void kpaTuneStop();
    QVariantMap kpa() const;
    // KPA500: "host:port" of its bridge ("" forgets it); each command
    // confirmed on the page first; done when read back.
    Q_INVOKABLE void setKpa500Address(const QString& hostPort);
    Q_INVOKABLE void setKpa500On(bool on);
    Q_INVOKABLE void setKpa500Control(bool on);
    Q_INVOKABLE void kpa500SetOperate(bool operate);
    Q_INVOKABLE void kpa500ClearFault();
    Q_INVOKABLE void kpa500SetFanMinimum(int speed);
    // Its power as its own power button: Off (^ON0;), On (the wake, a lone
    // P) also while it is silent, as it is off.
    Q_INVOKABLE void kpa500SetPower(bool on);
    QVariantMap kpa500() const;
    QVariantMap lux() const;
    bool hasLux() const;
    QStringList luxPorts() const;
    bool serialSupported() const;
    Q_INVOKABLE void setLuxPort(const QString& port);
    Q_INVOKABLE void setLuxOn(bool on);
    Q_INVOKABLE void setLuxControl(bool on);
    Q_INVOKABLE void luxSetOperate(bool operate);
    Q_INVOKABLE void luxSelectAntenna(int number);
    Q_INVOKABLE void refreshLuxPorts() { emit luxChanged(); }
    // KAT500: the same; mode "auto" / "manual" / "bypass"; Tune: its full
    // search with the radio's TUNE carrier (10-100 W), 30 s at most.
    Q_INVOKABLE void setKat500Address(const QString& hostPort);
    Q_INVOKABLE void setKat500On(bool on);
    Q_INVOKABLE void setKat500Control(bool on);
    Q_INVOKABLE void kat500SelectAntenna(int antenna);
    Q_INVOKABLE void kat500SetMode(const QString& mode);
    Q_INVOKABLE void kat500SetBypass(bool bypassed);
    Q_INVOKABLE void kat500ClearFault();
    // Its power (PS1 / PS0), the one command that works with the tuner off.
    Q_INVOKABLE void kat500SetPower(bool on);
    Q_INVOKABLE void kat500Tune();
    Q_INVOKABLE void kat500TuneStop();
    QVariantMap kat500() const;
    // Opens the share sheet with the log as an ADIF file
    // ("OksaSDR-log-<date>.adi"): mail, Files, AirDrop, a logbook app, or
    // TQSL for LoTW. False when there is nothing to share.
    Q_INVOKABLE bool shareQsoLog();
    // Roadmap 244 (Christoph Steinert DM5HF: one log per activation): a
    // new log named name, the one in use filed away under Logs (kept,
    // still counted as worked before); with importFrom (a shared ADIF
    // file just chosen) its QSOs start the new log. A log filed away
    // opened again (the one in use filed in its place) or shared.
    Q_INVOKABLE QString newLogName() const;
    Q_INVOKABLE bool startNewLog(const QString& name, const QUrl& importFrom = QUrl());
    // Roadmap 422: every contact of the log in use deleted at once (asked first).
    Q_INVOKABLE bool deleteAllQsos();
    Q_INVOKABLE bool openLogFile(const QString& file);
    Q_INVOKABLE bool shareLogFile(const QString& file);
    QString qsoLogName() const;
    QVariantList qsoLogFiles() const { return m_pastLogs; }
    // A tap felt in the hand (Haptics.h): "step" for a step button or − / +,
    // "press" and "release" for PTT.
    Q_INVOKABLE void haptic(const QString& kind);
    // Felt taps on or off in this app (View), on by default; the system's own
    // setting still applies when on.
    Q_PROPERTY(bool hapticsOn READ hapticsOn WRITE setHapticsOn NOTIFY hapticsChanged)
    // Roadmap 184: the antenna rotator (MobileEngineRotator.cpp). rotator:
    // set, name, kind, link, known, heading, moving, target, fault, blocked,
    // canStop, note, noteBad (Rotator::state). rotators: the ones set up
    // ({kind, name, address, device}), rotatorNow the chosen one.
    // rotatorOffer: the station a tapped spot offers to turn to ({call,
    // short, long}), empty when none; rotatorStation: the last one, for the
    // panel. An antenna turns only by turnRotator, the operator's own press.
    Q_PROPERTY(QVariantMap rotator READ rotator NOTIFY rotatorChanged)
    Q_PROPERTY(QVariantList rotators READ rotators NOTIFY rotatorsChanged)
    Q_PROPERTY(int rotatorNow READ rotatorNow NOTIFY rotatorsChanged)
    Q_PROPERTY(QVariantMap rotatorOffer READ rotatorOffer NOTIFY rotatorOfferChanged)
    Q_PROPERTY(QVariantMap rotatorStation READ rotatorStation NOTIFY rotatorOfferChanged)
    QVariantMap rotator() const;
    QVariantList rotators() const;
    int rotatorNow() const;
    QVariantMap rotatorOffer() const;
    QVariantMap rotatorStation() const;
    Q_INVOKABLE void setRotator(int index, const QVariantMap& changes);
    Q_INVOKABLE void removeRotator(int index);
    Q_INVOKABLE void chooseRotator(int index);
    // Its favourite headings: {name, az}, eight at most.
    Q_INVOKABLE void setRotatorFavourites(int index, const QVariantList& favourites);
    Q_INVOKABLE bool turnRotator(double azimuth);
    Q_INVOKABLE void stopRotator();
    Q_INVOKABLE void offerRotator(const QString& call);
    Q_INVOKABLE void forgetRotatorOffer();
    // Roadmap 593: a resting mouse shows what a control does (WhatIsThis),
    // on by default.
    Q_PROPERTY(bool mouseHints READ mouseHints WRITE setMouseHints NOTIFY mouseHintsChanged)
    // OksaSDR on the user's watch (roadmap 531): a remote control of this
    // app. possible: this device can have one; fault: why it does not work.
    Q_PROPERTY(bool watchPossible READ watchPossible CONSTANT)
    Q_PROPERTY(bool watchOn READ watchOn WRITE setWatchOn NOTIFY watchChanged)
    Q_PROPERTY(QString watchStatus READ watchStatus NOTIFY watchChanged)
    // PTT on it: 0 off (at first), 1 Hold to talk, 2 Tap on / off, as here; with
    // its own microphone or the one in use here.
    Q_PROPERTY(int watchPtt READ watchPtt WRITE setWatchPtt NOTIFY watchChanged)
    Q_PROPERTY(bool watchMic READ watchMic WRITE setWatchMic NOTIFY watchChanged)
    Q_PROPERTY(bool watchEar READ watchEar WRITE setWatchEar NOTIFY watchChanged)
    Q_PROPERTY(bool watchPlays READ watchPlays NOTIFY watchChanged)
    // Roadmap 495 (Larry Averbeck): an amplifier's and a tuner's state on a
    // meter's name by colour alone (on at first), or with OPER / STBY too.
    Q_PROPERTY(bool meterStateColourOnly READ meterStateColourOnly WRITE setMeterStateColourOnly NOTIFY meterStateColourOnlyChanged)
    // Radio Setup › Amp: the manufacturers chosen to show ("4o3a", "rfkit");
    // a maker with a device set up shows anyway (RadioSetupPage).
    Q_PROPERTY(QStringList ampMakersShown READ ampMakersShown NOTIFY ampMakersChanged)
    QStringList ampMakersShown() const;
    Q_INVOKABLE void toggleAmpMaker(const QString& maker);
    bool essbRecZeroW() const;
    void setEssbRecZeroW(bool on);
    bool hapticsOn() const;
    bool mouseHints() const;
    bool watchPossible() const;
    bool watchOn() const;
    void setWatchOn(bool on);
    QString watchStatus() const;
    int watchPtt() const;
    void setWatchPtt(int how);
    bool watchMic() const;
    void setWatchMic(bool on);
    bool watchEar() const;          // Listen on: Watch
    void setWatchEar(bool on);
    bool watchPlays() const { return m_watchPlays; }    // the receive sound is there now
    void setMouseHints(bool on);
    bool meterStateColourOnly() const;
    void setMeterStateColourOnly(bool on);
    void setHapticsOn(bool on);
    // Roadmap 368 (Ian Gilchrist VK1HF; the user chose: kept on this device,
    // sent by the operator through the mail app): a usage summary counted
    // only while On (off by default), never the call, frequencies or the
    // radio's serial.
    Q_PROPERTY(bool usageOn READ usageOn WRITE setUsageOn NOTIFY usageChanged)
    Q_PROPERTY(QString usageText READ usageText NOTIFY usageChanged)
    bool usageOn() const;
    void setUsageOn(bool on);
    QString usageText() const;
    // 1 a mail app, 2 the share sheet, 0 nothing shown (the address copied).
    Q_INVOKABLE int sendUsage();
    // The summary to the share sheet, for any mail or message app (roadmap
    // 414, Ian Gilchrist VK1HF: he mails from the Gmail app, and Send to the
    // developer opens the system's Mail). False when no sheet could be shown.
    Q_INVOKABLE bool shareUsage();
    Q_INVOKABLE void clearUsage();
    // Adds the contacts of an ADIF file (a file or content URL from the file
    // picker) to the log, skipping those already in it (call, date, time,
    // band, mode). Returns imported, duplicates and error.
    // Starts an import; adifImported(result) follows (imported, duplicates
    // or error).
    Q_INVOKABLE void importAdif(const QUrl& url);
    QString qsoLogLocation() const;
    // The 3D view fell behind the data on this GPU: back to the 2D
    // waterfall, with a notice.
    void disable3DTooSlow();
    // Marks the 3D view running in front, for the hang check at start.
    void update3DGuard();
    Q_INVOKABLE void recallMemory(int index);
    Q_INVOKABLE void saveMemory(const QString& name);
    Q_INVOKABLE void removeMemory(int index);
    // Changes a memory's name, frequency (MHz) and mode; other fields stay.
    // dir "simplex"/"down"/"up" (empty: unchanged), offsetMhz < 0 unchanged,
    // ctcss < 0 unchanged (0 off, 1 on), tone empty: unchanged.
    Q_INVOKABLE void editMemory(int index, const QString& name, double freqMhz, const QString& mode,
                                const QString& dir = QString(), double offsetMhz = -1.0, int ctcss = -1,
                                const QString& tone = QString());
    bool memoriesWritable() const;
    QVariantList tnfs() const;
    bool tnfEnabled() const;
    void setTnfEnabled(bool on);
    bool tnfAvailable() const;
    bool canAddTnf() const;
    bool tnfHasDepth() const;
    // A notch at freqMhz, or at the passband's centre when 0 (as the
    // desktop's +TNF).
    Q_INVOKABLE void addTnf(double freqMhz = 0.0);
    // A notch confirmed in the display's notch panel (a hold on the display
    // or + TNF opens it, nothing is sent until Add): created at freqMhz, then
    // given the panel's width, depth and permanent once the radio reports it
    // (a Flex creates a notch with its frequency only).
    Q_INVOKABLE void addTnfWith(double freqMhz, int widthHz, int depth, bool permanent);
    // + TNF: the display's notch panel at the passband's centre
    // (tnfCreateRequested), to confirm there.
    Q_INVOKABLE void requestTnfCreate();
    // key: freq (MHz), width (Hz), depth (1-3) or permanent (bool).
    Q_INVOKABLE void setTnf(int id, const QString& key, const QVariant& value);
    Q_INVOKABLE void removeTnf(int id);
    QVariantList spots() const;
    bool showSpots() const;
    void setShowSpots(bool on);
    QString spotModes() const;
    QStringList spotSources() const;
    static QString spotSourceKind(const QString& source);
    QVariantMap spotCounts() const;
    int spotsLeftOutByFrom() const;
    QString spotFrom() const;
    void setSpotFrom(const QString& from);
    QVariantMap spotDxcc() const;
    Q_INVOKABLE void setSpotDxccOn(bool on);
    // key dxcc, dxccBand or other; an empty colour puts the default back.
    Q_INVOKABLE void setSpotDxccColour(const QString& key, const QString& colour);
    QVariantMap spotLotw() const;
    Q_INVOKABLE void setSpotLotwOn(bool on);
    Q_INVOKABLE void setSpotLotwDays(int days);
    Q_INVOKABLE void spotLotwUpdateNow();
    QVariantMap spotAlertSettings() const;
    Q_INVOKABLE void setSpotAlertSetting(const QString& key, const QVariant& value);
    QVariantList alertRules() const;
    QString alertStatus() const;
    bool alertClosedPossible() const;
    bool alertClosedHere() const;
    // The new rule's id. A rule with nothing to hunt yet alerts on nothing
    // and is not kept over a restart.
    Q_INVOKABLE QString addAlertRule();
    Q_INVOKABLE void setAlertRule(const QString& id, const QString& key, const QVariant& value);
    Q_INVOKABLE void removeAlertRule(const QString& id);
    Q_INVOKABLE void testAlert();
    // Roadmap 563 e: no alert at all for so many minutes, in the app, behind
    // others and closed; 0 ends it.
    Q_INVOKABLE void muteAlerts(int minutes);
    void muteAlertsUntil(qint64 untilMs);
    // Whether the radio tunes there, its transverters counted (583, 584).
    Q_INVOKABLE bool radioReaches(double mhz) const;
    // The tests: an alert on that station (ShotPlan, "alert CALL MHZ MODE WHY").
    QString testSmartLinkGone(bool onlyAsk);   // the shot plan's smartlinkgone
    void testAlertOn(const QString& call, double mhz, const QString& mode, const QString& why);
    QVariantMap spotAlert() const;
    QVariantList spotAlertQueue() const;
    // Roadmap 172: the waiting alert I becomes the one shown (the shown one waits
    // first in its place) and is tuned to, as its Tune.
    Q_INVOKABLE void tuneQueuedSpotAlert(const QVariantMap& alert);
    QVariantMap spotFeeds() const;
    bool testKeyboard() const { return m_testKeyboard; }
    void setTestKeyboard(bool on, int height = 0)
    {
        if (on != m_testKeyboard || height != m_testKeyboardHeight) {
            m_testKeyboard = on;
            m_testKeyboardHeight = on ? height : 0;
            emit testKeyboardChanged();
        }
    }
    int testKeyboardHeight() const { return m_testKeyboardHeight; }
    // The render tool's stand-ins for what the demo radio cannot show, for
    // layout pictures with no radio at hand: sample decodes in the FTx list
    // (WSJT-X's own example calls), and the waterfall's + Slice / + Pan,
    // which the demo radio has no room for.
    void setTestDecodes(int count);
    // PTT shown ready on a radio that cannot transmit (the demo radio): for
    // a test of where a press on it lands, with "txblock on" before it so
    // that nothing is asked of the radio.
    void setTestTransmitAvailable(bool on);
    bool pressMarks() const { return m_pressMarks; }
    void setPressMarks(bool on);
    QPointF pressMark() const { return m_pressMark; }
    void markPress(const QPointF& at, const QString& under);
    // Where a press on PTT landed, for the log: y pt down from the button's
    // top edge (more than its height: in the room under it that a button
    // above the on-screen keyboard has, PttButton's touchBelow).
    Q_INVOKABLE void notePttPress(double y, double height, double roomBelow);
    // Qt's own hide-the-keyboard gesture (iOS) is kept from the presses
    // that keep the text field (KeyboardGuard.h); asked again whenever the
    // keyboard comes up.
    void guardKeyboard();
    // iOS: right clicks on the items that ask for them (takesRightClick in
    // QML) reach them as the right button (RightClick.h).
    void watchRightClicks();
    void setTestAddButtons(bool on)
    {
        if (on != m_testAddButtons) {
            m_testAddButtons = on;
            emit slicesChanged();
        }
    }
    int testSafeTop() const { return m_testSafeTop; }
    int testSafeBottom() const { return m_testSafeBottom; }
    int testSafeLeft() const { return m_testSafeLeft; }
    int testSafeRight() const { return m_testSafeRight; }
    void setTestSafeArea(int top, int bottom, int left = 0, int right = 0)
    {
        top = qMax(0, top);
        bottom = qMax(0, bottom);
        left = qMax(0, left);
        right = qMax(0, right);
        if (top != m_testSafeTop || bottom != m_testSafeBottom || left != m_testSafeLeft || right != m_testSafeRight) {
            m_testSafeTop = top;
            m_testSafeBottom = bottom;
            m_testSafeLeft = left;
            m_testSafeRight = right;
            emit testSafeAreaChanged();
        }
    }
    // The stand-in keyboard put away by Done, as the real one is.
    Q_INVOKABLE void testKeyboardOff() { setTestKeyboard(false); }
    // key: rbn, psk, heardMe.
    Q_INVOKABLE void setSpotFeed(const QString& key, bool on);
    QVariantList heardMe() const;
    Q_INVOKABLE void clearHeardMe();
    Q_INVOKABLE void dismissSpotAlert();
    Q_INVOKABLE void dismissAllSpotAlerts();
    Q_INVOKABLE void tuneSpotAlert();
    Q_INVOKABLE void setSpotSourceShown(const QString& source, bool shown);
    void setSpotModes(const QString& modes);
    int spotMaxAgeMin() const;
    void setSpotMaxAgeMin(int minutes);
    QVariantMap dxCluster() const;
    QString dxClusterStatus() const;
    QString dxClusterStatusKind() const;
    // key: host, port, callsign or autoConnect.
    Q_INVOKABLE void setDxCluster(const QString& key, const QVariant& value);
    Q_INVOKABLE void connectDxCluster();
    Q_INVOKABLE void disconnectDxCluster();
    // A spot of a station heard (roadmap 67, Christoph Steinert DM5HF): the
    // line the cluster gets ("DX <kHz> <call> <remark>", as the desktop
    // forwards one), empty for a call that is not one; and sending it.
    Q_INVOKABLE QString dxSpotLine(const QString& call, const QString& remark) const;
    Q_INVOKABLE bool sendDxSpot(const QString& call, const QString& remark);
    QString dxSpotStatus() const { return m_first ? m_first->m_dxSpotStatus : m_dxSpotStatus; }
    QString mySig() const;
    void setMySig(const QString& sig);
    QString myRef() const;
    void setMyRef(const QString& ref);
    QString potaSpotStatus() const;
    bool potaSpotOk() const;
    Q_INVOKABLE QVariantMap potaSpotInfo() const;
    Q_INVOKABLE bool sendPotaSpot(const QString& park, const QString& comment);
    QVariantMap parkSpots() const;
    // program: "POTA" or "WWFF".
    Q_INVOKABLE void setParkSpots(const QString& program, bool on);
    QString voiceInputState() const { return m_speechState; }
    QString voiceInputStatus() const { return m_speechStatus; }
    bool voiceInputOffered() const;
    Q_INVOKABLE void voiceInputStart();
    Q_INVOKABLE void voiceInputStop();
    Q_INVOKABLE void voiceInputText(const QStringList& alternatives);
    // A recording (32-bit float mono at rate Hz) to the recogniser as the
    // voice button's own (the render tool's voicewav).
    void voiceInputClip(const QByteArray& floatMono, int rate);
    // Tunes the active slice to a spot (and its mode, as the desktop), and
    // tells the radio it was chosen (for loggers).
    Q_INVOKABLE void tuneToSpot(int index);
    // Roadmap 184: the bearing (short path, degrees) from this station's grid
    // square to the middle of that call's country; -1 without a grid, for a
    // country not certain and for the own one.
    Q_INVOKABLE int bearingToCall(const QString& call) const;
    // Roadmap 559: oksasdr://tune?freq=14.044&mode=CW&call=VK3PF, from another
    // program: the slice in use to that frequency and mode, now or after the
    // next connect. Never transmits (MobileEngineLink.cpp).
    Q_INVOKABLE void openLink(const QUrl& url);
    void cancelLink();
    Q_INVOKABLE void forgetLink();
    Q_INVOKABLE void connectLinkToLastRadio();
    bool linkAsksRadio() const;
    void setLinkAsksRadio(bool on);
    QString linkWaitingText() const;
    // Development (--spot-test): "add" three test spots near the slice on
    // the radio (source OksaSDR-test, 5 min), "clear" removes them.
    void spotTest(const QString& action);
    // Development (--radio-commands): send one command and log the radio's reply.
    void devCommand(const QString& command);
    // Development (render tool "worked"): how a call stands as a CQ on a band
    // and mode: the FTx highlight and New call, the Log tab's worked count
    // and dupe; and the logbook read-back's state.
    QString workedAudit(const QString& call, const QString& band, const QString& modeKey);
    // Development (render tool "qrzinsert"): one test record for CALL to
    // the QRZ.com Logbook queue only (not the app's log, not Wavelog).
    void devQrzInsert(const QString& call);
    // Development (render tool "shared insert="): a test record for CALL to
    // the shared ADIF file only.
    void devSharedInsert(const QString& call);
    // Development (--cwx-test): the CWX sidetone's key-downs and keyed time
    // since the last CWX text started.
    QString cwxSidetoneStats() const;
    int paddleElements() const { return m_paddleElements.load(std::memory_order_relaxed); }
    QStringList globalProfiles() const;
    QString activeGlobalProfile() const;
    QStringList txProfiles() const;
    QString activeTxProfile() const;
    QStringList micProfiles() const;
    QString activeMicProfile() const;
    Q_INVOKABLE void loadProfile(const QString& type, const QString& name);
    // Global: saves (overwrites) under the name. Transmit/mic: creates a new
    // profile from the current settings (the radio cannot overwrite those).
    Q_INVOKABLE void saveProfile(const QString& type, const QString& name);
    Q_INVOKABLE void deleteProfile(const QString& type, const QString& name);
    QVariantMap agcAuto() const;
    // The AGC panel's Auto: the radio's Auto on / off, or the app's
    // measurement started (pressed again: stopped, AGC-T put back).
    Q_INVOKABLE void agcAutoPress();
    // Auto: follow the noise (roadmap 48): AGC-T moved with the noise floor
    // by the slope Auto measured, for every band and mode Auto has measured.
    Q_INVOKABLE void setAgcFollow(bool on);
    QVariantMap midi() const;
    QString midiActivity() const { return m_midiActivity; }
    int digitalMax() const;
    void setDigitalMax(int power);
    QString digitalMaxNote() const { return m_digitalMaxNote; }
    bool bigButtons() const { return m_bigButtons; }
    bool bigKnob() const;
    void setBigKnob(bool on);
    void setBigButtons(bool on);
    bool showDemoRadio() const;
    void setShowDemoRadio(bool on);
    int lanRadioCount() const;
    // Radio Setup › MIDI lists the ports again while it is shown.
    Q_INVOKABLE void midiRefresh();
    Q_INVOKABLE void midiOpen(const QString& port);
    Q_INVOKABLE void midiClose();
    // Learn: the next control moved or pressed on the controller is bound to
    // this function (a knob on the VFO as a relative one).
    Q_INVOKABLE void midiLearn(const QString& paramId);
    Q_INVOKABLE void midiCancelLearn();
    Q_INVOKABLE void midiConflictReplace();
    Q_INVOKABLE void midiConflictLearnAgain();
    Q_INVOKABLE void midiUnbind(const QString& paramId);
    Q_INVOKABLE void midiClearAll();
    // A Ulanzi Dial (D100H, a Bluetooth keyboard; roadmap 83, Christoph
    // Steinert DM5HF) as another controller on Radio Setup › MIDI: on, its
    // knob and keys are learned for the same functions (MobileEngineUlanzi.cpp).
    Q_INVOKABLE void setUlanziOn(bool on);
    // The FlexControl knob on this computer's USB (roadmap 519; Windows and
    // Linux): its serial port ("" none), the knob reversed, the ports again.
    Q_INVOKABLE void setFlexControlPort(const QString& port);
    Q_INVOKABLE void setFlexControlReverse(bool on);
    Q_INVOKABLE void refreshFlexControlPorts();
    // The device's bytes as they come (also the render tool's "flexcontrol").
    void flexControlRead(const QByteArray& data);
    // One key of the dial in the Linux code space (UlanziChordDecoder), value
    // 0 release, 1 press, 2 repeat; -1 = the dial went (released all).
    void ulanziKey(int linuxKey, int value);
    // A SmartSDR ".map" (Lynovation's files for SmartSDR for iOS / macOS) or
    // the desktop's XML profile; replaces the bindings.
    Q_INVOKABLE void midiImport(const QUrl& url);
    // Roadmap 433: the map the app carries for a controller it knows
    // ("starlight": the Hercules DJControl Starlight), its SHIFT layer folded
    // onto the normal controls.
    Q_INVOKABLE void midiUseReadyMap(const QString& name);
    // iPhone / iPad: iOS's Bluetooth MIDI pairing sheet.
    Q_INVOKABLE void midiPair();
    Q_INVOKABLE void setMidiAutoConnect(bool on);
    Q_INVOKABLE void setMidiTransmit(bool on);
    // The display's noise floor (SpectrumItem.noiseFloorDbm): the
    // measurement's quiet-spot check compares the S meter with it.
    Q_INVOKABLE void noteSpectrumFloor(double dbm);
    QStringList appSetups() const;
    QString activeAppSetup() const;
    // Each returns {ok: bool, error: text}; apply also {later: the parts that
    // change at the next start}, import {name}.
    Q_INVOKABLE QVariantMap saveAppSetup(const QString& name);
    Q_INVOKABLE QVariantMap applyAppSetup(const QString& name);
    Q_INVOKABLE QVariantMap deleteAppSetup(const QString& name);
    Q_INVOKABLE QVariantMap exportAppSetup(const QString& name);
    Q_INVOKABLE QVariantMap importAppSetup(const QUrl& url);
    int txFilterLow() const;
    int txFilterHigh() const;
    void setTxFilterLow(int hz);
    void setTxFilterHigh(int hz);
    QStringList eqBandLabels() const;
    bool eqTxEnabled() const;
    bool eqRxEnabled() const;
    QVariantList eqTxBands() const;
    QVariantList eqRxBands() const;
    Q_INVOKABLE void setEqEnabled(bool tx, bool on);
    Q_INVOKABLE void setEqBand(bool tx, int band, int dB);
    Q_INVOKABLE void resetEq(bool tx);
    QStringList cwMemories() const;
    Q_INVOKABLE void setCwMemory(int index, const QString& text);
    Q_INVOKABLE void sendCwMemory(int index);
    bool cwSerialOn() const;
    bool contestOn() const;
    void setContestOn(bool on);
    QString contestName() const;
    void setContestName(const QString& name);
    QString contestExchange() const;
    void setContestExchange(const QString& exchange);
    QString contestExchangeText() const;
    bool contestDupePerMode() const;
    void setContestDupePerMode(bool perMode);
    bool contestReport() const;
    void setContestReport(bool on);
    // The contest log in Cabrillo 3.0, shared: the log in use (empty file)
    // or a filed one (roadmap 334 A).
    Q_INVOKABLE bool shareCabrillo(const QString& file = QString());
    // Roadmap 50, the one-day trial of model C: upstream's KiwiSDR client
    // on the active slice's frequency, mode and filter, its audio into the
    // audio engine as an external Kiwi source. Empty: off. Test path only
    // (the render tool's "kiwi" verb), no UI.
    Q_INVOKABLE void kiwiTrial(const QString& endpoint);
    // The Cabrillo text of ADIF records (also for the test plan).
    QString cabrilloText(const QList<QVariantMap>& records) const;
    void setCwSerialOn(bool on);
    int cwSerialNext() const;
    void setCwSerialNext(int next);
    QString cwSerialText() const;
    void setLocked(bool on);
    Q_INVOKABLE void toggleRecord();
    Q_INVOKABLE void togglePlay();
    bool txPlaybackOn() const { return m_txPlaybackOn; }
    // Start TX Playback, or stop the one running.
    Q_INVOKABLE void toggleTxPlayback();
    void stopTxPlayback(const QString& why);
    bool wfAutoLevel() const { return displayInt("MobileWfAuto", 1) != 0; }
    void setWfAutoLevel(bool on) { setDisplayInt("MobileWfAuto", on ? 1 : 0); }
    bool displayButtonsRight() const { return displayInt("MobileDisplayButtonsRight", 0) != 0; }
    bool distanceMiles() const;
    bool wheelReversed() const { return displayInt("MobileWheelReversed", 0) != 0; }
    void setWheelReversed(bool on) { setDisplayInt("MobileWheelReversed", on ? 1 : 0); }
    bool profileAutoSave() const { return m_session.radioModel().autoSave(); }
    void setProfileAutoSave(bool on);
    // Roadmap 359 (Joe N9VX): the active slice kept in the panadapter's
    // middle however it is tuned, as the desktop's Center Lock; off, the
    // display follows only near its edges (kPanFollowEdge).
    bool centreLock() const { return displayInt("MobileCentreLock", 0) != 0; }
    void setCentreLock(bool on)
    {
        setDisplayInt("MobileCentreLock", on ? 1 : 0);
        if (on) {
            applyCentreLock();
        }
    }
    void applyCentreLock();
    void setDistanceMiles(bool on) { setDisplayInt("MobileDistanceMiles", on ? 1 : 0); }
    void setDisplayButtonsRight(bool on) { setDisplayInt("MobileDisplayButtonsRight", on ? 1 : 0); }
    QString pttPlace() const
    {
        const int v = displayInt("MobilePttPlace", 0);
        return v == 1   ? QStringLiteral("left")
               : v == 2 ? QStringLiteral("wide")
               : v == 3 ? QStringLiteral("hidden")
                        : QStringLiteral("right");
    }
    void setPttPlace(const QString& place)
    {
        setDisplayInt("MobilePttPlace",
                      place == QLatin1String("left")     ? 1
                      : place == QLatin1String("wide")   ? 2
                      : place == QLatin1String("hidden") ? 3
                                                         : 0);
    }
    int wfBlackLevel() const { return displayInt("MobileWfBlack", 50); }
    int spectrumSplit() const { return displayInt("MobileSpectrumSplit", 0); }
    void setSpectrumSplit(int percent) { setDisplayInt("MobileSpectrumSplit", percent <= 0 ? 0 : std::clamp(percent, 10, 90)); }
    void setWfBlackLevel(int v) { setDisplayInt("MobileWfBlack", std::clamp(v, 0, 100)); }
    int wfColorGain() const { return displayInt("MobileWfGain", 50); }
    void setWfColorGain(int v) { setDisplayInt("MobileWfGain", std::clamp(v, 0, 100)); }
    bool traceAutoRange() const { return displayInt("MobileTraceAuto", 1) != 0; }
    void setTraceAutoRange(bool on) { setDisplayInt("MobileTraceAuto", on ? 1 : 0); }
    int traceRefDbm() const { return displayInt("MobileTraceRef", -40); }
    void setTraceRefDbm(int v) { setDisplayInt("MobileTraceRef", std::clamp(v, -140, 0)); }
    int traceRangeDb() const { return displayInt("MobileTraceRange", 90); }
    void setTraceRangeDb(int v) { setDisplayInt("MobileTraceRange", std::clamp(v, 20, 150)); }
    bool spectrum3D() const { return displayInt("MobileSpectrum3D", 0) != 0; }
    void setSpectrum3D(bool on)
    {
        if (on) {
            setDisplayInt("Mobile3DSideViews", kMaxSideViews3D); // in every panadapter again
        }
        setDisplayInt("MobileSpectrum3D", on ? 1 : 0);
    }
    bool noiseFloorLine() const { return displayInt("MobileNoiseFloorLine", 0) != 0; }
    // The trace colours offered: each bright on the dark display and apart
    // from the waterfall's blues, the transmit red and the slice markers.
    Q_INVOKABLE QVariantList traceColors() const
    {
        QVariantList out;
        for (const auto& [name, hex] : kTraceColors) {
            out.append(QVariantMap{{QStringLiteral("name"), QString::fromLatin1(name)},
                                   {QStringLiteral("color"), QColor(QLatin1String(hex))}});
        }
        return out;
    }
    int traceColorIndex() const
    {
        return std::clamp(displayInt("MobileTraceColor", 0), 0, int(std::size(kTraceColors)) - 1);
    }
    void setTraceColorIndex(int i) { setDisplayInt("MobileTraceColor", std::clamp(i, 0, int(std::size(kTraceColors)) - 1)); }
    QColor traceColor() const { return QColor(QLatin1String(kTraceColors[traceColorIndex()].second)); }
    // Roadmap 163 (Larry Averbeck W9FLA, Leon Singh 9Z4BM): a picture of the
    // user's own behind the 2D spectrum, dimmed; a copy of it in the app's data.
    QString displayPicture() const;
    int displayPictureDim() const { return std::clamp(displayInt("MobileDisplayPictureDim", 60), 0, 90); }
    void setDisplayPictureDim(int v) { setDisplayInt("MobileDisplayPictureDim", std::clamp(v, 0, 90)); }
    // The picture, read once and kept while a display shows it; null when none.
    QImage displayPictureImage();
    // The device's photo picker or its documents; false where QML's own
    // file dialog serves (setDisplayPicture follows).
    Q_INVOKABLE bool pickDisplayPicture();
    Q_INVOKABLE bool setDisplayPicture(const QUrl& url);
    Q_INVOKABLE void removeDisplayPicture();
    double noiseFloorEstimateDbm() const { return m_floorEstimateDbm; }
    void setNoiseFloorLine(bool on) { setDisplayInt("MobileNoiseFloorLine", on ? 1 : 0); }
    // The 3D floor (its zero) this many dB under the noise, as the desktop's
    // "3D Floor" (0-24, default 6).
    int spectrum3DFloorDepth() const { return displayInt("Mobile3DFloorDepth", 6); }
    void setSpectrum3DFloorDepth(int v) { setDisplayInt("Mobile3DFloorDepth", std::clamp(v, 0, 24)); }
    // The desktop's 3D Gain (0-100, default 70): the 3D colours' gamma.
    int spectrum3DGain() const { return displayInt("Mobile3DGain", 70); }
    void setSpectrum3DGain(int v) { setDisplayInt("Mobile3DGain", std::clamp(v, 0, 100)); }
    // 3D row smoothing: 0 off (raw rows, as live as the 2D trace), 1 light
    // (a light blend with the previous row only; narrow dips stay), 2 the
    // desktop's (median of three rows, column pass, 40 % previous row).
    int spectrum3DSmoothing() const { return displayInt("Mobile3DSmoothing", 1); }
    void setSpectrum3DSmoothing(int v) { setDisplayInt("Mobile3DSmoothing", std::clamp(v, 0, 2)); }
    // The desktop's limits (kFftSmoothingMaxHalfWidthPx, kFftDecombMaxHz;
    // SpectrumItem.cpp asserts they match).
    static constexpr int kFftSmoothMaxPx = 16;
    static constexpr int kFftDecombMaxHz = 600;
    int fftSmoothing() const { return std::clamp(displayInt("MobileFftSmoothing", 0), 0, kFftSmoothMaxPx); }
    void setFftSmoothing(int px) { setDisplayInt("MobileFftSmoothing", std::clamp(px, 0, kFftSmoothMaxPx)); }
    int fftDecombHz() const { return std::clamp(displayInt("MobileFftDecombHz", 0), 0, kFftDecombMaxHz); }
    void setFftDecombHz(int hz) { setDisplayInt("MobileFftDecombHz", std::clamp(hz, 0, kFftDecombMaxHz)); }
    bool analogMeters() const { return analogLeft() && analogRight(); }
    void setAnalogMeters(bool on) { setMeterAnalog(QStringLiteral("left"), on); setMeterAnalog(QStringLiteral("right"), on); }
    // side "left" / "right" (or their lower bars "left2" / "right2").
    QString meterStyle(const QString& side) const;
    Q_INVOKABLE void setMeterStyle(const QString& side, const QString& style);
    QString meterStyleLeft() const { return meterStyle(QStringLiteral("left")); }
    QString meterStyleRight() const { return meterStyle(QStringLiteral("right")); }
    bool analogLeft() const { return meterStyleLeft() == QLatin1String("analog"); }
    bool analogRight() const { return meterStyleRight() == QLatin1String("analog"); }
    Q_INVOKABLE void setMeterAnalog(const QString& side, bool on)
    {
        setMeterStyle(side, on ? QStringLiteral("analog") : QStringLiteral("bar"));
    }
    int meterPeakHold() const { return std::clamp(displayInt("MobileMeterPeakHold", 2), 0, 3); }
    void setMeterPeakHold(int mode) { setDisplayInt("MobileMeterPeakHold", std::clamp(mode, 0, 3)); }
    QStringList pinnedSections() const;
    void setPinnedSections(const QStringList& sections);
    void setCwDecoderEnabled(bool on);
    void markCwDecodedAway(bool away);
    QString cwDecodedText() const { return m_cwDecodedText; }
    QString cwStrip() const { return m_cwStrip; }
    QString workedCall() const { return m_workedCall; }
    void setWorkedCall(const QString& call)
    {
        const QString c = call.trimmed().toUpper();
        if (c != m_workedCall) {
            m_workedCall = c;
            m_workedCallSince = c.isEmpty() ? QDateTime() : QDateTime::currentDateTimeUtc();
            emit workedCallChanged();
        }
    }
    // When the call being worked was picked (HHmm UTC), the QSO's start for
    // the Digi tab's Log (it logged the moment Log was pressed, minutes
    // after the QSO began); empty after an hour or with no call.
    Q_INVOKABLE QString workedCallTimeOn() const
    {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        return m_workedCallSince.isValid() && m_workedCallSince.secsTo(now) < 3600
                   ? m_workedCallSince.toString(QStringLiteral("HHmm")) : QString();
    }
    qint64 cwStripStart() const { return m_cwStripStart; }
    void appendCwDecoded(const QString& text);
    QStringList cwCalls() const { return m_cwCallsCache; }
    QString cwDecodedTail() const { return m_cwDecodedText.right(600); }
    QStringList heardCallsIn(const QString& text) const;
    // Development (--cw-text): text as if the CW decoder had received it.
    // Development: QSOs printed to the app log, not written or sent.
    void setQsoLogDryRun(bool on) { m_qsoLogDryRun = on; }
    void addCwDecodedForTest(const QString& text)
    {
        appendCwDecoded(text);
        emit cwDecoderChanged();
    }
    // Development (render tool `status`): a status line as if the radio
    // had sent it, for hardware not at hand (a USB cable).
    // A value "$OWN" stands for this app's client handle (a slice of its own,
    // e.g. more slices than the radio has free, for the Slices block's rows).
    void injectStatusForTest(const QString& object, QMap<QString, QString> kvs)
    {
        // This app's handle as its own panadapter carries it.
        QString own;
        if (m_slice) {
            if (const PanadapterModel* pan = m_session.radioModel().panadapter(m_slice->panId())) {
                own = pan->clientHandle();
            }
        }
        for (auto it = kvs.begin(); it != kvs.end(); ++it) {
            if (it.value() == QLatin1String("$OWN")) {
                it.value() = own;
            }
        }
        m_session.radioModel().handleStatusForTest(object, kvs);
    }
    // Development (render tool `record`): the RX audio as the speaker gets
    // it (stereo float32 and its rate, after the app's own DSP), for a
    // video's sound. Empty stops it.
    void setRxAudioTestSink(std::function<void(const QByteArray&, int)> sink);
    // RADE's decoded speech (24 kHz stereo float32), which the speaker mixes
    // in; set before RADE starts.
    void setRxSpeechTestSink(std::function<void(const QByteArray&)> sink) { m_rxSpeechTestSink = std::move(sink); }
    int cwDecoderSensitivity() const;
    void setCwDecoderSensitivity(int sens);
    // Development: letters shown / dropped by the sensitivity since start.
    QString cwDecoderCounts() const
    {
        QStringList bins;
        for (int b : m_cwCostBins) {
            bins << QString::number(b);
        }
        return QStringLiteral("%1 shown, %2 dropped, cost tenths [%3]").arg(m_cwShown).arg(m_cwDropped).arg(bins.join(QLatin1Char(' ')));
    }
    QString cwDecoderStats() const { return m_cwDecoderStats; }
    // The active slice's tuning step (radio-reported), Hz.
    int stepHz() const;
    QList<int> stepList() const;
    // The operator's step for the active slice (the desktop's STEP control).
    Q_INVOKABLE void setStepHz(int hz);
    QVariantList stations() const;
    QVariantMap stationConflict() const { return m_stationConflict; }
    // Ends another station's session on the radio (multiFLEX), freeing its
    // slices and panadapters. Never this app's own.
    Q_INVOKABLE void disconnectStation(int handle);
    Q_INVOKABLE void requestStations() { emit stationsRequested(); }
    // what: "gain" (0-100), "pan" (0-100, 50 centre) or "mute" (0/1).
    Q_INVOKABLE void setSliceAudio(int sliceId, const QString& what, double value);
    QVariantMap phone() const;
    Q_INVOKABLE void setPhone(const QString& key, int value);
    // MOX: transmit latched on until pressed again (the desktop's MOX).
    Q_INVOKABLE void toggleMox();
    QVariantList dvkSlots() const;
    QString dvkState() const;
    bool dvkOnRadio() const;
    // A SmartSDR+ feature the radio's license status allows (true until the
    // radio has reported it).
    bool radioFeatureLicensed(const QString& feature) const;
    int dvkActiveId() const;
    // Tap again to stop. Play transmits; record and preview do not.
    Q_INVOKABLE void dvkPlay(int id);
    Q_INVOKABLE void dvkRecord(int id);
    Q_INVOKABLE void dvkPreview(int id);
    Q_INVOKABLE void dvkStop();
    Q_INVOKABLE void dvkClear(int id);
    Q_INVOKABLE void dvkRename(int id, const QString& name);
    bool macroRepeat() const { return m_macroRepeat; }
    void setMacroRepeat(bool on);
    int macroRepeatGap() const;
    void setMacroRepeatGap(int seconds);
    QString macroRepeatSlot() const;
    double macroRepeatDueAt() const { return m_repeatDueAt; }
    // Ends a running repeat (the switch stays as it is).
    Q_INVOKABLE void cancelMacroRepeat(const QString& reason);
    // F1-F12 (⌘ / Ctrl with 1-9 and 0 as F1-F10) and Esc as the operating
    // page takes them, for the page and the Log tab's fields alike: the CW
    // memories in CW, the Digi macros in RTTY / PSK (F1-F8), the voice keyer
    // in voice modes; Esc stops them all. False for any other key.
    Q_INVOKABLE bool operateKey(int key, int modifiers, bool autoRepeat = false);
    // The screen reader's cursor to what a button opened (MobileEngineScreenReader.cpp):
    // into ITEM, to its first element with a name (preferSelected: the
    // chosen one, a chooser's current choice, when there is one). Only the
    // screen reader's cursor moves, not the keyboard focus (Space, the arrows);
    // the desktop build on a Mac moves the keyboard focus, as VoiceOver there
    // follows nothing else.
    Q_INVOKABLE void screenReaderFocus(QQuickItem* item, bool preferSelected = false);
    // Every popup the window's overlay shows from now on takes the screen
    // reader's cursor in, as a dialog does: a modal one, or one with
    // screenReaderFollows: true (screenReaderFollows: false keeps it out);
    // to its screenReaderStart item when it has one, else as above with
    // preferSelected. Main.qml calls it once with Overlay.overlay.
    Q_INVOKABLE void followPopups(QQuickItem* overlay);
    // The item a press at this point of ITEM's window would meet, topmost
    // first; null when there is none (WhatIsThis.qml).
    Q_INVOKABLE QQuickItem* itemAt(QQuickItem* item, qreal x, qreal y) const;
    // What the item is, for its explanation (WhatTexts): the QML file it is
    // written in, without .qml ("TxControls"), and the name and the
    // description a screen reader has of it. Read only: asking an item for
    // its Accessible in QML would make it one.
    Q_INVOKABLE QVariantMap itemSays(QQuickItem* item) const;
    // Esc on the page (OperateKeys): the popup opened last of those still
    // open whose closePolicy has CloseOnEscape closes (a chooser, a dialog,
    // Radio Setup, the Controls drawer). True if one did.
    Q_INVOKABLE bool closeTopPopup();
    // Radio RF power setting (Flex rfpower, 0..100).
    int rfPower() const;
    void setRfPower(int power);
    // Client-side gain on this device's microphone, 0..100 (PcMicGain).
    double micGainDb() const;
    void setMicGainDb(double db);
    double micLevelDbfs() const { return m_micLevelDbfs; }
    double micPeakDbfs() const { return m_micPeakDbfs; }
    bool micMeterLive() const;
    // A shown TX tab holds this device's microphone open, so its Mic meter
    // moves before transmitting and the level can be set (as the desktop and
    // SmartSDR, which meter the mic in receive too). Nothing is transmitted:
    // the radio keys only on PTT. With the radio's VOX on it is VOX that
    // holds the microphone (voxHoldsMicrophone), and only when VOX may key.
    Q_INVOKABLE void holdMicCheck(QObject* holder, bool on);
    // The eSSB recorder (roadmap 450).
    QVariantList essbSlots() const;
    bool essbRecording() const { return m_essbRecordingNow; }
    bool essbRadioSource() const;
    bool essbRadioSaving() const { return m_essbRadioStage == EssbRadioStage::Saving; }
    int essbTarget() const;
    int essbPlaying() const { return m_essbPlayingSlot; }
    bool essbPlayCurrent() const;
    void setEssbPlayCurrent(bool on);
    // Rec: start, or stop and keep the recording in the target slot.
    Q_INVOKABLE void essbRecord();
    // A slot tapped: an empty one becomes the target; a recorded one plays
    // (another playing switches to it at the same point; the one playing
    // stops).
    Q_INVOKABLE void essbTap(int slot);
    Q_INVOKABLE void essbRename(int slot, const QString& name);
    // The eSSB settings the slot was recorded with, back on the tab.
    Q_INVOKABLE void essbUseSettings(int slot);
    Q_INVOKABLE void essbClear(int slot);
    QVariantList essbSaved() const;
    QString essbSavedPlaying() const { return m_essbSavedPlaying; }
    Q_INVOKABLE void essbSave(int slot);
    Q_INVOKABLE void essbPlaySaved(const QString& id);
    Q_INVOKABLE void essbShareSaved(const QString& id);
    Q_INVOKABLE void essbDeleteSaved(const QString& id);
    // Recording and playback stop (PTT, a disconnect, the test plan).
    Q_INVOKABLE void essbStopAll(const QString& why);
    // A Mic meter face showing (MeterView): in receive this device's
    // microphone audio is run through the voice chain and measured only while
    // one does (roadmap 319 b). It opens no microphone.
    Q_INVOKABLE void watchMicLevel(QObject* watcher, bool on);
    QVariantMap txChain() const;
    Q_INVOKABLE void setTxChain(const QString& key, const QVariant& value);
    double compReductionDb() const;
    double forwardPowerW() const { return m_forwardPowerW; }
    int ratedPowerW() const;
    double swr() const { return m_swr; }
    bool swrValid() const { return m_swrValid; }
    // Radio actually on the air (MOX, tune, ATU, VOX); TX-only meters show
    // a value only then.
    bool radioTransmitting() const;
    bool rfPowerIsPercent() const;
    // TX power for the log (ADIF TX_PWR), in watts, 0 when unknown: the last
    // transmission's measured peak (the amplifier's when a linked one is in
    // Operate), else the setting where it is watts.
    int loggedTxPowerW() const;
    // The radio's "Show TX in waterfall" (transmit show_tx_in_waterfall, as
    // SmartSDR's): this app draws its own transmission there only when on.
    bool showTxInWaterfall() const;
    double compressionDb() const { return m_compressionDb; }
    double alcDbfs() const { return m_alcDbfs; }
    bool alcAvailable() const { return m_alcAvailable; }
    double paTempC() const { return m_paTempC; }
    bool hasPaTemp() const;
    double supplyVolts() const { return m_supplyVolts; }
    bool hasSupplyVolts() const;
    bool hasMainFan() const { return m_hasMainFan; }
    double mainFanRpm() const { return m_mainFanRpm; }
    double mainFanMaxRpm() const { return m_mainFanMaxRpm; }
    bool mainFanLive() const { return m_mainFanLive; }
    // Selectable meters for the two meter faces, remembered on the device.
    QStringList meterKinds() const;
    // The kinds one meter offers: Power, SWR, ALC and Comp only in transmit
    // (the radio reads them only then), Mic only on the left meter (the tablet's side
    // panel, where the TX tab is, covers the right one).
    Q_INVOKABLE QStringList meterKindsFor(const QString& side, bool tx) const;
    QString meterLeft() const;
    void setMeterLeft(const QString& kind);
    QString meterRight() const;
    void setMeterRight(const QString& kind);
    QString meterLeftTx() const { return meterChoice("MobileMeterLeftTx", "SWR"); }
    QString meterRightTx() const { return meterChoice("MobileMeterRightTx", "Power"); }
    // The lower bars: by default what the other faces do not show.
    QString meterLeft2() const;
    QString meterLeft2Tx() const { return meterChoice("MobileMeterLeft2Tx", "Mic"); }
    QString meterRight2() const;
    QString meterRight2Tx() const { return meterChoice("MobileMeterRight2Tx", "ALC"); }
    QString meterLeft3() const { return meterChoice("MobileMeterLeft3", "PA temp"); }
    QString meterLeft3Tx() const { return meterChoice("MobileMeterLeft3Tx", "Comp"); }
    QString meterLeft4() const { return meterChoice("MobileMeterLeft4", "Volts"); }
    QString meterLeft4Tx() const { return meterChoice("MobileMeterLeft4Tx", "ALC"); }
    QString meterRight3() const { return meterChoice("MobileMeterRight3", "PA temp"); }
    QString meterRight3Tx() const { return meterChoice("MobileMeterRight3Tx", "SWR"); }
    QString meterRight4() const { return meterChoice("MobileMeterRight4", "Volts"); }
    QString meterRight4Tx() const { return meterChoice("MobileMeterRight4Tx", "Comp"); }
    QString meterBig1() const { return meterChoice("MobileMeterBig1", "S"); }
    QString meterBig1Tx() const { return meterChoice("MobileMeterBig1Tx", "Power"); }
    QString meterBig2() const { return meterChoice("MobileMeterBig2", "Volts"); }
    QString meterBig2Tx() const { return meterChoice("MobileMeterBig2Tx", "SWR"); }
    // side "left"/"right" (the lower bars "left2"/"right2", Big buttons'
    // "big1"/"big2"), tx: the transmit choice instead of the receive one.
    Q_INVOKABLE void setMeter(const QString& side, bool tx, const QString& kind);

    // Tune carrier and the radio's ATU. Both transmit, so both go through
    // the local TxController (Activity::Tune / ::Atu) like PTT.
    bool tuning() const;
    bool tuneAvailable() const;
    int tunePower() const;
    void setTunePower(int power);
    bool hasTuner() const;
    bool hasTunerMemories() const;
    QString atuStatusText() const;
    bool atuTuned() const;
    bool atuMemories() const;
    void setAtuMemories(bool on);

    // Radio-side TX audio: speech processor (PROC), monitor, mic level.
    bool procEnabled() const;
    void setProcEnabled(bool on);
    int procLevel() const;
    void setProcLevel(int level);
    int procLevelMax() const;
    bool monitor() const;
    void setMonitor(bool on);
    bool dax() const;
    void setDax(bool on);
    int monitorGain() const;
    void setMonitorGain(int gain);
    int radioMicLevel() const;
    void setRadioMicLevel(int level);

    Q_INVOKABLE void connectToRadio(int row);
    // A FlexRadio by address or host name, for networks where discovery
    // broadcasts do not arrive (iOS needs a multicast entitlement to receive
    // them), a VPN, or a dynamic DNS name.
    Q_INVOKABLE void connectToAddress(const QString& host);
    Q_INVOKABLE void signInSmartLink(const QString& email, const QString& password);
    Q_INVOKABLE void requestSmartLinkPasswordReset(const QString& email);
    QVariantMap smartLinkReset() const { return m_smartLinkReset; }
    Q_INVOKABLE void signOutSmartLink();
    // Connect to the radio at `index` in smartLinkRadios.
    Q_INVOKABLE void connectSmartLinkRadio(int index);
    // Make the account at `index` in smartLinkAccounts the active one (its
    // kept sign-in, or the sign-in form with its e-mail); not while a
    // remote session is open.
    Q_INVOKABLE void switchSmartLinkAccount(int index);
    // The radio at `index` in smartLinkRadios in or out of the favourites.
    Q_INVOKABLE void toggleSmartLinkFavourite(int index);
    Q_INVOKABLE void removeSmartLinkFavourite(int index);
    // Edit my radios (the simple start page): a favourite moved in the list,
    // and a name of its own on this device ("" gives the radio's back).
    Q_INVOKABLE void moveSmartLinkFavourite(int from, int to);
    Q_INVOKABLE void renameSmartLinkFavourite(int index, const QString& alias);
    QString smartLinkAlias(const QString& serial) const;
    bool simpleStart() const;
    void setSimpleStart(bool on);
    QString lastRadioKey() const;
    QString lastRadioName() const;
    bool callsPad() const;
    bool cwTune() const;
    void setCwTune(bool on);
    QVariantMap cwTuneNow() const { return m_cwTuneNow; }
    void setCallsPad(bool on);
    QString scratchCalls() const;
    void setScratchCalls(const QString& json);
    // Connect to a favourite: its account made active first if it is not,
    // then its radio once the account's list has it.
    Q_INVOKABLE void connectSmartLinkFavourite(int index);
    // Answer to stationConflict: disconnect that station and connect, or 0
    // to cancel the connect.
    Q_INVOKABLE void resolveStationConflict(int handle);
    // Answer to certificateChanged: trust the radio's new certificate or not.
    Q_INVOKABLE void answerCertificate(bool accept);
    // Development aid (--demo): connect once the simulator entry appears.
    void connectToDemoWhenListed();
    // why: what asked for it (the Disconnect button, the ⋯ menu, ...), logged
    // as the session's end (roadmap 138).
    Q_INVOKABLE void disconnectRadio(const QString& why = QString());
    // Hold-to-talk: true keys through the local TxController, false releases
    // that same input. Every disconnect or loss of foreground also releases.
    // `reason` names the release in the log ("released", "touch cancelled").
    Q_INVOKABLE void setPtt(bool down, const QString& reason = QString());
    // Tune carrier on/off (latched, like the desktop TUNE button).
    Q_INVOKABLE void toggleTune();
    // TUNE with the radio's two-tone test signal; its own tune mode back
    // when the tune ends (the T key with Shift).
    Q_INVOKABLE void toggleTwoToneTune();
    // ATU: start a tune cycle, or bypass when already tuned on this frequency.
    Q_INVOKABLE void atuPressed();
    // An ATU tune cycle even when tuned here already (the A key).
    Q_INVOKABLE void atuTune();
    // Ends every transmission this client keyed (PTT, tune, ATU cycle);
    // keepAmpTune leaves the amplifier's tune carrier (ampTune) running.
    // keepFtx (roadmap 317): an FT8 / FT4 QSO, Answer CQ and a wait are left
    // as they are (the caller pauses or ends them by the app's state).
    Q_INVOKABLE void stopTransmit(const QString& reason, bool keepAmpTune = false, bool keepFtx = false);
    // Switch the radio's transmit audio input to this device's microphone.
    Q_INVOKABLE void useDeviceMicrophone();
    // The radio's own microphone input: the last one used before PC, else MIC.
    Q_INVOKABLE void useRadioMicrophone();
    bool audioOnRadio() const;
#ifdef OKSASDR_LIVE_TRANSLATION
    QObject* translation() const;
    // The render tool's rxwav: this sound in the place of the received one,
    // for the live translation only (a WAV file, 16 bits).
    bool translationTest(const QString& wavFile);
#endif
    void setAudioOnRadio(bool radio);
    bool audioRouteSelectable() const;
    bool canUseRadioMicrophone() const;
    bool usingDeviceMicrophone() const;
    bool voxHoldsMicrophone() const { return m_voxMicOpen; }
    // Dev/screenshot runs: leave the radio's mic input alone.
    void setMicDefaultEnabled(bool enabled) { m_micDefaultEnabled = enabled; }
    // Screenshots for public pages: the radio's serial number reads "(hidden)".
    void setRedactIdentity(bool on) { m_redactIdentity = on; }
    // Knobs, MIDI and mapped keys come to the first engine: they turn the
    // radio whose page is in view (413 a).
    MobileEngine* radioInView() { return !m_first && m_peer && m_outOfView ? m_peer.data() : this; }
    // Tune, recentring the pan when the target lies outside it.
    Q_INVOKABLE void tuneTo(double mhz);
    // A typed frequency: tuned, and the view centred on the passband (the
    // user, 2026-11-07: a chosen frequency puts the filter in the middle).
    Q_INVOKABLE void tuneToCentred(double mhz);
    // A drag on the display: no centring after it.
    Q_INVOKABLE void cancelCentring();
    // Band change through the radio's band stack (Flex), which restores the
    // last frequency and mode used on that band.
    Q_INVOKABLE void selectBand(const QString& band);
    Q_INVOKABLE void setFilterWidth(int widthHz);
    // Both filter edges (Hz from the carrier), as a drag of an edge on the
    // display sets them; at least 50 Hz apart.
    Q_INVOKABLE void setFilterEdges(int lowHz, int highHz);
    Q_INVOKABLE void selectSlice(int sliceId);
    // The operator's own choice of a slice (its chip, its marker on the
    // waterfall, a MIDI Select slice): selectSlice, and with txFollowsSlice
    // the transmitter moves there too (roadmap 459).
    Q_INVOKABLE void chooseSlice(int sliceId);
    Q_INVOKABLE void addSlice();
    // Split on: a TX slice on the same pan, 1 kHz up in CW, 5 kHz up
    // otherwise, same mode, muted, takes transmit and focus (to tune the TX
    // offset); the RX slice keeps listening. Off: transmit back to the RX
    // slice and the TX slice closes.
    Q_INVOKABLE void toggleSplit();
    // Split with the TX slice this many kHz up (the desktop's Split Up 1/5/10);
    // 0 = the mode's default (1 kHz CW, 5 kHz voice). Off when split is on.
    Q_INVOKABLE void toggleSplitUp(int khz);
    // Split by any distance in Hz, down too (roadmap 80: "Other…").
    Q_INVOKABLE void toggleSplitUpHz(int hz);
    // The pan's display settings, as the desktop's overlay menu: average
    // (0-100), fps (5-60), wfRate (1-100, the waterfall's speed), bandZoom.
    QVariantMap panDisplay() const;
    Q_INVOKABLE void setPanDisplay(const QString& key, int value);
    bool splitActive() const;
    QString splitMethod() const;
    void setSplitMethod(const QString& method);
    bool splitAvailable() const;
    Q_INVOKABLE void removeSlice(int sliceId);
    Q_INVOKABLE void makeTxSlice(int sliceId);
    // Roadmap 282 (Alexander DL5VZ, QO-100; as the Maestro's): the follower
    // slice keeps the offset it has now from the leader as the leader is
    // tuned. A leader of -1 ends it.
    Q_INVOKABLE void setSliceFollow(int followerId, int leaderId);
    // A new panadapter (with its own slice, created by the radio's defaults).
    Q_INVOKABLE void addPanadapter();
    Q_INVOKABLE void setAudioOutputId(const QString& id);
    // Setup at a tab, from a control that is not on the page holding it
    // (the Log tab's Logbooks…, roadmap 95).
    Q_INVOKABLE void openSetup(int section);
    // A Radio Setup section that is the app's, not a radio's: with two radios
    // it opens on the first one's page (413 a).
    Q_INVOKABLE bool setupIsFirsts(int section) const;
    Q_INVOKABLE void setAudioInputId(const QString& id);
    bool audioDevicesChoosable() const;
    QVariantList audioOutputs() const;
    QVariantList audioInputs() const;
    // Closes this client's panadapters other than the one shown (and the
    // slices on them).
    Q_INVOKABLE void closeOtherPanadapters();
    // Roadmap 566: one panadapter, its slices with it (the Maestro's arrow
    // down); and its arrow up, a second panadapter: with A and B both open
    // no third slice comes with it.
    Q_INVOKABLE void closePanadapter(const QString& panId);
    Q_INVOKABLE void addMaestroPanadapter();
    // The two panadapters the Maestro layout shows, in their order; empty
    // with one, or in another layout. RX A and RX B move a slice between
    // them.
    Q_INVOKABLE void setMaestroPans(const QStringList& ids) { m_maestroPans = ids; }
    // Straight key: down while held. Every release path also keys up.
    Q_INVOKABLE void setCwKey(bool down, const QString& reason = QString());
    // True when the radio's keyer took the text.
    Q_INVOKABLE bool sendCwx(const QString& text);
    // Live mode: one character to the keyer as it is typed.
    Q_INVOKABLE void sendCwxChar(const QString& ch);
    Q_INVOKABLE void stopCwx();
    Q_INVOKABLE void clearCwDecoded();
    // Tune by whole tuning steps, landing on the step grid.
    Q_INVOKABLE void tuneBySteps(int steps);
    // Step button: move by hz, landing on a multiple of |hz|. Off the grid
    // the first press only reaches the next grid point in that direction
    // (14.100002 +10 Hz -> 14.100010, -10 Hz -> 14.100000).
    Q_INVOKABLE void tuneByHz(int hz);
    // Tune to a point on the display, rounded to the tuning step.
    Q_INVOKABLE void tuneToSnapped(double mhz);
    // Move the view (pan centre) without retuning; coalesced so a drag sends
    // the radio at most one request per kPanMoveMs.
    Q_INVOKABLE void panTo(double centerMhz);
    // Multiply the pan span by factor (<1 zooms in), centred on the slice.
    Q_INVOKABLE void zoom(double factor);
    // The spectrum view reports its size so the radio sends matching frames.
    Q_INVOKABLE void setPanPixels(int width, int height);

signals:
    void js8Changed();
    void audioPriorityChanged();
    void adaptiveFilterChanged();
    void fmChanged();
    void audioDevicesChanged();
    void setupRequested(int section);
    void bandsChanged();
    void keyboardOnPageChanged();
    void connectionStateChanged();
    void displayActiveChanged();
    void lastErrorChanged();
    void linkWaitingChanged();
    void disconnectCauseChanged();
    void callsignChanged();
    void bandPlanChanged();
    void meterStateColourOnlyChanged();
    void hapticsChanged();
    void mouseHintsChanged();
    void rotatorChanged();
    void rotatorsChanged();
    void rotatorOfferChanged();
    void watchChanged();
    void usageChanged();
    void ampMakersChanged();
    void kpaChanged();
    void kpa500Changed();
    void luxChanged();
    void pskReporterRigChanged();
    void kat500Changed();
    void hintsChanged();
    void hintsRequested();
    void bandPlanRegionChanged();
    void buttonStyleChanged();
    void themeChanged();
    void realLookChanged();
    void textScaleChanged();
    void pttToggleChanged();
    void pttLimitChanged();
    void spaceIsPttChanged();
    // Space let go, whatever item has the keyboard, or the window lost it
    // (roadmap 600).
    void spaceReleased();
    void letterKeysTxChanged();
    void pttKeyChanged();
    void pttButtonChanged();
    void documentPicked(const QString& purpose, const QUrl& url);
    void qsoLogBusyChanged();
    void spotAlertSettingsChanged();
    void alertRulesChanged();
    void alertStatusChanged();
    void spotAlertChanged();
    void spotFeedsChanged();
    void testKeyboardChanged();
    void testSafeAreaChanged();
    void pressMarksChanged();
    void pressMarked();
    void heardMeChanged();
    // A spot's Tune (roadmap 137): the Controls tab for the spot's mode
    // (FTx, Digi, CW) by its section name; open: the alert's Tune opens a
    // closed drawer, a tap on a spot label only switches a shown one.
    void controlsSectionRequested(const QString& name, bool open);
    void layoutEditingChanged();
    void txLockChanged();
    void txFollowsSliceChanged();
    void bandConditionsChanged();
    void spaceWeatherChanged();
    void bandEstimatesChanged();
    void bandStationsChanged();
    void bandMufChanged();
    void audioCompressionChanged();
    void audioRouteNowChanged();
    void networkChanged();
    void performanceChanged();
    void frequencyChanged();
    void modeChanged();
    void modesChanged();
    void afGainChanged();
    void mutedChanged();
    void sMeterChanged();
    void panGeometryChanged();
    void transmittingChanged();
    void workedCallChanged();
    void transmitStateChanged();
    void audioRouteChanged();
    void filterChanged();
    void lastAddressChanged();
    void savedRadiosChanged();
    void stationButtonsChanged();
    void stationStatusChanged();
    void radioTitleChanged();
    void connectAtStartChanged();
    void startConnectChanged();
    void smartLinkResetChanged();
    void connectionCheckChanged();
    void controlsVisibleChanged();
    void controlsDetachedChanged();
    void controlsFloatOpenChanged();
    void controlsSectionChanged();
    void controlsDrawerOpenChanged();
    void tuneRowsChanged();
    void smartLinkChanged();
    void smartLinkRadiosChanged();
    void smartLinkFavouritesChanged();
    void simpleStartChanged();
    void lastRadioChanged();
    void callsPadChanged();
    void cwTuneChanged();
    void cwTuneNowChanged();
    void scratchCallsChanged();
    // The radio presented a different TLS certificate than the one pinned
    // for it; the connect waits for answerCertificate().
    void certificateChanged(const QString& host, const QString& expected, const QString& presented);
    void rfPowerChanged();
    void micGainChanged();
    void txMetersChanged();
    // radioTransmitting, voxHoldsMicrophone and micMeterLive: emitted only
    // when one of them changes (they were on txMetersChanged, which the
    // meters fire dozens of times a second: every binding reading whether
    // the radio transmits ran again with each meter packet).
    void txFlagsChanged();
    void ratedPowerChanged();
    void rfPowerUnitChanged();
    void dspChanged();
    void meterSelectionChanged();
    void tuneStateChanged();
    void atuChanged();
    void txAudioChanged();
    void stepChanged();
    void ritXitChanged();
    void squelchChanged();
    void antennaChanged();
    void antennaNamesChanged();
    void antennaPortsChanged();
    void slicesChanged();
    void sliceIdsChanged();
    void stationsChanged();
    void stationConflictChanged();
    void phoneChanged();
    void panDisplayChanged();
    void dvkChanged();
    void essbRecorderChanged();
    void rxRecChanged();
    void essbRadioSourceChanged();
    void macroRepeatChanged();
    // The connected-stations list was asked for (Radio Setup); the operate
    // page opens it.
    void stationsRequested();
    void cwChanged();
    void spotTapAnswersChanged();
    void cwKeyDownChanged();
    void cwDecoderChanged();
    void cwxTxChanged();
    void sliceFollowsMeChanged();
    void cwxColoursChanged();
    void rttyDecoderChanged();
    void sstvChanged();
    void sstvGalleryChanged();
    void textMacrosChanged();
    void textTxChanged();
    void displayLevelsChanged();
    void lockedChanged();
    void recordPlayChanged();
    void rfGainChanged();
    void memoriesChanged();
    void qsoLogChanged();
    void qsoLogFilesChanged();
    // Another shared ADIF file chosen (roadmap 244): Setup › Logging asks
    // whether a new log starts with it.
    void sharedAdifChosen(const QUrl& url, const QString& name);
    void logBackToCallChanged();
    void adifImported(const QVariantMap& result);
    void digiChanged();
    void radeChanged();
    void radeVoiceChanged();
    void uiColoursChanged();
    // radeStatus alone: with every radeChanged, and for the SNR in between.
    void radeStatusChanged();
    void freedvChanged();
    void freedvStationsChanged();
    void freedvMhzChanged();
    void freedvHeardByChanged();
    void freedvQsyChanged();
    void digiDecodesChanged();
    void cwAutotuneRequested();
    // To the display: the RTTY signal's mark near nearMhz (within halfHz),
    // answered with rttyAutotuneNow. Autotune, and a tap on an RTTY spot
    // (spots give the mark, or the signal's centre).
    void rttyAutotuneRequested(double nearMhz, double halfHz, bool notify);
    // To the display: the centre of the PSK signal near nearMhz (within
    // halfHz), answered with pskTap (a PSK spot, once the display shows it).
    void pskCentreRequested(double nearMhz, double halfHz);
    void digiFilterChanged();
    void digiListScrollChanged();
    void callLookupChanged();
    void stationInfoChanged();
    void lastSpotCallChanged();
    void qrzChanged();
    void onlineLogChanged();
    void qrzLogChanged();
    void lotwChanged();
    void sharedAdifChanged();
    void logger32Changed();
    void loggerUdpChanged();
    void ampChanged();
    void pgxlChanged();
    void tgxlChanged();
    void tunerSwrLastChanged();
    void agChanged();
    void txSliceInDiguChanged();
    void deviceFlagsChanged();
    void driveLimitChanged();
    void apdChanged();
    void tnfsChanged();
    void tnfCreateRequested(double freqMhz);
    void txChainChanged();
    void spotsChanged();
    void spotDxccChanged();
    void spotLotwChanged();
    void dxClusterChanged();
    void dxClusterStatusChanged();
    void dxSpotStatusChanged();
    void myParkChanged();
    void voiceInputChanged();
    // A call heard by the voice button, for the log fields (not logged).
    void voiceHeard(const QString& call, const QString& report);
    void potaSpotChanged();
    void parkSpotsChanged();
    void huntedParksChanged();
    void preTuneChanged();
    void swrSweepChanged();
    void updateChanged();
    void batteryUnrestrictedChanged();
    void batteryNoticeChanged();
    void profilesChanged();
    void appSetupsChanged();
    void agcAutoChanged();
    void noiseFloorEstimateChanged();
    void midiChanged();
    void standbyOnDisconnectChanged();
    void decodeColoursChanged();
    // Frequency entry from an own key or a MIDI button (roadmap 210).
    void frequencyEntryRequested();
    void displayPictureChanged();
    void digitalMaxChanged();
    void bigButtonsChanged();
    void showDemoRadioChanged();
    void lanRadiosChanged();
    void midiActivityChanged();
    void txFilterChanged();
    void eqChanged();
    void cwMemoriesChanged();
    void cwSerialChanged();
    void kiwiChanged();
    void sleepChanged();
    void contestChanged();
    void cwCallsChanged();
    void textCallsChanged();
    void tuneBlocked();
    // Frames of the active panadapter only. Spectrum bins are dBm and span
    // the pan. Waterfall rows are intensities on a backend-dependent scale
    // covering lowMhz..highMhz, which need not equal the pan's range.
    void spectrumFrame(const QVector<float>& binsDbm);
    void waterfallRow(const QVector<float>& bins, double lowMhz, double highMhz);
    // Roadmap 269: the same for a pan not in focus that a view of its own
    // shows (setPanViewPixels); nothing is emitted for a pan no view shows.
    void panSpectrumFrame(const QString& panId, const QVector<float>& binsDbm);
    void panWaterfallRow(const QString& panId, const QVector<float>& bins, double lowMhz, double highMhz);
    // A pan's geometry or RF gain changed (any pan's: the views not in focus).
    void panViewChanged(const QString& panId);
    void panViewsChanged();
    void otherChanged();
    void txRadioChanged();
    // To TwoRadios, which makes and ends the second radio's page.
    void secondRadioWanted(const QString& name, const QString& address);
    void secondRadioEndWanted();
    void pageWanted();
    void displayWanted(QQuickItem* slot);
    void panIdsChanged();
    void shownPanChanged();
    // Roadmap 602: a view went from 3D to 2D as too slow; the others are
    // judged anew after a while.
    void views3DChanged();
    // A profile load reshaping the radio: the GUI thread busy for a while.
    void radioReshaping();

private:
    void startAudio();
    void stopAudio();
    void wireRxAudio();
    void onConnectionStateChanged(bool connected);
    void onSliceAdded(SliceModel* slice);
    void selectActiveSlice();
    void bindSlice(SliceModel* slice);
    void bindPan(PanadapterModel* pan);
    void defaultMicToDevice();
    void recheckConnectMic();
    QString micBeforeAppKey() const;
    void restoreRadioMicOnLeave(const QString& why);
    QString meterChoice(const char* key, const char* fallback) const;
    int displayInt(const char* key, int fallback) const;
    void setDisplayInt(const char* key, int value);
    // Sends the pan's size to the radio; once per pan and width (connect and
    // slice selection used to send it five or six times), always when the
    // radio asks (panDimensionsNeeded: it reset to defaults).
    void sendPanDimensions(const QString& panId, bool force = false);
    QString m_sentPanId;
    // Panadapters not shown, sent narrow: only one is on the screen, and
    // each streamed its FFT and waterfall at the screen's width (roadmap 92:
    // four on the ThinkPad over the cabin's LTE lost a third of every stream).
    QSet<QString> m_narrowPans;
    void narrowHiddenPans(const QString& shownPanId);
    // Roadmap 269: the pans a view not in focus shows, by the width it
    // reported; the width last sent for each pan (the shown one's too), so a
    // swap of focus between two views sends nothing new.
    QHash<QString, int> m_panViewWidths;
    QHash<QString, int> m_sentWidthByPan;
    QTimer m_panViewTimer;
    void sendPanViewWidths();
    // The pan a FFT / waterfall stream id belongs to, among the pans a view
    // not in focus shows; "" for none.
    QString viewedPanForStream(quint32 streamId, bool waterfall) const;
    QStringList m_panIds;
    QString m_shownPanId;
    bool m_severalPanViews{false};
    QElapsedTimer m_3DDropped; // the last step down from 3D
    // The slice last active on each pan (focusPan).
    QHash<QString, int> m_lastSliceOnPan;
    void updatePanIds();
    void closeEmptiedPanadapter(int sliceId);
    int m_sentPanWidth{0};
    qint64 m_sentPanSizeMs{0};
    void setConnectionState(const QString& state);
    void setLastError(const QString& error);
    QString m_lastErrorLogged;
    QString m_linkNotice;   // the notice the radio link's last error gave (roadmap 556)
    qint64 m_lastErrorLoggedMs{0};
    void connectToHostAddress(const QString& entered, const QHostAddress& address);
    void connectWithInfo(const RadioInfo& info, const QString& displayName, const QString& address = {});
    void wireTransmit();
    void wireTxPacketSink();
    void applyTxAudioCapabilities(bool connected, const RadioCapabilities& caps);
    bool ensureMicrophonePermission();
    void startDeviceMicrophoneCapture();
    void stopDeviceMicrophoneCapture(bool force = false);
    void updateMicCheck();
    // Roadmap 319 b: what the open microphone's audio is wanted for now, told
    // to the audio engine (AudioEngine::setTxVoiceNeed) at every change.
    void updateTxVoiceNeed();
    void logTxVoiceRest();
    // After an over with no power (roadmap 596): what the radio itself says
    // of the microphone input and the power, into the log.
    void logOverWithoutPower();
    QElapsedTimer m_noPowerAsked;
    void headsetKeeperTick();
    void retryReceiveOpen(const char* why);
    void reopenRxOnHeadsetLink(qint64 linkUpMs);
    // Roadmap 404: a link lost early with the headset's call link up.
    void callLinkLossCheck();
    void releasePtt(const QString& reason);
    // Roadmap 591: PTT let go by the operator, but the radio stays on the
    // air until the end of the voice has come out of it.
    bool startPttTail(const QString& reason);
    void duckReceive(bool on, const char* why);
    void wireSmartLink();
    void wireCw();
    void updateCwDecoder();
    void updateCwTune();
    void publishCwTune();
    void updateRttyDecoder();
    // Runs the PSK decoder (run) at the chosen speed and carrier, or stops it.
    void updatePskDecoder(bool run);
    void appendRttyDecoded(const QString& text);
    void appendRttyGated(const QString& text, float conf);
    void resetRttyGate();
    // The radio frequency of the received RTTY signal's mark (tuneToRtty the
    // other way round); 0 when RTTY is not being received.
    double rttyMarkMhz() const;
    // The slice frequency that puts a signal's mark (markMhz) on the tones
    // of a way of receiving RTTY ("RTTY", "DIGL", "DIGU").
    double rttyDialFor(const QString& via, double markMhz) const;
    void startWanConnect();
    void connectSmartLinkRadioNow(int index, const QList<quint32>& disconnectHandles);
    void openStationConflict(bool wan, const QString& radio, const QVariantList& clients, bool full = false);
    void askWanStationConflict();
    void setSmartLinkState(const QString& state);

    RadioSession m_session;
    RadioListModel m_radios;
    std::unique_ptr<RadioDiscoverySource> m_discovery;
    bool m_discoveryAway{false}; // in the background since the last listen (roadmap 292)
    QThread* m_audioThread{nullptr};
    AudioEngine* m_audio{nullptr};
    BandPlanManager m_bandPlan;
    // Band plan lock: the plan part the active slice was in (only a move
    // into another part sets the mode), and when the mode last changed (a
    // spot or memory that sets a mode the part allows wins).
    QString m_planRegionAt;
    QElapsedTimer m_modeSetClock;
    void followBandPlanMode();
    void planRegionNow();
    void notePlanModeChoice();
    void judgePlanModeChoice();
    void refusePlanMode(const QString& mode);
    const BandPlanManager::Segment* bandPlanSegmentAt(double mhz) const;
    // Split: the listening and transmitting slices (-1: none); pending while
    // the TX slice is being created.
    // Traffic rate: bytes and time at the last networkDetails() call.
    qint64 m_netRxBytes{0};
    qint64 m_netTxBytes{0};
    qint64 m_netSampleMs{0};
    // A slice refused on the pan the radio restored for this client: one
    // retry per connection on a fresh panadapter (pending until it arrives).
    bool m_sliceRecoveryTried{false};
    bool m_sliceRecoveryPending{false};
    // Slices the operator closed, with their panadapters: when the radio
    // confirms one gone and no slice is left on its panadapter, that closes
    // too (roadmap 127: the app shows one, and an empty one held a slot).
    QHash<int, QString> m_closingSlicePans;
    QString m_audioCodingInUse;
    // Performance sampling (2 s).
    QTimer m_perfTimer;
    QElapsedTimer m_perfClock;
    quint64 m_lastCpuUsecs{0};
    double m_cpuPercent{0.0};
    double m_cpuPercentOfCore{0.0};
    double m_memoryMB{0.0};
    QByteArray m_outputDeviceId;
    QByteArray m_inputDeviceId;
    bool m_outputDeviceApplied{false};
    QTimer m_headsetLinkTimer;
    int m_headsetLinkTicks{0};
    // Roadmap 404: when this session connected, and the sessions in a row
    // lost early with the headset's call link up.
    QElapsedTimer m_connectedClock;
    int m_callLinkLosses{0};
    // Android, a Bluetooth headset as the Auto route (roadmap 201). Its call
    // link is the only way receive reaches a headset used hands-free, and it
    // dropped whenever the microphone closed; only a PTT release took the
    // route again. (Why it dropped was found with roadmap 218: Qt takes its
    // own request for the headset back when a microphone on it closes, and
    // the app's request went with it. Platform.audioManager has the story
    // and the cure.) The keeper looks twice a second: in front the
    // microphone is held open for the link (no switching at PTT, no silence
    // after it); a link that is down is taken again, then let go and taken,
    // and said on the page when nothing brings it back.
    QTimer m_headsetKeeper;
    // A listed headset Android gave no route: said in the log once (roadmap 223).
    bool m_headsetNoRouteSaid{false};
    qint64 m_headsetBadSinceMs{0};
    int m_headsetTries{0};
    bool m_headsetNoticeShown{false};
    bool m_headsetMicHold{false};
    // The app was away from the front with the headset as the route: back in
    // front the route is let go and taken again once (the user's phone: after
    // a visit to the background receive stayed silent in the headset, PTT or
    // not, until Audio output went to Speaker and back to Auto).
    bool m_headsetWasAway{false};
    qint64 m_headsetCycleUntilMs{0};
    // The link has been seen up while this route was in use: only then is a
    // link that is down a drop to mend. A headset or phone that never says
    // its link is up is left as it was before the keeper (the link watch).
    bool m_headsetLinkSeenUp{false};
    // The quick tries for this drop are used up: from then on one try every
    // 20 s for as long as Android lists the headset (roadmap 214).
    bool m_headsetGaveUp{false};
    // When the next try is due (the first 1.5 s into a drop, then 3 s apart;
    // 1 s after one Android answered with no route).
    qint64 m_headsetNextTryMs{0};
    // The headset that was the route is no longer listed by Android, and the
    // phone's own route is in use: looked for every 5 s while the choice is
    // still Auto, and taken when Android lists one again (roadmap 214).
    bool m_headsetLost{false};
    qint64 m_headsetLookAtMs{0};
    // Android, Bluetooth media: when the headset's music device is looked
    // for next (roadmap 219; every 5 s besides the word of a change).
    qint64 m_mediaDeviceLookAtMs{0};
    // A phone call (ringing, in a call, screening): the route is the call's
    // and nothing is asked of Android until it has ended.
    bool m_headsetInCall{false};
    // When the keeper last closed the microphone it held for the link (the
    // app left the front): a link that drops right after that is taken again
    // at once, without the moment a change in progress otherwise gets
    // (roadmap 218).
    qint64 m_headsetMicClosedMs{0};
    // Android: whether a headset's route was in use at the keeper's last
    // look, and whether a phone call is on (roadmap 216: the microphone that
    // stays open follows the route and is not held through a call).
    bool m_headsetRouteSeen{false};
    bool m_phoneCall{false};
    // Receive that could not be opened (AudioEngine::rxOpenFailed): tried
    // again after 5 s, then at twice the wait up to a minute, and when the
    // app comes to the front (roadmap 181 b: an iPad's receive stayed shut
    // after an interruption in the background; 357: no faster than that).
    QTimer m_rxRetryTimer;
    // The slow retry's present wait in ms; 0 while receive is not failing.
    int m_rxRetryMs{0};
    // Android: Qt's default output, to reopen receive when a USB-C or wired
    // headset comes or goes.
    QByteArray m_defaultOutputId;
    bool m_defaultOutputWired{false};
    // The same for the microphone (roadmap 216: it stays open, so it has to
    // be moved when a wired or USB headset is plugged in or out).
    QByteArray m_defaultInputId;
    bool m_defaultInputWired{false};
    // Per-thread CPU (Linux and Android, from /proc/self/task): ticks at
    // the last sample, by thread id.
    QHash<int, quint64> m_threadTicks;
    QStringList m_busyThreads;
    // The radio's microphone input seen last before PC (for The radio's mic).
    QString m_lastRadioMic;
    // Roadmap 253: the input the radio had when this app set PC at connect,
    // put back when the operator leaves (also kept per radio in the settings,
    // for a session the system ended without its Disconnect).
    QString m_micBeforeApp;
    // Roadmap 348: a reconnect within one run sends the connect's PC while
    // the transmit state still holds the last session's input, before
    // "client gui"; the radio then keeps the station's own input (MIC). When
    // it reports another input than PC soon after, PC is sent once more (by
    // then the app is its client), unless the operator picked an input.
    QElapsedTimer m_micDefaultSentClock;
    // Roadmap 349: the tuning lock's notice, once in 2 s.
    QElapsedTimer m_lockNoticeClock;
    bool m_micDefaultResent{false};
    // The connect's switch went out before the radio took the app as its GUI
    // client: only then is another input reported after it the radio's
    // keeping (a later one is someone's choice and stays).
    bool m_micDefaultEarly{false};
    bool m_micPickedByOperator{false};
    // The FTx partner last handed to the Log tab (only a new one is, so a
    // call typed there meanwhile is not overwritten every decode).
    QString m_digiDxLogged;
    void sampleThreads(quint64 elapsedUs);
    std::atomic<int> m_framesThisPeriod{0};
    int m_uiFps{0};
    // Audio diagnostics: underruns seen at the last 10 s check.
    quint64 m_lastUnderruns{0};
    QTimer m_audioDiagTimer;
    // Sets the core's AudioCompression for the coming connection.
    void applyAudioCompression(const QHostAddress& radio, bool wan);
    bool m_redactIdentity{false};
    QString m_calState;
    QString m_calResult;
    bool m_calRunningSeen{false};
    int m_calPrevPpb{0};  // the offset before a calibration cleared it
    int m_calRun{0};
    int m_splitRxId{-1};
    int m_splitTxId{-1};
    // Roadmap 282: the slice that follows another, by a fixed offset.
    // Roadmap 457: an FM slice's TX offset matched to its repeater direction.
    QTimer m_repeaterFixTimer;
    qint64 m_repeaterHoldUntilMs{0};
    void scheduleRepeaterFix(int delayMs);
    void fixRepeaterTxOffsets();
    // Roadmap 459: TX to the selected slice, unless it may not move now.
    void followTxToSlice(SliceModel* s, const char* why);
    int m_followId{-1};
    int m_followLeadId{-1};
    double m_followOffsetMhz{0.0};
    QMetaObject::Connection m_followConn;
    QMetaObject::Connection m_followGoneConn;
    bool m_splitPending{false};
    // Roadmap 92: a slice going to another band than the other slices on its
    // panadapter gets a panadapter of its own first (the radio gives a slice
    // outside its panadapter's band noise or another slice's audio); the
    // action then runs again on the new slice.
    struct OwnPanMove {
        int oldId{-1};
        QString oldPanId;
        QString letter;
        QString mode;
        double oldMhz{0.0};
        bool wasTx{false};
        QString band;
        QString newPanId;
        bool oldRemoved{false};
        bool arrived{false};
        std::function<void()> retry;
    };
    std::optional<OwnPanMove> m_ownPanMove;
    quint64 m_ownPanGeneration{0};
    bool moveSliceToOwnPan(const QString& targetBand, std::function<void()> retry);
    void ownPanSliceArrived(SliceModel* slice);
    void finishOwnPanMove(int newId, int triesLeft);
    QList<QMetaObject::Connection> m_rxAudioConnections;
    std::function<void(const QByteArray&, int)> m_rxAudioTestSink;
    QMetaObject::Connection m_rxAudioTestConnection;
    std::function<void(const QByteArray&)> m_rxSpeechTestSink;
    QList<QMetaObject::Connection> m_sliceConnections;
    QList<QMetaObject::Connection> m_panConnections;
    QMetaObject::Connection m_txSinkConnection;
    // Transmit audio as it leaves for the radio, per PTT press: packets,
    // bytes, the longest gap between sends and packets the dispatch fence
    // stopped. Written on the network thread, read when PTT is released.
    struct TxSendStats {
        std::atomic<int> packets{0};
        std::atomic<int> fenced{0};
        std::atomic<qint64> bytes{0};
        std::atomic<qint64> firstMs{0};
        std::atomic<qint64> lastMs{0};
        std::atomic<qint64> maxGapMs{0};
        std::atomic<bool> shut{false};   // TxDeadman's: no more sound of this over
        void reset()
        {
            shut = false;
            packets = 0;
            fenced = 0;
            bytes = 0;
            firstMs = 0;
            lastMs = 0;
            maxGapMs = 0;
        }
    };
    std::shared_ptr<TxSendStats> m_txSendStats{std::make_shared<TxSendStats>()};
    qint64 m_pttPressMonoMs{0};   // the press on TxCoordinator's clock, as the packets' times
    TxCoordinator::Producer m_microphoneProducer;
    TxController::Input m_pttInput;
    TxController::Input m_tuneInput;
    TxController::Input m_atuInput;
    // ATU band pre-tune (roadmap 296).
    struct PreTunePoint {
        QString band;
        double mhz{0.0};
    };
    QList<PreTunePoint> m_ptPoints;
    int m_ptIndex{-1};          // -1: not running
    bool m_ptAsk{true};
    bool m_ptWaiting{false};    // Ask at each point: waiting for Tune
    bool m_ptTuning{false};     // the ATU's cycle runs for this point
    bool m_ptSeenBusy{false};   // the cycle was seen in progress
    int m_ptOk{0};
    int m_ptFailed{0};
    int m_ptSkipped{0};
    QString m_ptLast;           // the last point's result, or the summary
    double m_ptStartMhz{0.0};
    QPointer<SliceModel> m_ptSlice;
    QTimer m_ptTimer;
    void setupPreTune();
    // Roadmap 509.
    void setupRxRec();
#ifdef OKSASDR_LIVE_TRANSLATION
    void setupTranslation();
    void updateTranslation();
    class MobileTranslation* m_translation{nullptr};
    QMetaObject::Connection m_translationConn;
    QVector<float> m_translationTest;   // translationTest()'s sound, 24 kHz mono
    qsizetype m_translationTestAt{0};
#endif
    void rxRecStart();
    void rxRecStop(const QString& why);
    void rxRecEndPlay();
    void onRxRecFrame(const AetherSDR::PcmFrame& frame);
    QFile* m_rxRecFile{nullptr};
    QMetaObject::Connection m_rxRecConn;
    QString m_rxRecId;
    QString m_rxRecName;
    QString m_rxRecPlaying;
    int m_rxRecRate{0};
    int m_rxRecChannels{0};
    qint64 m_rxRecFrames{0};
    bool m_rxRecOpenedOutput{false};
    QElapsedTimer m_rxRecPlayClock;
    void preTuneNext();
    void preTuneBegin();
    void preTuneResult(const QString& result, int kind);  // kind: 1 ok, 0 failed, -1 skipped
    void preTuneFinish(const QString& why);
    TxController::Input m_cwKeyInput;
    TxController::Input m_cwxInput;
    bool m_cwxLiveInDecoder{false};
    // Roadmap 411: the text in the keyer, which typed character each sent
    // one belongs to (Farnsworth adds spaces), and how many were keyed.
    QString m_cwxTxText;
    QVector<int> m_cwxTxMap;
    int m_cwxTxKeyed{0};
    void cwxTxAdd(const QString& typed, const QString& sent);
    void cwxTxDone(const char* why);
    bool m_dvkRecordingMic{false};
    // What the log has said of the radio's license features and
    // subscription, so each is logged once and again on a change.
    QHash<QString, QString> m_loggedLicenseFeatures;
    QString m_loggedLicenseSubscription;
    QList<QObject*> m_micCheckHolders;   // shown TX tabs
    QList<QObject*> m_micLevelWatchers;  // shown Mic meter faces (roadmap 319 b)
    int m_txVoiceNeedSet{-1};            // AudioEngine::TxVoiceNeed last told, -1: none yet
    int m_txVoiceRestLogged{-1};         // what the log last said holds in receive
    QTimer* m_txVoiceLogTimer{nullptr};  // the state above logged once it has held 1 s (441)
    QVariantMap m_audioRouteNow;  // roadmap 444
    // Bumped by every stop of the device microphone, read on the audio thread
    // when a start queued before it comes up: a start whose stop came first
    // does not open the microphone at all (a short PTT tap on Android, where
    // a Bluetooth microphone opened 0.1-0.2 s after the press, after the
    // release, and its instant close left the headset chirping until a long
    // press; the user's OnePlus with beta 116, 2026-11-23).
    std::shared_ptr<std::atomic<quint64>> m_micStopSeq{std::make_shared<std::atomic<quint64>>(0)};
    bool m_micCheckOpen{false};          // the microphone is held open: for them or for VOX
    bool m_voxMicOpen{false};            // ... and it is VOX that holds it (roadmap 19)
    std::shared_ptr<QsoLog> m_qsoLog;  // one log for both radios (413 a)
    void shareLogOf(MobileEngine* first);
    void audioSessionBack();
    void audioSessionHeld(bool held);
    void takeTx(const char* why);
    bool sendDxSpotLine(const QString& call, const QString& line);
    SmartLinkClient& smartLink() { return m_first ? m_first->m_smartLink : m_smartLink; }
    MobileEngine* const m_first{nullptr};  // the first radio's engine, in the second's
    QPointer<MobileEngine> m_peer;         // the other radio's, while there are two
    QList<QMetaObject::Connection> m_peerConns;
    bool m_txHere{true};
    bool m_refreshing{false};
    bool m_disconnectAsked{false};
    bool m_outOfView{false};
    QString m_secondName;
    // Roadmap 244: the logs filed away (Logs beside the log file): their
    // contacts for worked before, and the list for Setup › Logging.
    QList<QsoEntry> m_pastKnown;
    QVariantList m_pastLogs;
    int m_pastGeneration{0};
    QString logsDir() const;
    void readQsoLog();
    void readPastLogs();
    // The logs being read from their files (at the start, or a log opened):
    // until all are in, a DXCC missing from the log may only be unread.
    QSet<QString> m_logReads;
    void logReadDone(const QString& log);
    bool qsoLogSwitchable();
    QString archivePathFor(const QString& name) const;

    // ---- FT8 / FT4 (MobileEngineDigi.cpp) ----
    void setupDigi();
    void loadDigiSettings();
    void setupOnlineLog();
    // Queue an ADIF record for the logbook and send the queue.
    void onlineLogQueue(const QString& adif);
    void onlineLogFlush();
    void onlineLogCheck();  // the API key, shown on the Log tab
    void onlineLogCheckStation();  // the station ID among the key's stations (roadmap 250 a)
    QString onlineLogBase() const;
    class QNetworkAccessManager* m_onlineLogNet{nullptr};
    QString m_onlineLogKey;  // from the secure store, or set this session
    QStringList m_onlineLogPending;
    bool m_onlineLogSending{false};
    QString m_onlineLogStatus;
    QString m_onlineLogStatusKind;
    // The key's stations as the logbook lists them (roadmap 250 b): maps of
    // id, name, call, grid and active, for Setup › Logging's chooser.
    QVariantList m_onlineLogStations;
    // The logbook read back (MobileEngineOnlineLog.cpp): its contacts, apart
    // from the app's own log (KnownLog), and the read in progress.
    struct KnownFetch;
    bool onlineLogReadOn() const;
    void onlineLogFetch(bool full);
    void onlineLogFetchNext(const std::shared_ptr<KnownFetch>& fetch);
    void onlineLogFetchDone(const std::shared_ptr<KnownFetch>& fetch, const QString& error);
    void onlineLogForget();
    QList<QsoEntry> m_knownQsos;
    bool m_knownHeld{false};  // it is in m_knownQsos: its copy or a whole read
    bool m_knownReading{false};
    bool m_knownReadThisSession{false};
    bool m_knownFullRead{false};  // this session: the file's list is replaced
    int m_knownGeneration{0};     // up at each forget: older reads are dropped
    // ---- QRZ.com Logbook (MobileEngineQrzLog.cpp) ----
    struct QrzFetch;
    void setupQrzLog();
    void qrzLogCheck();
    void qrzLogQueue(const QString& adif);
    void qrzLogFlush();
    bool qrzLogReadOn() const;
    void qrzLogFetch(bool full);
    void qrzLogFetchNext(const std::shared_ptr<QrzFetch>& fetch);
    void qrzLogFetchDone(const std::shared_ptr<QrzFetch>& fetch, const QString& error);
    void qrzLogForget();
    class QNetworkReply* qrzLogPost(const QList<QPair<QString, QString>>& fields);
    QString m_qrzLogKey;
    QStringList m_qrzLogPending;
    bool m_qrzLogSending{false};
    QString m_qrzLogStatus;
    QString m_qrzLogStatusKind;
    QList<QsoEntry> m_qrzKnown;
    bool m_qrzHeld{false};  // it is in m_qrzKnown, as m_knownHeld
    // Roadmap 5: LoTW's confirmed QSOs, and the confirmed DXCC sets.
    QList<QsoEntry> m_lotwKnown;
    QSet<QString> m_cfmDxcc, m_cfmDxccBand;
    QSet<QString> m_cfmCallBandMode;   // roadmap 389: Confirmed (LoTW or a card), call|band|mode
    // Roadmap 320: an entity's key in the worked / confirmed sets: its ADIF
    // DXCC code (cty.dat's WAE-only areas under their DXCC entity), "p:" and
    // the prefix for one the code table lacks; empty without an entity.
    static QString dxccKey(const DxccEntity* e);
    // Confirmed entities that are DXCC entities today (LoTW's "current"),
    // and those that are not (deleted ones) apart.
    int confirmedDxccCount(int* notCurrent = nullptr) const;
    QNetworkAccessManager* m_lotwNet{nullptr};
    bool m_lotwReading{false};
    QString m_lotwStatus;
    QString m_lotwStatusKind;
    void setupLotw();
    void lotwFetch(bool full);
public:
    QVariantMap lotw() const;
    bool newDxccConfirmed() const;
    void setNewDxccConfirmed(bool on);
    Q_INVOKABLE void setLotw(const QString& user, const QString& password);
    Q_INVOKABLE void clearLotw();
    Q_INVOKABLE void lotwReadNow();
private:
    bool m_qrzReading{false};
    bool m_qrzReadThisSession{false};
    bool m_qrzFullRead{false};
    int m_qrzGeneration{0};
    QString m_qrzReadStatus;
    QString m_qrzReadStatusKind;
    // ---- The shared ADIF file (MobileEngineSharedAdif.cpp) ----
    void setupSharedAdif();
    void sharedAdifQueue(const QString& adif);
    // A deletion or an edit for the shared ADIF file too (123).
    void sharedAdifChange(const QVariantMap& original, const QVariantMap& replacement);
    void sharedAdifFlush();
    QString m_sharedAdifUrl;  // a file URL, or Android's content:// URI
    QStringList m_sharedPending;
    QList<QsoEntry> m_fileKnown;
    bool m_sharedReading{false};
    bool m_sharedWriting{false};
    bool m_sharedWritable{true};
    int m_sharedGeneration{0};
    QString m_sharedStatus;
    QString m_sharedStatusKind;
    QString m_knownStatus;
    QString m_knownStatusKind;
    // ---- Logger32 (MobileEngineLogger32.cpp) ----
    void setupLogger32();
    QString logger32Host() const;
    void logger32Check();
    void logger32Queue(const QString& adif);
    void logger32Flush();
    QStringList m_logger32Pending;
    class QTcpSocket* m_logger32Socket{nullptr};  // the connection in progress
    QTimer m_logger32Retry;
    QTimer m_waitingQsoTimer;      // roadmap 307
    void retryWaitingQsos(const char* why);
    QString m_logger32Status;
    QString m_logger32StatusKind;
    QString loggerUdpHost() const;
    void loggerUdpSend(const QVariantMap& record);
    class QUdpSocket* m_loggerUdpSocket{nullptr};
    QString m_loggerUdpStatus;
    QString m_loggerUdpStatusKind;
    // ---- 4O3A PGXL / TGXL (MobileEngine4o3a.cpp) ----
    void setup4o3a();
    void connect4o3a();
    void disconnect4o3a();
    bool geniusCommandAllowed(bool tuner, bool notWhileTransmitting, const char* what);
    double pgxlForwardW() const;
    double pgxlSwr() const;
    bool pgxlOperating() const;
    class PgxlConnection* m_pgxlConn{nullptr};
    class TgxlConnection* m_tgxlConn{nullptr};
    AntennaGeniusModel* m_ag{nullptr};
    QString m_agLinkError, m_agNotice;
    // An SO2R TGXL: no 3way in its info reply; its active channel and B side
    // from its status.
    bool m_tgxlSo2r{false};
    int m_tgxlActive{0};
    QVariantMap m_tgxlSides;
    QString m_pgxlLinkError, m_tgxlLinkError, m_pgxlNotice, m_tgxlNotice;
    bool m_pgxlPending{false};
    double m_pgxlDirectFwd{0}, m_pgxlDirectSwr{1}, m_pgxlRelayFwd{0}, m_pgxlRelaySwr{1};
    qint64 m_pgxlRelayAt{0};
    double m_pgxlDrive{-1}, m_pgxlId{0}, m_pgxlTemp{0}, m_pgxlHlTemp{0}, m_pgxlVdd{0};
    int m_pgxlVac{0};
    // ---- The amplifier (MobileEngineAmp.cpp) ----
    void setupAmp();
    void updateAmpLink();
    void updateAmpPollRate();
    bool ampCommandAllowed(const char* what);
    void ampCommandDone(const QString& result, bool ok);
    void startAmpTuneCarrier();
    void checkAmpTune();
    void endAmpTune(const QString& result, bool ok);
    RfkitConnection* m_amp{nullptr};
    Rfkit::Status m_ampStatus;
    bool m_ampWanted{false};
    bool m_ampFastPoll{false};
    bool m_ampSet{false};
    QString m_ampTarget;  // "host:port" being read
    QString m_ampState{QStringLiteral("off")};
    QString m_ampError;
    QString m_ampPending;
    QString m_ampResult;
    bool m_ampResultOk{false};
    QString m_ampTune;  // "", "standby", "carrier"
    QTimer* m_ampTuneTimer{nullptr};
    QElapsedTimer m_ampTuneClock;
    bool m_ampTuneSawTuning{false};
    bool m_ampTuneKeyed{false};  // the radio has reported the carrier on
    int m_ampTuneLeftShown{-1};
    // ---- The KPA1500, read only (MobileEngineKpa.cpp) ----
    void setupKpa();
    void updateKpaLink();
    bool kpaOperating() const;
    double kpaForwardW() const;
    bool kpaCommandAllowed(const char* what, bool whileTransmitting = false);
    void kpaSendPending(const QString& pending, const QString& readback);
    void checkKpaPending();
    bool kpaShows(const QString& what) const;
    QString kpaReadsFor(const QString& what) const;
    void checkKpaLate();
    void kpaCommandDone(const QString& result, bool ok);
    void checkKpaTune();
    void startKpaTuneCarrier();
    // cancel: ^FE for a search not seen done (by default when not ok).
    void endKpaTune(const QString& result, bool ok, int cancel = -1);
    void logKpaTune(qint64 ms, bool radioTuning) const;
    void setupRotator();
    void openRotator();
    void readRotator();
    void saveRotators();
    Rotator* m_rotator{nullptr};
    QTimer* m_rotatorOfferTimer{nullptr};
    QVariantList m_rotators;
    int m_rotatorNow{0};
    QVariantMap m_rotatorOffer;
    QVariantMap m_rotatorStation;
    Kpa1500Reader* m_kpa{nullptr};
    Kpa1500Connection* m_kpaCtl{nullptr};
    bool m_kpaCtlWanted{false};
    QString m_kpaLinkState{QStringLiteral("off")};
    QString m_kpaLinkError;
    // A link the amplifier closes at once (its one TCP connection held by
    // another program): failed, logged once, not as up and lost each retry.
    QElapsedTimer m_kpaLinkUpClock;
    bool m_kpaLinkClosedAtOnce{false};
    QTimer* m_kpaLinkCheck{nullptr};
    QString m_kpaPending;
    QString m_kpaResult;
    bool m_kpaResultOk{false};
    QTimer* m_kpaPendingTimer{nullptr};
    // A command the wait gave up on, watched on for the log (late or never).
    QString m_kpaLate;
    QElapsedTimer m_kpaLateClock;
    QTimer* m_kpaLateTimer{nullptr};
    QString m_kpaTune;
    QTimer* m_kpaTuneTimer{nullptr};
    QElapsedTimer m_kpaTuneClock;
    bool m_kpaTuneSawTuning{false};
    bool m_kpaTuneKeyed{false};
    qint64 m_kpaTuneDoneMs{0};  // when ^TP first read 0 after the search
    bool m_kpaTuneEndSeen{false};  // the control link's ^FT; (roadmap 64)
    bool m_kpaTuneWasOperate{false};  // put in STANDBY for the tune (roadmap 72)
    qint64 m_kpaTuneLoggedMs{-1};
    int m_kpaTuneLeftShown{-1};
    bool m_kpaSet{false};
    bool m_kpaWanted{false};
    QString m_kpaTarget;
    QString m_kpaState{QStringLiteral("off")};
    QString m_kpaError;
    int m_kpaLastFault{0};
    // ---- Elecraft KPA500 and KAT500 (MobileEngineElecraft.cpp) ----
    void setupElecraft();
    void updateElecraftLinks();
    double elecraftTxMhz() const;
    void updateKpa500TxBand();
    bool kpa500CommandAllowed(const char* what, bool whileTransmitting = false);
    void kpa500SendPending(const QString& pending);
    void checkKpa500Pending();
    void kpa500CommandDone(const QString& result, bool ok);
    bool kpa500Operating() const;
    double kpa500ForwardW() const;
    void updateKat500State();
    bool kat500CommandAllowed(const char* what, bool offOk = false);
    void kat500Sent(bool accepted, const QString& pending);
    bool kat500Answering() const;
    bool radioAtuInLine() const;
    void kat500TuneAtu();
    void kat500TuneRecall();
    void kat500TuneStepDone(bool ok, const QString& message);
    void startKat500TuneCarrier();
    void checkKat500Tune();
    void endKat500Tune(const QString& result, bool ok);
    Kpa500Connection* m_kpa500{nullptr};
    Kat500Model* m_kat500{nullptr};
    QTimer* m_elecraftTxTimer{nullptr};
    bool m_kpa500Set{false};
    bool m_kpa500Wanted{false};
    QString m_kpa500State{QStringLiteral("off")};
    QString m_kpa500Error;
    QString m_kpa500Target;
    QString m_kpa500Pending;
    QString m_kpa500Result;
    bool m_kpa500ResultOk{false};
    QTimer* m_kpa500PendingTimer{nullptr};
    int m_kpa500LastFault{0};
    int m_kpa500TxBand{-2};
    bool m_kpa500TxTransmitting{false};
    bool m_kat500Set{false};
    bool m_kat500Wanted{false};
    QString m_kat500State{QStringLiteral("off")};
    QString m_kat500Error;
    QString m_kat500Target;
    QString m_kat500Pending;
    QString m_kat500Result;
    bool m_kat500ResultOk{false};
    int m_kat500LastFault{0};
    QString m_kat500Tune;
    QTimer* m_kat500TuneTimer{nullptr};
    QElapsedTimer m_kat500TuneClock;
    // Since the tuner last stopped answering: a tuner that is off is read
    // only every 5 s, so a short gap is not yet "stopped answering".
    QElapsedTimer m_kat500Quiet;
    QElapsedTimer m_kat500TuneStepClock;
    int m_kat500TuneKhz{0};
    bool m_kat500TuneWasOperate{false};
    bool m_kat500TuneKeyed{false};
    bool m_kat500TuneEndSeen{false};
    bool m_kat500TuneSawTuning{false};
    bool m_kat500TuneOwnsOp{false};
    int m_kat500TuneLeftShown{-1};
    void syncDigiAudio();
    void onDigiSlot(qint64 slotMs);
    void handleDigiDecodes(const QVariantList& decodes, qint64 slotMs);
    void startDigiTx(qint64 slotMs);
    // A tapped decode: TX at once in the slot already running when it is
    // ours and early enough (WSJT-X's late start), else at the next one.
    void digiLateStart();
    // Roadmap 488: in idle, the station just logged sends its R-report again
    // (our RR73 lost): RR73 again. True when it started that.
    bool digiIdleRepeatRr73(const QVariantList& decodes);
    void onDigiTxFinished();
    // Roadmap 146: a reply decoded after our slot began swaps the message on air.
    void digiSwapMessage();
    // Keyboard-mode transmit: the next text keyed (or played on while
    // keyed), and what to do when a clip has gone out.
    void startTextTx();
    void onTextTxFinished();
    QString expandTextMacro(const QString& text, QString* error) const;
    void digiLogQso();
    void digiEnd(const QString& status);
    // Roadmap 317 (Ranjith VU2OY, build 239: a screenshot ended his QSO):
    // what the app's state means for FT8 / FT4. Front: it goes on. Moment:
    // something of the system's lies over the app (inactive on a phone or
    // tablet: a screenshot's preview, Control Center, a prompt): a
    // transmission under way stops, nothing new goes out, the QSO waits up
    // to kFtxMomentMs. Away (the background): FT8 / FT4 ends, Answer CQ,
    // Keep CQ and a wait for a station too.
    enum class FtxPresence { Front, Moment, Away };
    static FtxPresence ftxPresence(Qt::ApplicationState state);
    void digiPauseTx(const QString& why);
    void ftxMomentOver();
    QTimer m_ftxMomentTimer;
    void setDigiStatus(const QString& status);
    QString digiMyCall() const;
    QString digiReport(int snr) const;
    // The next message of a kind: cq, call, report, rreport, rr73, 73.
    QString digiMessage(const QString& kind) const;
    // The slice FT8 / FT4 decode and transmit on: the TX slice (as with
    // SmartSDR and WSJT-X). Moving the TX badge moves FT8; the active slice
    // does not matter, so several slices neither mix their audio nor move
    // the TX.
    QVariantList m_sliceIds;
    struct DeviceFlags {
        bool amp{false}, kpa{false}, kpa500{false}, kat500{false}, pgxl{false}, tgxl{false}, ag{false}, agAddress{false}, operating{false};
        QString pgxlAlert, tgxlAlert;
        QVariantMap faults;
        bool operator==(const DeviceFlags&) const = default;
    };
    DeviceFlags m_devFlags;
    // Roadmap 425 (MobileEngineDriveLimit.cpp).
    QVariantMap driveLimitWatts() const;
    void driveLimitCheck(const QString& why);
    void driveLimitWatchPower(double forwardW);
    void driveLimitGuard(const QString& reason);
    bool m_driveLimitUnlocked{false};
    int m_driveLimitApplied{-1};
    int m_driveLimitW{0};
    int m_driveLimitOver{0};
    QString m_driveLimitBand;
    QString m_driveLimitNote;
    bool m_txSliceInDigu{false};
    void updateDeviceFlags();
    QPointer<QObject> m_kiwiTrial;
    QString m_kiwiActive;
    QString m_kiwiStatus;
    int m_kiwiSliceId{-1};
    QPointer<SliceModel> m_kiwiSlice;
    QString m_kiwiSource;
    QList<QMetaObject::Connection> m_kiwiConns;
    qint64 m_kiwiWfMs{0};
    bool m_kiwiTxMuted{false};
    bool m_kiwiStopping{false};
    bool m_kiwiFlex{false};      // the receiver is a FlexRadio (413 d)
    qint64 m_kiwiFftMs{0};
    // The receiver the slice listened through when the connection was lost:
    // taken again after the reconnect.
    QString m_rxAgain;
    QString m_rxAgainLetter;
    QString m_servedLetter;
    QElapsedTimer m_rxAgainAge;
    void keepRxForReconnect();
    void takeRxAgain(int tries);
    void keepFlexReceivers(const QVariantList& list);
    void followServedSlice(SliceModel* slice);
    void setKiwiStatus(const QString& status);
    void pushKiwiAudio();
    void syncKiwiTransmitMute();
    void syncKiwiTracking();
    QTimer* m_sleepTimer{nullptr};
    qint64 m_sleepEndMs{0};
    int m_kiwiTrialFrames{0};
    QPointer<SliceModel> m_digiSlice;
    QList<QMetaObject::Connection> m_digiSliceConnections;
    bool m_digiAssignedDax{false};
    SliceModel* digiSlice() const { return m_digiSlice ? m_digiSlice.data() : m_slice.data(); }
    void bindDigiSlice(SliceModel* slice);
    void updateDigiSlice();
    void endDigiOffDigitalMode();
    // Slot timing and the transmit audio (fed no receive audio itself).
    std::unique_ptr<Ft8Engine> m_ft8;
    // One decoder per DIGU / DIGL slice (and the TX slice), each on that
    // slice's own DAX channel; their decodes go into one list marked with
    // the slice.
    struct DigiDecoder;
    void digiPassband(int sliceId);
    std::map<int, std::shared_ptr<DigiDecoder>> m_digiDecoders;
    bool m_digiOn{false};
    QString m_rttyRunVia;  // the RTTY decoder's current way (RTTY / DIGL / DIGU)
    int m_rttyRunMarkTone{0};
    // What the log has worked, for WSJT-X's highlighting: calls per band and
    // mode, DXCC entities, continents and CQ zones (each also per band).
    QSet<QString> m_wkCallBandMode, m_wkDxcc, m_wkDxccBand, m_wkCont, m_wkContBand, m_wkZone, m_wkZoneBand;
    // The parks of the log's and the logbooks' contacts and the pasted
    // Hunter Log's (roadmap 274).
    QSet<QString> m_wkParks;
    int m_wkLogParks{0};
    // Calls worked at all, and on a band ("CALL|20m"): WSJT-X's New Call
    // and New Call on Band.
    QSet<QString> m_wkCall, m_wkCallBand;
    // Issue 43: call|band|group and DXCC|band|group, CW, PHONE or DATA.
    QSet<QString> m_wkCallGroup, m_wkDxccGroup, m_cfmCallGroup, m_cfmDxccGroup;
    // Calls confirmed, and on a band, in the one set (roadmap 555).
    QSet<QString> m_cfmCall;
    bool m_wkDirty{true};
    void rebuildWorked();
    QString digiHighlight(const QString& call, bool cq, bool toMe, const QString& band, const QString& modeKey);
    QStringList digiHighlightChain(const QString& call, bool cq, bool toMe, const QString& band, const QString& modeKey);
    int digiNewDxcc(const QString& call, bool cq, const QString& band);
    // 2 a call not in the log, 1 not on this band, 0 worked on it (CQs only).
    int digiNewCall(const QString& call, bool cq, const QString& band);
    QVariantList m_digiDecodes;
    // The radio the decodes were heard through (the connect way's key: its
    // serial, or the address typed): another radio clears them (374).
    QString m_digiDecodesRadio;
    QString m_digiFilter{QStringLiteral("all")};
    QString m_digiState{QStringLiteral("idle")};
    QString m_digiDx;
    int m_digiRxHz{0};  // the audio Hz the station in the QSO is heard on
    QString m_digiDxGrid;
    QString m_digiDxSig;  // "POTA" when they called CQ POTA (the log's SIG)
    QString m_digiRptSent;
    QString m_digiRptRcvd;
    QString m_digiTxMsg;
    QString m_digiStatus;
    QString m_digiTimeOn;
    int m_digiTxHz{1200};
    bool m_digiTxHzSavePending{false};
    int m_digiTxParity{0};
    // Roadmap 497 (Vesa Laulumaa OH6HPS): with CQ slot Auto, the period
    // Free chose with the frequency (even 0 / odd 1), kept while the TX
    // frequency stays the one it found.
    int m_digiAutoParity{-1};
    int m_digiAutoParityHz{0};
    // Each period's signals heard on the TX slice in the last four periods
    // (one period, or both with -1), and the best clear place among them.
    QVector<int> digiHeardFreqs(int parity) const;
    int digiBestFreeHz(const QVector<int>& heard, int lowest, int width, int* gap) const;
    int m_digiTries{0};
    int m_digiTxSeq{0};
    // The slot a tap started late in (its message cut to stay in time).
    qint64 m_digiLateSlotMs{0};
    // The transmission under way (roadmap 146): its slot, its audio
    // frequency, and the clip's layout: frames of lead silence put before
    // the message (> 0) or frames of a late start left out (< 0), so a
    // swapped message is laid out alike.
    qint64 m_digiTxSlotMs{0};
    int m_digiSentHz{0};
    qint64 m_digiTxLayoutFrames{0};
    bool m_digiTransmitting{false};
    bool m_digiLogged{false};
    bool m_digiEndAfterTx{false};
    // The message of the transmission under way (or the last one): the QSO
    // ends after the closing message itself has gone out.
    QString m_digiSentMsg;
    // The last contact logged: a station that sends again soon after (its
    // 73, or its report when our RR73 did not reach it) is not a new QSO.
    QString m_digiLastLoggedCall;
    QString m_digiLastLoggedBand;
    qint64 m_digiLastLoggedMs{0};
    QString m_digiLastLoggedMode;  // FT8 / FT4, and its reports
    QString m_digiLastLoggedSent;
    QString m_digiLastLoggedRcvd;
    // How long after a contact is logged the same station on the same band is
    // that contact still (its 73, a repeated report), not a new one.
    static constexpr qint64 kDigiRepeatWindowMs = 10 * 60 * 1000;
    // How long after its start a contact in the log is "this one".
    static constexpr qint64 kLoggedNowSecs = 60 * 60;
    bool digiJustLogged(const QString& call, const QString& band) const;

    // ---- RADE (MobileEngineRade.cpp) ----
    void activateRade();
    void deactivateRade();
    void applyRadeVoice();
    void loadUiColours();
    void stopRadeBeforeLeaving(const char* why);
    // The middle of the passband for a carrier, with the slice's filter.
    double passbandCentreMhz(double carrierMhz) const;
    // Centres the view on the passband once the radio has reported the
    // slice's frequency, mode and filter (a memory, a band, a spot, a FreeDV
    // station change them): after kCentreSettleMs without a change, within
    // kCentreWithinMs.
    void centreWhenSettled();
    void noteCentreChange();
    void centreOnPassband();
    void restoreAfterRade(SliceModel* s);
    void healRadeMute();
    void requestRadeEoo(quint64 requestId);
    void widenDigiFilter(SliceModel* slice = nullptr);
    void keepSliceInView(SliceModel* slice, double mhz);
    void digiZoomSlice(SliceModel* slice);
    QThread* m_radeThread{nullptr};
    RADEEngine* m_radeEngine{nullptr};
    int m_radeSliceId{-1};
    QString m_radePrevMode;
    int m_radePrevFilterLow{0};
    int m_radePrevFilterHigh{0};
    bool m_radeAssignedDax{false};
    bool m_radePrevDax{false};
    // The session went while RADE had the radio's DAX transmit on: still on
    // there, and not the operator's choice (roadmap 529).
    bool m_radeDaxLeftOn{false};
    int m_radeDaxChannel{0};
    bool m_radeSpeechMuted{false};
    // How loud the decoded speech plays, 0-1: read by the audio thread.
    std::shared_ptr<std::atomic<float>> m_radeSpeechLevel{std::make_shared<std::atomic<float>>(1.0f)};
    // True while a voice macro is listened to (roadmap 612): it goes to the
    // output by the decoded speech's way, and RADE's own, or its silence
    // between stations, cut it to pieces.
    std::shared_ptr<std::atomic<bool>> m_radeSpeechHeld{std::make_shared<std::atomic<bool>>(false)};
    void setRadeSpeechLevel();
    TransmitModel::PttRelease m_radePttRelease;
    quint64 m_radeEooRequestId{0};
    bool m_radeEooPending{false};
    // Released before MOX came back: the end of over waits for it.
    bool m_radeEooAfterMox{false};
    // RADE receive summary every 10 s (written from the RADE thread).
    QTimer m_radeDiagTimer;
    std::atomic<qint64> m_radeRxBytes{0};
    std::atomic<int> m_radeRxPeak{0};
    std::atomic<int> m_radeRxOther{0};
    bool m_radeTxActive{false};
    std::shared_ptr<std::atomic<bool>> m_radeFallbackFence;
    QList<QMetaObject::Connection> m_radeConnections;
    bool m_radeSynced{false};
    float m_radeSnr{0.0f};
    int m_radeSnrShown{0};
    QElapsedTimer m_radeSnrClock;
    int m_radeMistune{0};  // V2: +1 the signal too high, -1 too low (tune), 0
    QString m_radeRxCallsign;
    // FreeDV Reporter (MobileEngineFreeDv.cpp).
    void setupFreeDv();
    // MIDI controller (MobileEngineMidi.cpp).
    void setupMidi();
    void registerMidiFunctions();
    void midiAction(const QString& paramId, float value);
    void midiTune(int steps);
    // Roadmap 412: a knob on one slice by its letter, whichever is active.
    void midiTuneSlice(const QString& letter, int steps);
    QHash<QString, QPair<double, qint64>> m_midiSliceTargets;
    // Roadmap 446 (Juan Carlos EA5WA, GitHub #28): a crossfader between
    // slices A and B, 0 (left: A only) to 1 (right: B only), 0.5 until it
    // moves. Inside the middle both play at their own volume; off it the
    // far slice fades to its end, where it is muted (its volume kept). Each
    // slice's own volume while the crossfader lowers it, and the slices it
    // muted (a slice muted by its operator stays muted).
    double m_crossfade{0.5};
    // Roadmap 458: the crossfader's volumes at most this often.
    static constexpr int kCrossfadeStepMs = 50;
    QTimer m_crossfadeTimer;
    bool m_crossfadePending{false};
    void crossfadeTick();
    QHash<QString, double> m_crossfadeOwn;
    QSet<QString> m_crossfadeMuted;
    double crossfadeFactor(const QString& letter) const;
    void setCrossfade(double position);
    void applyCrossfade();
    // A volume set for a slice by the app (what is heard): its own volume
    // follows while the crossfader lowers it.
    void noteSliceGain(SliceModel* slice, double heard);
    // A slice's own volume from its MIDI fader.
    void setSliceOwnGain(SliceModel* slice, double own);
    void midiWatch();
    void midiSaveBindings();
    bool midiTransmitRefused();
    void midiEndTransmit(const QString& why);
    // Digital max (MobileEngineDigitalMax.cpp).
    void checkDigitalMax();
    void keepDigitalMaxBefore();   // roadmap 553: over a disconnect and a restart
    bool takeDigitalMaxBefore();
    bool shareOut(const QString& subject, const QString& path, const QString& mimeType, bool save = false);  // roadmap 552, 512
    bool txSliceDigital() const;
    int m_digitalMaxRestore{-1};   // the power before the limit lowered it
    int m_digitalMaxSetPower{-1};  // the power the limit set (followed as it changes)
    QString m_digitalMaxNote;
    // The Ulanzi Dial (MobileEngineUlanzi.cpp).
    void setupUlanzi();
    // The FlexControl knob (MobileEngineFlexControl.cpp).
    void setupFlexControl();
    QString flexControlPort() const;
    void flexControlOpen();
    void flexControlClose(const QString& why);
    void flexControlCommand(const QByteArray& cmd);
    void flexControlEvent(const QString& signature, int steps);
    bool flexControlLearn(const QString& signature);
    void flexControlSave();
    void flexControlUnbind(const QString& paramId);
    void flexControlClearAll();
    QString flexControlName(const QString& signature) const;
    QString flexControlSource(const QString& paramId) const;
    void flexControlStatus(QVariantMap& m) const;
    class SerialLink* m_fcLink{nullptr};
    QTimer* m_fcRetry{nullptr};
    QByteArray m_fcBuffer;
    // control signature ("KNOB", "1S", "4L" ...) -> MIDI function id
    QHash<QString, QString> m_fcMap;
    QString m_fcError;
    QString m_fcNote;
    bool m_fcKeyed{false};     // the FlexControl ran a transmit function
    void applyColorScheme();
    // The learned PTT key (MobileEnginePttKey.cpp).
    void setupPttKey();
    // Own keys (MobileEngineKeyMap.cpp, roadmap 210).
    void setupKeyMap();
    void keyMapSave();
    void keyMapRelease(const QString& why);
    QString keyMapSource(const QString& paramId) const;
    static QString keyDefaultOwner(int key, Qt::KeyboardModifiers mods);
    static QString keyDisplay(const QString& signature);
    void setupDocumentPicker();
    // Spot alerts and the spotter's place (MobileEngineSpotAlerts.cpp).
    void setupSpotAlerts();
    void checkSpotAlert(const SpotData& spot);
    // One spot against the rules; index: the radio's, -1 for a spot that is
    // not on the radio.
    void considerAlert(const WatchedSpot& spot, int index);
    void raiseAlert(const WatchedSpot& spot, const QString& why, int index);
    void showSpotAlert(const QVariantMap& alert);
    bool inQso() const;
    // The public sources read by the app itself while an alert is on (563).
    void updateAlertWatch();
    SpotWatch::Feeds alertFeeds() const;
    bool spotAlertNews(const QString& call, double mhz);
    // With the app closed: this device's rules at the sender
    // (MobileEngineAlertPush.cpp).
    void setupAlertPush();
    void updateAlertPush();
    bool alertClosed() const;
    void setAlertClosed(bool on);
    QJsonObject alertPushBody();
    QJsonObject workedByPrefix() const;
    void pushArrived(const QString& title, const QString& body, const QUrl& link);
    void notifyAlert(const QString& title, const QString& body, const QUrl& link);
    QString alertPushStatus() const;
    void loadAlertRules();
    void saveAlertRules();
    bool spotFromOk(const QString& spotter) const;
    // Roadmap 555: the needed DXCC on the spots' tags.
    bool logReading() const;
    QString spotDxccWait() const;
    int spotDxccNeed(const QString& rawCall, const QString& band, const QString& modeGroup = {}) const;
    bool spotIsOwnCall(const QString& rawCall) const;
    int spotWorked(const QString& rawCall, const QString& band) const;
    static bool spotColourIsSources(const QString& kind, const QString& colour);
    void spotDxccLogMoved();
    // Issue 50: ARRL's list of LoTW users, the first engine's for both.
    bool spotLotwOn() const;
    int spotLotwDays() const;
    void setupLotwUsers();
    void updateLotwUsers(bool byUser = false);
    void readLotwUsersFile();
    void fetchLotwUsers();
    void lotwUsersAsked(const LotwListTry& before, LotwListTry::Outcome outcome);
    void announceLotwUsers();
    bool lotwUsersUsable() const;
    bool lotwUsersPause() const;
    std::shared_ptr<const LotwUsers> lotwUsersForSpots() const;
    std::shared_ptr<const LotwUsers> m_lotwUsers;
    QNetworkAccessManager* m_lotwUsersNet{nullptr};
    QPointer<QNetworkReply> m_lotwUsersReply;
    QTimer m_lotwUsersTimer;
    QElapsedTimer m_lotwUsersAsked;
    int m_lotwUsersGeneration{0};
    bool m_lotwUsersBusy{false};     // the file, a download or its check
    bool m_lotwUsersRead{false};     // the file has been tried
    bool m_lotwUsersMayAsk{false};   // the start is over
    bool m_lotwUsersAsk{false};      // the user turned it on
    bool m_lotwUsersShown{false};    // usable, as last announced
    bool spotAlertsActive() const;
    QString spotAlertReason(const WatchedSpot& spot);
    // Roadmap 136: a busy feed's spot onto the radio or not (once a call and
    // band in the window, a band's cap; an alert's always).
    bool feedSpotAllowed(QHash<QString, qint64>& seen, QHash<QString, QList<qint64>>& bandAdds,
                         const QString& call, double mhz, const QString& spotter, qint64 windowMs, int perBand);
    QHash<QString, qint64> m_rbnSeen;
    quint64 m_dxSpotsFarAway{0};
    static QString stripCallSsid(const QString& call);
    QHash<QString, QList<qint64>> m_rbnBandAdds;
    QVariantMap ownPlace() const;
    QString ownCall() const;
    static QString alertDeviceId();
    QVariantMap m_spotAlert;
    // Roadmap 136 (MobileEngineSpotFeeds.cpp).
    struct HeardReport {
        QString receiver;
        QString grid;
        QString mode;
        QString band;
        QString source;
        int snr{-999};
        double km{-1.0};
        qint64 ms{0};
    };
    void setupSpotFeeds();
    void applyRbnToCluster();
    void updatePskFeed();
    void onPskReport(const QString& topic, const QByteArray& payload);
    // 463: the four-character squares round myGrid (3 x 3), one report
    // counted, the counts refreshed.
    QStringList conditionSquares() const;
    void noteConditionReport(const QString& topic, const QJsonObject& report);
    void refreshBandStations();
    bool noteRbnSpot(const QString& dxCall, double freqMhz, const QString& spotter, const QString& comment);
    int myAdifDxcc() const;
    double distanceTo(const QString& grid, const QString& call) const;
    void noteHeard(const HeardReport& report);
    void seedHeardMe();
    qint64 m_pskQueryMs{0};
    bool m_testKeyboard{false};
    int m_testKeyboardHeight{0};
    bool m_testAddButtons{false};
    bool m_testTransmitAvailable{false};
    bool m_pressMarks{false};
    QPointF m_pressMark;
    qint64 m_pressMarkMs{0};
    int m_keyboardGuards{-1};
    int m_rightClickWindows{-1};         // watchRightClicks(), iOS
    QString m_controlsSection;
    bool m_controlsDrawerOpen{false};
    int m_testSafeTop{0};
    int m_testSafeBottom{0};
    int m_testSafeLeft{0};
    int m_testSafeRight{0};
    // Roadmap 143: the radio's mic input a voice macro switched from, and
    // the macro waiting for the switch.
    QString m_dvkRadioMic;
    int m_dvkMicPendingId{0};
    QTimer m_dvkMicTimer;
    void restoreDvkMic(const QString& why);
    // The popups shown, in the order they opened (followPopups), for Esc.
    QList<QPointer<QObject>> m_shownPopups;
    // Each followed popup's item (its QQuickPopupItem), and the Accessible
    // attached objects made ignored while one is open (roadmap 226).
    QHash<QObject*, QPointer<QQuickItem>> m_popupItems;
    QList<QPointer<QObject>> m_readerHidden;
    // Roadmap 326: set at aboutToQuit; the window's teardown hides every
    // popup item, and following that walked items already being destroyed.
    bool m_readerQuitting{false};
    void confineScreenReader();
public:
    // Tests (shot plans): a test tone as voice slot ID's clip, and the
    // radio's mic input set directly.
    void setTestVoiceClip(int id, double seconds);
    void setTestMicInput(const QString& mic);
private:
    MiniMqtt* m_pskMqtt{nullptr};
    // 463: band → sender → when last heard near this station.
    QHash<QString, QHash<QString, qint64>> m_condHeard;
    QStringList m_condSquares;
    QVariantMap m_bandStations;
    qint64 m_condSinceMs{0};
    QTimer m_condTimer;
    double m_bandMuf{0.0};
    qint64 m_bandMufAtMs{0};
    QHash<QString, qint64> m_condReceivers;
    int m_bandReceivers{0};
    bool m_condTestLive{false};
    bool m_condRefreshQueued{false};
    bool m_condLive{false};
    // 463 MUF (the user, 2026-12-22: KC2G's map without waiting for its
    // answer): the contour lines of prop.kc2g.com's MUF(3000) map, read every
    // 15 min while MUF or Both is chosen, a radio is connected and the app is
    // in view; the MUF at this station's locator read off them.
    struct MufContour {
        int index{0};
        double value{0.0};
        QList<QPointF> points;  // x longitude, y latitude
    };
    QList<MufContour> m_mufContours;
    // Roadmap 496: the tuner's last SWR in transmit (MobileEngine4o3a.cpp).
    double m_tunerSwrLast{0.0};
    qint64 m_tunerSwrLastMs{0};
    QString m_tunerSwrLastBand;
    QTimer m_tunerSwrAgeTimer;
    // Roadmap 499: the SWR sweep (MobileEngineSwrSweep.cpp).
    void swrSweepPoint();
    void swrSweepMeasure();
    void swrSweepAtuDone(double swr, bool bypass = false, bool failed = false);
    void swrSweepFinish(const QString& why);
    QList<double> m_swpPoints;
    int m_swpIndex{-1};
    int m_swpPass{0};
    QList<QPointF> m_swpAnt;
    QList<QPointF> m_swpAtu;
    QList<double> m_swpAtuBypassMhz;  // roadmap 511: the points the ATU left bypassed
    QList<double> m_swpAtuFailedMhz;  // roadmap 516: no match there, the ATU bypassed
    QTimer m_swpTimer;
    QPointer<SliceModel> m_swpSlice;
    double m_swpStartMhz{0.0};
    int m_swpTunePowerBefore{-1};
    bool m_swpAtuWasBypassed{false};
    bool m_swpMemoriesBefore{false};
    bool m_swpAtuWaiting{false};
    bool m_swpAtuSeenBusy{false};
    bool m_swpShown{false};
    QString m_swpBand;
    QString m_swpSummary;
    qint64 m_swpMadeMs{0};
    // Roadmap 480: the Mercury LUX (MobileEngineLux.cpp).
    void updateLuxLink();
    bool luxCommandAllowed(const char* what);
    class SerialLink* m_luxLink{nullptr};
    QByteArray m_luxBuf;
    Lux::Status m_luxStatus;
    bool m_luxHasStatus{false};
    Lux::Meters m_luxMeters;
    qint64 m_luxMetersMs{0};
    QString m_luxState;
    QString m_luxError;
    class QNetworkAccessManager* m_mufNet{nullptr};
    // Roadmap 485 / 486: space weather (MobileEngineSpaceWeather.cpp).
    void updateSpaceWeather();
    void fetchSpaceWeather();
    void evaluateSpaceWeather();
    // Roadmap 517: the one local K the band buttons and the line both use.
    int localK() const;
    bool spaceWeatherWanted() const;
    struct SwStation {
        QString name;
        double lat{0.0};
        double lon{0.0};
        double mufd{0.0};
        qint64 ms{0};
    };
    class QNetworkAccessManager* m_swNet{nullptr};
    QTimer m_swTimer;
    int m_swViewers{0};
    bool m_swNeedsMap{false};  // roadmap 510: no ionosonde near, the line takes KC2G's map
    int m_swPending{0};
    qint64 m_swFetchedMs{0};
    QByteArray m_swMagLastModified;
    int m_swKNow{-1};
    int m_swKPrev{-1};
    double m_swKRangeNow{0.0};
    qint64 m_swMagLastMs{0};
    qint64 m_swKNowStartMs{0};
    double m_swKp{-1.0};
    qint64 m_swKpMs{0};
    QList<SwStation> m_swStations;
    QVariantMap m_swState;
    QTimer m_mufTimer;
    QByteArray m_mufEtag;
    qint64 m_mufMapMs{0};
    qint64 m_mufFetchedMs{0};
    bool m_mufFetching{false};
    bool m_mufFreshShown{false};
    bool m_mufTest{false};
    void updateBandMuf();
    void fetchBandMuf();
    void evaluateBandMuf();
    static double mufAtPoint(const QList<MufContour>& contours, double lat, double lon, QString* how);
    // A spot delivered by two topics (this country's and a near square's)
    // is handled once: its sequence number.
    QSet<qint64> m_pskSqSeen;
    QList<qint64> m_pskSqOrder;
    QHash<QString, qint64> m_pskSeen;
    QHash<QString, QList<qint64>> m_pskBandAdds;
    QList<HeardReport> m_heard;
    QTimer m_heardTimer;
    QTimer m_heardPrune;
    quint64 m_rbnSpotsIn{0};
    quint64 m_pskSpotsIn{0};
    QList<QVariantMap> m_spotAlertQueue;
    QHash<QString, qint64> m_spotAlertSeen;
    QList<SpotRule> m_alertRules;
    QuietHours m_alertQuiet;
    bool alertsMuted() const;
    void showMuteEnd();
    qint64 m_alertMutedUntilMs{0};
    QTimer m_alertMuteTimer;
    QVariantMap m_lastAlert;
    SpotWatch* m_alertWatch{nullptr};
    QTimer m_alertWatchTimer;
    AlertPush* m_alertPush{nullptr};
    QTimer m_alertPushTimer;
    // The bands above 6 m the radio reaches, the last one's while none is
    // connected (583): an alert on *All* takes these and the bands below.
    void readAlertReach();
    QStringList m_alertReach;
    QTimer m_alertReachTimer;
    // The spot alert's sound (roadmap 237): a player of its own for each
    // sound, let go once it has played (null between sounds).
    QPointer<QSoundEffect> m_alertSound;
    void playSpotAlertSound();
    QSet<QString> m_spotTestCalls;
    void releasePttKey(const QString& why);
    void setupPttButton();
    // The watch (roadmap 531), MobileEngineWatch.cpp.
    void setupWatch();
    void openWatchLink();
    void watchSaid(const QByteArray& line);
    QString watchPttRefusal() const;
    SliceModel* txSlice() const;
    void takeWatchOrder(WatchPtt::Order order);
    void guardWatchPtt();
    void armWatchDeadman();
    void watchGone();
    void lookAfterWatchEar();
    void endWatchVoice();
    bool watchTalksWithoutMe() const;
    void tellWatchWhy(const QString& why);
    void tellTheWatch();
    BlePttButton* pttButtonObject();
    void onPttButtonChanged();
    void pttButtonPressed(bool pressed);
    void releasePttButton(const QString& why);
    bool ulanziOn() const;
    void ulanziEvent(const AetherSDR::UlanziChordDecoder::Event& event);
    bool ulanziLearn(const QString& signature);
    void ulanziSave();
    QString ulanziName(const QString& signature) const;
    QString ulanziSource(const QString& paramId) const;
    void ulanziStatus(QVariantMap& m) const;
    AetherSDR::UlanziChordDecoder m_ulanziDecoder;
    // control signature ("KNOB", "KEY_MUTE", "Ctrl+V" ...) -> MIDI function id
    QHash<QString, QString> m_ulanziMap;
    // Held functions (PTT, paddles, the straight key): released when the dial goes.
    QSet<QString> m_ulanziHeld;
    bool m_ulanziKeyed{false};     // the dial ran a transmit function
    QString m_ulanziNote;
    QString m_ulanziDevice;
    AetherSDR::MidiControlManager* m_midi{nullptr};
    // A learn that caught another function's control (roadmap 73): the
    // bindings before the learn, what it caught, whose it is.
    std::shared_ptr<QVector<AetherSDR::MidiBinding>> m_midiBeforeLearn;
    std::shared_ptr<AetherSDR::MidiBinding> m_midiConflictBinding;
    QString m_midiConflictParam;
    QStringList m_midiConflictIds;
    QString m_midiConflictText;
    QHash<QString, std::function<void(float)>> m_midiActions;
    QSet<QString> m_midiTxFunctions;
    QTimer m_midiWatchTimer;
    QTimer m_midiTuneIdle;
    QTimer m_midiActivityTimer;
    double m_midiTuneTargetMhz{-1.0};
    QStringList m_midiPorts;
    QString m_midiActivity;
    QString m_midiActivityPending;
    QVariantMap m_midiImport;
    // Roadmap 433: the ready map whose layer alias is on ("starlight"), or empty.
    QString m_midiAlias;
    void midiSetAlias(const QString& name);
    void midiImportPath(const QString& path, const QString& alias);
    QString midiReadyMapFor(const QString& port) const;
    bool m_midiDit{false};
    bool m_midiDah{false};
    // A transmission MIDI keyed is under way: ended when the controller goes.
    bool m_midiKeyed{false};
    // The VFO knob's first messages and steps of each turn go to the log
    // (roadmap 60: what a controller sends is known from a tester's log).
    qint64 m_midiVfoLogMs{0};
    int m_midiVfoRawLogged{0};
    int m_midiVfoStepsLogged{0};
    // A VFO knob that sends a position (roadmap 60's second part: a CTR2's
    // knob modes 1-3 are SliderA, 0-127): runs of one-count steps seen, not
    // tuned while it does, named on Radio Setup › MIDI.
    void midiVfoWatchPosition(int number, int value);
    int m_midiVfoPrev{-1};
    int m_midiVfoRun{0};
    int m_midiVfoRunSign{0};
    int m_midiVfoSame{0};
    bool m_midiVfoPosition{false};
    int m_midiVfoPositionCc{-1};
    bool m_bigButtons{false};
    // Auto AGC-T (MobileEngineAgcAuto.cpp).
    void setupAgcAuto();
    void bindAgcAutoSlice();
    QString agcAutoKey() const;
    void scheduleAgcRecall();
    void recallAgcThreshold();
    AetherSDR::AgcTCalibrator* m_agcCal{nullptr};
    bool m_agcMeasuring{false};
    int m_agcProgress{0};
    QString m_agcNote;
    double m_spectrumFloorDbm{-200.0};
    // The pan's latest FFT frame: the strongest bin in the active slice's
    // passband over the frame's noise floor, in dB (NaN: no frame lately).
    double passbandOverFloorDb() const;
    QVector<float> m_lastFftBins;
    double m_lastFftCentre{0.0};
    double m_lastFftWidth{0.0};
    qint64 m_lastFftMs{0};
    QString m_agcRecallKey;
    QTimer m_agcRecallTimer;
    bool m_agcRecalling{false};
    // Following the noise (roadmap 48).
    void updateFloorEstimate();
    double m_floorEstimateDbm{-999.0};
    qint64 m_floorEstimateMs{0};
    bool agcFollowOn() const;
    double localFloorDbm() const;
    void agcFollowTick();
    QTimer m_agcFollowTimer;
    // Follow is on and not held (FM, AGC off, the radio's Auto, measuring,
    // transmitting, no measurement yet): AGC-T moves with the noise.
    bool m_agcFollowing{false};
    void setAgcFollowing(bool following);
    QString m_agcFollowKey;
    QString m_agcFollowNote;
    double m_agcFollowFloor{0.0};   // the smoothed floor at the slice, dBm
    int m_agcFollowTicks{0};        // seconds the floor has called for a move
    qint64 m_agcFollowMovedMs{0};
    qint64 m_agcFollowTxMs{0};      // last second seen transmitting
    bool m_agcStopping{false};
    bool m_agcKnee{true};
    bool m_agcFlat{false};
    void loadFreeDvSettings();
    // App setups (MobileEngineSetups.cpp): every property's change signal,
    // so the pages read the applied settings.
    void announceAllProperties();
    void updateFreeDv();
    void rebuildFreedvStations();
    FreeDvClient* m_freedv{nullptr};
    bool m_freedvReporterOn{false};
    int m_freedvViewers{0};
    bool m_freedvReporting{false};   // reporting enabled in the client now
    bool m_freedvStarted{false};     // the client's connection wanted (it reconnects by itself)
    QString m_freedvLastRxCall;      // RADE's end-of-over call last passed on
    QString m_freedvLastStatus;      // freedvChanged only when the words change
    QString m_freedvShow{QStringLiteral("band")};
    QString m_freedvOrder{QStringLiteral("air")};
    bool m_freedvNow{false};
    QVariantMap m_freedvActivity;
    SliceModel* freedvSlice() const;
    void selectFreedvSlice();
    void freedvMoved();
    QList<QVariantMap> m_freedvTest;
    QVariantMap m_uiColours;
    std::unique_ptr<TuningIndicatorModel> m_cwTune;
    QVariantMap m_cwTuneNow;
    void rebuildFreedvHeardBy();
    QHash<QString, QPair<int, QDateTime>> m_freedvHeard;  // call -> SNR there, when
    QVariantList m_freedvHeardBy;
    double m_freedvHeardMhz{0.0};    // the frequency those reports are for
    QDateTime m_freedvTxFrom;        // this station's over: began, ended
    QDateTime m_freedvTxTo;
    QVariantMap m_freedvQsy;
    QHash<QString, QString> m_freedvAsked;  // sid -> "14.236 at 10:32"
    QString m_freedvMessage;
    QString m_freedvError;
    QVariantList m_freedvStations;
    QTimer m_freedvRebuildTimer;     // at most two list updates a second
    QTimer m_freedvAgeTimer;         // "TX n min ago" moves on
    QTimer m_freedvHearsTimer;       // a heard report turns old
    QTimer m_freedvFreqTimer;        // a frequency is reported once tuning settles
    QMetaObject::Connection m_freedvMoxConnection;
    QMetaObject::Connection m_freedvFreqConnection;
    std::unique_ptr<CtyDatParser> m_cty;
    QString m_lookupCall;                // the call callLookup is for
    QString m_qrzStatus;                 // QRZ.com sign-in check, as shown
    QString m_qrzStatusKind;             // "checking", "ok", "failed", "unreachable" or ""
    QVariantMap m_callLookup;
    QString m_stationCall;               // the call stationInfo is for
    QVariantMap m_stationInfo;
    QString m_lastSpotCall;
    QString m_lastSpotSig;
    QString m_lastSpotRef;
    void applyCallInfo(const CallsignInfo& info);
    void startLookup(const QString& call);
    void pttToggleLimitReached();
    void pttToggleLimitNear();
    void radioTimedOut();
    void txArmTick();
    void syncDigiAudioLater();
    int m_dvkRecordSlot{0};
    static QString dvkStateName(int status);
    void ensurePanDbmRange(const QString& panId);
    // Per pan (roadmap 269: several pans get their scale at once).
    QHash<QString, qint64> m_lastDbmRangeSendMs;
    QSet<QString> m_dbmRangeRetryPending;
    int m_splitUpHz{0};  // a chosen split distance (0: the mode's default)
    void onVoiceClipRecorded(const QByteArray& clip, int rate);
    void voiceAnswered(const QStringList& alternatives, const QString& error);
    void onVoiceClipFinished();
    void endStalledVoiceMacro(const QString& what);
    quint64 m_voiceGuardId{0};   // the voice macro being guarded (dvkPlay)
    QString m_voiceState{QStringLiteral("idle")};
    int m_voiceActiveId{-1};
    // Macro repeat (roadmap 33): what repeats ("voice" slot id or "cw"
    // memory index), the gap timer, and guards for the engine's own keying.
    void armMacroRepeat(const QString& kind, int index);
    void scheduleMacroRepeat();
    void fireMacroRepeat();
    bool m_macroRepeat{false};
    QString m_repeatKind;
    int m_repeatIndex{-1};
    double m_repeatDueAt{0};
    bool m_repeatFiring{false};
    bool m_repeatSending{false};  // armed slot on the air; its end schedules the next
    bool m_macroKeying{false};
    QTimer m_repeatTimer;
    // A repeating CW memory's text has left the radio's queue while the
    // radio still transmits (its last character, then the break-in delay):
    // the gap starts when the radio unkeys (roadmap 176), or after this
    // fallback if no unkey is reported.
    bool m_repeatAwaitUnkey{false};
    QTimer m_repeatUnkeyFallback;
    bool m_radeMetersShown{false};  // the meter choices last offered SNR
    // Listening to one of the app's own clips on this device: the clip as
    // 24 kHz stereo float, fed into the receive output in real time.
    // TX chain settings are written a moment after the last change (a
    // slider drag would otherwise write the settings file on every step).
    QTimer m_txChainSaveTimer;
    bool m_pttLatched{false};
    QTimer m_pttToggleLimit;
    QTimer m_pttToggleWarning;   // half a minute before it
    int m_pttToggleLimitRunsS{0};
    QTimer m_pttTail;
    QString m_pttTailReason;
    // Transmit lock: armed until (ms since the epoch; 0 = standby), the
    // second's hold that arms, and the countdown's tick.
    qint64 m_txArmedUntilMs{0};
    QTimer m_txArmHold;
    QTimer m_txArmTick;
    bool m_txStartArmed{false};  // txArmAtStart: armed once in this run
    bool txLockRefuses(const char* what);
    // Two radios (413 a) and TX on the other one: what to say; else empty.
    QString txElsewhere() const;
    bool m_txBlocked{false};
    // Roadmap 225: a spot tapped in CW / RTTY / PSK answers the station.
    void answerSpot(const QString& call, bool cw, int delayMs, double dialMhz);
    // Roadmap 584: whether the radio reaches this frequency, with its own
    // bands or a transverter's; and a spot not tuned to, said why (out of
    // reach, or the slice locked elsewhere): its call is then never sent on
    // the frequency the slice stayed on.
    bool spotTuneRefused(const SpotData& spot, double mhz, double slackMhz);
    int m_spotAnswerSeq{0};
    // Issue 56: an answer or FT8 / FT4 call still on its way from an earlier
    // tap is not sent.
    void cancelSpotAnswer();
    // DX cluster: its spots go to the radio ("spot add", as the desktop),
    // deduplicated per call within 1 kHz and sent at most RbnRateLimit a
    // second; the radio shows them to every client and brings them back
    // into its spot list.
    DxClusterClient* m_dx{nullptr};
    bool m_dxWanted{false};
    QString m_dxState{QStringLiteral("off")};
    QString m_dxError;
    QElapsedTimer m_dxConnectedAt;
    QTimer m_dxLoginWait;          // roadmap 539: until the cluster takes a login again
    QElapsedTimer m_dxKeptSince;   // the radio's drop the cluster was kept through
    void waitForDxLogin(int secs);
    void parkDxCluster();
    int m_dxShortSessions{0};
    int m_dxSpotCount{0};
    QDateTime m_dxLastSpotUtc;
    QHash<QString, QPair<double, qint64>> m_dxSeen;
    QStringList m_dxQueue;
    QTimer m_dxSendTimer;
    // The spot sent last: its call until the cluster echoes it or refuses
    // it, and the status shown under the Log tab's Spot.
    QString m_dxSpotCall;
    QString m_dxSpotLine;
    QString m_dxSpotStatus;
    QString m_mySig;
    QString m_myRef;
    QString m_potaSpotStatus;
    bool m_potaSpotOk{false};
    bool m_potaSpotBusy{false};
    QElapsedTimer m_potaSpotClock;
    // The park programs' spots (roadmap 109): read every minute while on and
    // connected; each spot once to the radio; an activator's park kept by
    // call for a tap on any spot of theirs (the cluster's too).
    struct ParkSpot {
        QString sig;
        QString ref;
        qint64 untilMs{0};
    };
    QTimer m_parkSpotTimer;
    // The newer-version check (roadmap 111).
    QTimer m_updateTimer;
    class MobileWorkspace* m_workspace{nullptr};
    QString m_shownMeterStyles;  // roadmap 423: the styles last shown
    int m_updateBeta{0};
    bool m_updateSameBeta{false};
    QString m_updateApkUrl;
    QString m_updateNotesUrl;
    QString m_updateStatus;
    bool m_updateChecking = false;
    bool m_batteryUnrestricted = false;
    bool m_batteryNotice = false;
    bool m_lostWhileAway = false;
    QElapsedTimer m_frontSince;
    void batteryNoticeInFront();
    void readBatteryUnrestricted();
    void requestLatestRelease(bool asked);
    void setupUpdateCheck();
    void readLatestRelease(const QByteArray& body);
    // Roadmap 274: the parks this station has hunted. pota.app's My Hunter
    // Log has them (the activators' uploads) but no download: its table is
    // copied there and pasted here; its rows kept in hunterlog.tsv (date,
    // time, call, band, mode, park), for 297's match with the log later.
    QSet<QString> m_hunterLogParks;
    int m_hunterLogRows{0};
    QString m_hunterLogPastedUtc;
    QSet<QString> m_potaHuntedParks;     // roadmap 305: the imported CSV's
    QString m_potaHuntedImportedUtc;
    void loadHunterLog();
    QSet<QString> m_parkSpotSent;           // "POTA:<spotId>", "WWFF:<id>"
    QHash<QString, ParkSpot> m_parkSpots;   // by activator call
    QHash<QString, int> m_parkSpotCount;      // program -> activators listed at its last read
    QHash<QString, QString> m_parkSpotFailed; // program -> why its last read failed
    QDateTime m_parkSpotReadUtc;
    void setupParkSpots();
    void updateParkSpotPolling();
    void pollParkSpots(const QString& only = {});
    void readParkSpots(const QString& program, const QByteArray& body);
    bool queueRadioSpot(const QString& call, double freqMhz, const QString& source, const QString& spotter,
                        const QString& comment, int lifetimeSec, QString color);
    void noteSpotCall(const SpotData& spot);
    static QString spotNamedMode(const SpotData& spot);
    // Roadmap 137: an FT8 / FT4 spot's dial frequency (the band's FT8 / FT4
    // frequency the spot is within 3 kHz above, or a named FT8 / FT4 spot's
    // kHz below it, as a DXpedition's own), and its protocol; 0 if not FTx.
    double ftxDialForSpot(double mhz, const QString& named, QString* protocol) const;
    bool m_spotTuneOpensTab{false};
    void tuneToSpotData(const SpotData& spot);
    // Station buttons: one press or one chain at a time.
    struct StationRun {
        QString radio;
        QString button;                     // the one pressed
        QList<QPair<QString, QString>> steps;  // id, name
        qsizetype at{0};
        int pauseS{0};
        bool wait{false};
        bool busy{false};
        int number{0};
        qint64 waitFrom{0};
        qint64 tickAt{0};
        qint64 awakeMs{0};                  // waited while the app was running
        qint64 probeAt{0};
        bool probing{false};
    };
    QJsonObject loadStationButtons() const;
    void storeStationButtons(const QJsonObject& all);
    void moveStationButtons(const QString& from, const QString& to);
    void dropFavouriteStation(const QString& serial);
    void setStationStatus(const QVariantMap& status);
    void showStation(const QString& state, const QString& text);
    void finishStation(bool ok, const QString& text);
    void sendStationStep();
    void requestStation(const QUrl& url);
    void stationStepDone(const QString& said);
    void stationTick();
    bool stationListed() const;
    void probeStation();
    void stationSeen();
    void tellStation(const QString& text);
    StationRun m_station;
    int m_stationRuns{0};
    QVariantMap m_stationStatus;
    class QNetworkAccessManager* m_stationNet{nullptr};
    QPointer<class QNetworkReply> m_stationReply;
    QTimer* m_stationTimer{nullptr};
    // A link's wish (roadmap 559), kept kLinkKeepMs from when it was opened.
    struct LinkTune {
        double mhz{0.0};
        QString mode;
        QString call;
        QString ref;
        QString slice;   // its letter, "" the slice in use
        qint64 atMs{0};
    };
    static bool readLink(const QUrl& url, LinkTune* link, QString* why);
    static QString linkText(const LinkTune& link);
    bool linkWaiting() const;
    void applyLinkSoon(int ms);
    void applyLink();
    void tuneLink(const LinkTune& link, bool again);
    LinkTune m_link;
    QTimer m_linkTimer;
    bool m_linkTuning{false};
    QString m_speechState{QStringLiteral("idle")};
    QString m_speechStatus;
    bool m_speechRecording{false};
    QTimer m_speechTimer;
    void setSpeechState(const QString& state, const QString& status);
    void recognizeVoiceClip(const QByteArray& clip, int rate);
    void duckReceiveForSpeech(bool on);
    void setPotaSpotStatus(const QString& text, bool ok);
    QTimer m_dxSpotTimer;
    void setDxSpotStatus(const QString& status);
    QTimer m_spotsNotifyTimer;   // at most two spot list updates a second
    QTimer m_spotsAgeTimer;      // spots age out of the age filter
    void setupDxCluster();
    QString dxCallsign() const;
    static int splitDefaultHz(const QString& mode);
    QTimer m_voicePreviewTimer;
    QElapsedTimer m_voicePreviewClock;
    // The eSSB recorder (roadmap 450, MobileEngineEssbRec.cpp).
    // Roadmap 455: the Maestro blocks.
    SliceModel* sliceByLetter(const QString& letter) const;
    QImage m_displayPicture;
    int m_maestroBank{0};
    QStringList m_maestroPans;       // Roadmap 566: the two shown, or none
    bool m_panMovePending = false;   // a slice on its way to the other one
    void maestroRx(const QString& letter);
    struct PanMove {
        QString letter, mode, oldPan, newPan;
        double oldMhz = 0.0, mhz = 0.0;
        int low = 0, high = 0, standIn = -1;
        bool tx = false;
    };
    void moveSliceToPan(SliceModel* slice, const QString& panId);
    void makeMovedSlice(const PanMove& move);
    void closePanadapters(const QStringList& closing, const QString& keep);
    static constexpr int kFnKx3First = 6;  // PF1 after F1-F6
    void runFunctionKey(int key);
    // The KX3 layout: REV held (and the mutes it found), CWT's and KHZ's way back.
    bool m_kx3Rev{false};
    bool m_kx3RevMuteA{false};
    bool m_kx3RevMuteB{false};
    double m_kx3SpanBefore{0.0};
    // NORM: the filter before it, and the one it set (roadmap 566 b).
    struct Kx3Norm { int slice{-1}; QString mode; int lo{0}, hi{0}, setLo{0}, setHi{0}; } m_kx3Norm;
    int m_kx3StepBefore{0};
    QString m_maestroSoloOther;  // the slice a solo muted, to unmute it again
        QObject m_essbHolder;
    bool m_txPlaybackOn{false};
    QTimer m_txPlaybackLimit;
    bool m_essbRecordingNow{false};
    // Roadmap 462: a recording of the radio's own microphone.
    enum class EssbRadioStage { None, Keyed, Recording, Saving };
    EssbRadioStage m_essbRadioStage{EssbRadioStage::None};
    int m_essbRadioSliceId{-1};
    int m_essbRadioPower{-1};
    bool m_essbRadioWasMuted{false};
    int m_essbRadioSlot{-1};
    qint64 m_essbRadioRecordMs{0};
    QByteArray m_essbRadioAudio;
    QElapsedTimer m_essbRadioClock;
    QTimer m_essbRadioTimer;
    QMetaObject::Connection m_essbRadioCapture;
    QMetaObject::Connection m_essbRadioPlayEnd;
    int m_essbRadioRate{0};
    bool m_essbRadioPlaying{false};
    QList<int> m_essbRadioOthersMuted;
    void essbRadioRestoreAudio();
    QString essbRadioRefusal() const;
    void essbRadioStart();
    void essbRadioStop(const QString& why);
    void essbRadioSave(const QString& why);
    void essbRadioAbort(const QString& why);
    int m_essbTargetSlot{-1};
    int m_essbPlayingSlot{-1};
    QString m_essbSavedPlaying;  // roadmap 489
    bool m_essbPlayingCurrent{false};
    double m_essbPlayOffset{0.0};
    QElapsedTimer m_essbPlayClock;
    QVariantMap m_essbRecordChain;
    void essbStartPlay(int slot, double offsetSeconds);
    void essbStopPlay(const QString& why);
    // Roadmap 482: this device's output opened for a replay while the
    // receive audio plays on the radio.
    bool m_essbOpenedOutput{false};
    void onEssbLocalPlaybackFinished();
    void onEssbRecorded(const QByteArray& raw, int rate, const QByteArray& processed);
    void onEssbReplayFinished(bool ended);
    QString essbRefusal(bool microphone) const;
    double essbPlayPosition() const;
    // A held step button repeats faster than the radio confirms a tune
    // over SmartLink: the next step counts from the last target.
    qint64 m_stepTargetHz{0};
    QElapsedTimer m_stepClock;
    QByteArray m_voicePreviewPcm;
    qsizetype m_voicePreviewPos{0};
    void feedVoicePreview();
    void stopVoicePreview();
    bool m_cwKeyHeld{false};
    std::unique_ptr<CwRxModel> m_cwDecoder;
    // Sidetone for CWX (memories, CW text): the radio's own keyer sends it,
    // so this plays the same text locally at the same speed, as the desktop.
    std::unique_ptr<CwxLocalKeyer> m_cwxLocalKeyer;
    std::unique_ptr<IambicKeyer> m_iambicKeyer;
    int m_cwShown{0};
    int m_cwDropped{0};
    int m_cwCostBins[10]{};   // letters by cost, tenths (diagnostics)
    TxCoordinator::Request m_cwPaddleInput;
    bool m_cwPaddleHeld{false};
    std::atomic<bool> m_paddleKeyDown{false};
    std::atomic<int> m_paddleElements{0};   // key-downs from the paddles (diagnostics)
    void syncIambicKeyer();
    void releasePaddles();
    // A left or right Control / Option from GameController (SideKey).
    void onSideKey(int key, bool pressed);
    QStringList m_lastBands;
    void endSpaceElsewhere();
    bool m_keyboardOnPage{false};
    bool m_keyboardInDrawer{false};
    bool m_spacePtt{false};   // PTT held by Space from GameController
    int m_spaceLogged{0};
    bool m_spaceIsPtt{true};  // Setup › Transmit › Space is PTT (roadmap 209)
    bool m_letterKeysTx{true};  // Setup › Transmit › T and A transmit (roadmap 227)
    int m_spaceNotPttLogged{0};
    bool m_sideDit{false};
    bool m_sideDah{false};
    int m_sideKeysLogged{0};
    // A key or paddle press with break-in off: say why nothing goes on air.
    void noteBreakInOff();
    std::atomic<int> m_cwxSidetoneDowns{0};      // key-downs played (diagnostics)
    std::atomic<qint64> m_cwxSidetoneKeyedMs{0};  // time keyed, ms
    std::chrono::steady_clock::time_point m_cwxSidetoneDownAt;  // keyer thread only
    std::unique_ptr<DecoderAudioModel> m_cwAudio;
    std::unique_ptr<RttyDecoder> m_rttyDecoder;
    // The slice's receive audio for the Digi tab's text modes (RTTY and PSK
    // alike; each decoder runs only in its own mode).
    std::unique_ptr<DecoderAudioModel> m_rttyAudio;
    std::unique_ptr<PskDecoder> m_pskDecoder;
    // Olivia (roadmap 453) on the same audio, in PSK's place.
    std::unique_ptr<OliviaDecoder> m_oliviaDecoder;
    // Roadmap 467: fldigi's RSID on the same receive audio while RSID is on.
    std::unique_ptr<RsidDetector> m_rsid;
    // Roadmap 468: JS8 (receive for now, driven by the render tool's js8
    // verb until its tab is agreed).
    std::unique_ptr<class Js8Engine> m_js8;
    // Roadmap 468: JS8 on the Digi tab (MobileEngineJs8.cpp).
    void onJs8Decoded(const QVariantMap& f);
public:
    // Render tests (pictures): a few JS8 frames as if heard (made-up calls).
    void js8Demo();
private:
    void js8StartTx();
    struct Js8Line {
        qint64 ms{0};       // last frame's period
        qint64 firstMs{0};  // first frame's period
        int freq{0};
        int snr{-99};
        QString text;
        QString from;
        bool closed{false};
        bool tx{false};
    };
    QList<Js8Line> m_js8Lines;
    struct Js8Heard { QString call; int snr{-99}; int freq{0}; qint64 ms{0}; };
    QList<Js8Heard> m_js8Heard;
    QList<QPair<QString, int>> m_js8TxFrames;
    QTimer m_js8TxTimer;
    int m_js8TxHz{1500};
    bool m_js8Running{false};
public:
    void setJs8Running(bool on);
    bool js8Running() const { return m_js8Running; }
private:
    void onRsidDetected(int code, double centreHz);
    void updateRsid();
    double m_oliviaOffsetHz{0.0};
    double m_oliviaSnr{0.0};
    std::unique_ptr<SstvDecoder> m_sstvDecoder;
    QVariantMap m_sstvState;
    QVariantList m_sstvGallery;
    QImage m_sstvLive;
    mutable QMutex m_sstvImageMutex;
    int m_sstvLiveVersion{0};
    bool m_sstvTransmitting{false};
    bool m_sstvProcRestore{false};
    int m_sstvTxSeq{0};
    int m_sstvPickSlot{-1};
    void startSstvTx(const QByteArray& audio, const QImage& picture, const QString& modeId, double seconds);
    void onSstvTxFinished();
    void setupSstv();
    void updateSstvDecoder(bool run);
    void loadSstvGallery();
    QString sstvDir() const;
    double m_pskTrackedHz{0.0};
    int m_pskQuality{0};
    bool m_pskLocked{false};
    QString m_rttyDecodedText;
    QString m_rttyStrip;
    qint64 m_rttyStripStart{0};
    float m_rttySnrDb{0.0f};
    bool m_rttyLocked{false};
    // A spot's mark looked for again while its station listens (the
    // display shows no pair then): the spot's frequency and tries left.
    double m_rttySpotMhz{0.0};
    // Keyboard-mode transmit (MobileEngineTextModes.cpp).
    bool m_textTransmitting{false};
    bool m_textProcRestore{false};
    int m_textTxSeq{0};
    QStringList m_textTxQueue;
    int m_rttySpotTries{0};
    // The squelch (appendRttyGated): open, the characters before it opened
    // that may start the text, and one doubtful character held inside a run.
    bool m_rttyGateOpen{false};
    QString m_rttyGatePending;
    QString m_rttyGateHeld;
    QMetaObject::Connection m_rttyMarkConnection;
    QMetaObject::Connection m_rttyShiftConnection;
    QString m_cwDecodedText;
    QStringList m_cwCallsCache;
    QStringList m_textCallsCache;
    bool m_callsRefreshQueued{false};
    void queueCallsRefresh();
    // The mark added when the app went to the background with the decoder on.
    QString m_cwAwayMark;
    QString m_cwStrip;
    QString m_workedCall;
    QDateTime m_workedCallSince;
    // QSOs waiting for their call's lookup (name, QTH), by call.
    QHash<QString, QVariantMap> m_pendingQsos;
    bool m_qsoLogDryRun{false};
    QVariantMap callInfoMap(const CallsignInfo& info) const;
    QVariantMap ctyFields(const QString& call) const;
    void addLookupFields(QVariantMap& r, const QVariantMap& info) const;
    void completePendingQso(const QString& call, const QVariantMap& info);
    bool writeQso(const QVariantMap& r);
    qint64 m_cwStripStart{0};
    // The strip's end before and after the away mark (stream places).
    qint64 m_cwStripBeforeAway{0};
    qint64 m_cwStripAfterAway{0};
    QString m_cwDecoderStats;
    double m_atuTunedFreqMhz{-1.0};
    // Roadmap 355: the ATU status last logged (each change goes to the log).
    int m_atuLoggedStatus{-1};
    // The SWR seen last while the ATU's cycle transmitted.
    double m_atuCycleSwr{0.0};
    // Roadmap 491 (Pentti Parnanen OH6PP): a tune's readings for the log,
    // so a log sent from afar tells the antenna from the tuner: the cycle's
    // first SWR (the antenna as the radio first measures it), its power and
    // length; and a TUNE carrier's SWR and power with the ATU as it stood.
    // The meter's readings (x forward W, y SWR) while the cycle or the
    // carrier is up: only those near its full power count, as the meter
    // reads 1.0 while the power rises and falls.
    QList<QPointF> m_atuSamples;
    qint64 m_atuCycleStartMs{0};
    bool m_tuneCarrierOn{false};
    bool m_tuneCarrierHadAtu{false};
    QList<QPointF> m_tuneSamples;
    void logAtuCycle(const TransmitModel& t, int endStatus);
    double m_compressionDb{0.0};
    double m_alcDbfs{-100.0};
    bool m_alcAvailable{false};
    double m_paTempC{0.0};
    double m_supplyVolts{0.0};
    // The radio's main fan (roadmap 213), read once a second while connected.
    void refreshMainFan();
    QTimer m_mainFanTimer;
    // The meters' readings to QML once a frame (310: at most every 40 ms;
    // 319 a: with the display's frame): the radio's meter packets arrive
    // with up to four TX meter signals each, and each re-ran every meter
    // binding (the GUI thread's largest QML cost, 2026-12-05). The TX flags
    // are checked at every reading still.
    void noteTxMeters();
    void checkTxFlags();
    // Roadmap 319 a: handed to QML with the display's next frame (FramePacer),
    // so a reading makes no frame of its own.
    void onFrameTick();
    bool m_txMetersPending = false;
    bool m_sMeterPending = false;
    bool m_pgxlReadingPending = false;
    bool m_tgxlReadingPending = false;
    void notePgxlReading();
    void noteTgxlReading();
    bool m_flagRadioTx = false;
    bool m_flagVoxMic = false;
    bool m_flagMicLive = false;
    bool m_hasMainFan{false};
    bool m_mainFanLive{false};
    double m_mainFanRpm{0.0};
    double m_mainFanMaxRpm{0.0};
    double m_mainFanSeenRpm{0.0};   // the fastest seen while connected (the scale grows with it)
    bool m_pttHeld{false};
    QString m_pttMicSelection;   // the radio's mic input when PTT keyed (roadmap 246)
    int m_pttKey{0};
    quint32 m_pttKeyScan{0};
    // The modifiers held with m_pttKey, or the whole combination when
    // m_pttKey is 0 (Option alone, Control + Option).
    Qt::KeyboardModifiers m_pttKeyMods;
    // While learning: every modifier held so far.
    Qt::KeyboardModifiers m_pttKeyLearnMods;
    bool m_pttKeyLearning{false};
    // Own keys (roadmap 210): key signature ("Ctrl+1", PortableText) ->
    // MIDI function id; the function a Learn waits a key for; a key that
    // caught another function's key (asked as a MIDI conflict is); a held
    // function (PTT (hold), the paddles) and its key; a key running one.
    QHash<QString, QString> m_keyMap;
    QString m_keyLearnId;
    QString m_keyConflictSig;
    bool m_midiConflictIsKey{false};
    QString m_keyGateId;
    int m_keyGateKey{0};
    bool m_keyActionRunning{false};
    bool m_pttKeyHeld{false};
    // The combination's own key went down with PTT: its release is taken.
    bool m_pttKeyMainDown{false};
    QTimer* m_watchTell{nullptr};       // runs only while the watch's app is in view
    QElapsedTimer m_watchHeard;
    QStringList m_watchBands, m_watchModes;
    int m_watchFault{0};
    bool m_watchThere{false}, m_watchLists{true};
    std::unique_ptr<WatchPtt> m_watchPtt;
    TxDeadman m_watchDeadman;            // the same over's end if this thread stands still
    WatchEar m_watchEar;                // which speaker plays
    QTimer* m_watchEarGuard{nullptr};   // runs only while the watch says that it can play
    bool m_watchPlays{false};
    QTimer* m_watchGuard{nullptr};      // runs only while the watch transmits
    bool m_watchOnAir{false};           // the radio has said so in this over
    qint64 m_watchOffAt{0};             // and since when it has said it no more
    QElapsedTimer m_watchReleased;
    bool m_watchVoice{false};           // the watch's microphone in place of this device's
    int m_watchPieceMs{40};             // and how long its pieces are
    qint64 m_watchVoiceAt{0};           // and when the newest one came
    QString m_watchWhy;                 // told to the watch for a while
    QElapsedTimer m_watchWhyAt;
    BlePttButton* m_pttButton{nullptr}; // made when one is looked for or kept
    QString m_pttButtonBefore;          // in use before another one was looked for
    QString m_pttButtonNote;            // how that search ended, for a moment
    bool m_pttButtonHeld{false};
    bool m_layoutEditing{false};
    int m_testSystemScheme{0};
    // Receive playback silent while the microphone is keyed (duckReceive).
    bool m_rxDucked{false};
    bool m_micPermissionRequested{false};
    bool m_connected{false};
    // The radio's CW pitch was set to 600 this session (it reported 0).
    bool m_cwPitchRepaired{false};
    void repairCwPitch(int hz);
    bool m_micDefaulted{false};
    bool m_displayActive{true};
    // Roadmap 538: in the background the radio sends next to no spectrum.
    void setDisplayActive(bool onScreen);
    void updateAwayRates();
    void wakeAwayRates();   // before a link's tune: the band it leaves keeps the user's own
    QHash<QString, QPair<int, int>> m_awayRates;   // pan id: the user's fps and waterfall rate
    int m_fftFramesSeen{0};
    int m_wfRowsSeen{0};
    quint32 m_otherWfStreamSeen{0};
    bool m_micDefaultEnabled{true};
    RadioCapabilities m_caps;
    SmartLinkClient m_smartLink;
    WanConnection m_wan;
    QList<WanRadioInfo> m_wanRadios;
    WanRadioInfo m_pendingWan;
    QVariantMap m_stationConflict;
    // The SmartLink radio a conflict question is about (-1: a LAN one).
    int m_conflictWanIndex{-1};
    // The SmartLink radio that refused this app, asked about once the app is idle.
    QString m_pendingWanConflict;
    // Slots full on the radio's network: where to connect again (m_lastTarget).
    QString m_conflictLanTarget;
    QVariantMap m_fullConflict;  // the slots-full question, until the connection closes
    bool m_registrationFull{false};
    bool m_registrationRefused{false};
    bool m_wanActive{false};
    bool m_wanUserDisconnect{false};
    // A host name being looked up before connecting (connectToAddress).
    int m_hostLookupId{-1};
    bool m_smartLinkRetried{false};   // one re-sign-in after a refused session
    // A kept sign-in through a network or server outage (roadmap 52): tried
    // again after 5 s, doubling to 60 s, and at once when the network or the
    // app comes back.
    QTimer m_smartLinkRetryTimer;
    int m_smartLinkRetryMs{0};
    // In the background with no radio it waits for the app instead (590).
    bool m_smartLinkRetryWaits{false};
    bool smartLinkUnusedInBackground() const;
    void startSmartLinkRetry();
    void retrySmartLinkSignIn(const QString& why);
    QTimer m_wanReconnectTimer;
    // Roadmap 537: runs while Android's foreground service is kept through
    // the app's own retries after a lost link; when it ends, the service goes.
    QTimer m_serviceHoldTimer;
    void endServiceHold(const char* why);
    void releaseHeldService(const char* why);
    // A network change while the app runs (Wi-Fi to a phone's hotspot and
    // back, the developer's iPad 2026-11-16): the SmartLink server connection
    // is made again at once, and a connect request the server does not
    // answer is asked again over a new one, so nothing waits on a socket left
    // on the network that went.
    QTimer m_connectReadyTimer;
    QTimer m_networkChangeTimer;
    // Background time asked of the system while a reconnect runs (roadmap
    // 84 j: iOS suspended the app halfway through one once its receive audio
    // stopped); released a moment after the session is up (its audio keeps
    // the app running then), when it is given up, or after a minute.
    QTimer m_backgroundHoldTimer;
    bool m_backgroundHeld{false};
    void holdBackgroundTime();
    void releaseBackgroundTime(int afterMs = 0);
    int m_netMedium{-1};
    int m_netReach{-1};
    void noteNetworkChange();
    // Roadmap 366 (Jim Popelarski W5WN): the radio's packet count when the
    // network was reported back, to tell a session that never broke (a
    // false report) from one left on a network that went; -1: none taken.
    int m_netChangePackets{-1};
    // Roadmap 368: the usage summary's minute count and its helpers.
    QTimer m_usageTimer;
    QVariantMap usageCounts() const;
    void addUsage(const QString& key, int n = 1);
    void noteUsageMinute();
    // Roadmap 366: RADE ran when the session went without the operator's
    // Disconnect; it goes on again after the app's own reconnect.
    bool m_radeResume{false};
    QElapsedTimer m_radeResumeClock;
    void resumeRadeAfterReconnect();
    bool m_wanAnswered{false};   // the radio sent its version on this connection
    bool m_wanResumeOnList{false};   // a connect waiting for the server made again
    // The slice as it last was (kept up to date), and the one the session
    // that ended had: a slice the app has to make again after a reconnect
    // gets it back (Rich Yost N2RY: a one-station FLEX-6500, the new slice
    // on the radio's default 14.111 CW after a network change).
    struct SliceState {
        double mhz{0.0};
        QString mode;
        int lo{0};
        int hi{0};
        QString radio;
    };
    SliceState m_sliceNow;
    SliceState m_lostSlice;
    // When the session with that slice ended (ms since the epoch), kept in
    // the settings with the slice (roadmap 242: an app ended by the system
    // in the background put it back too).
    qint64 m_lostSliceAtMs{0};
    bool m_restoreLostSlice{false};
    // The slice to put back is one the app made (a slice recovery): no wait.
    bool m_restoreMadeSlice{false};
    // Roadmap 235 / 242: how long after a session ended its slice is put
    // back on the next connect to that radio: after a loss (a call, the
    // network), after the operator's own Disconnect and after an app start.
    static constexpr qint64 kLostSliceKeepMs = 2 * 60 * 60 * 1000;
    // Whether the lost session's slice is to be put back on this radio now.
    bool lostSliceWanted() const;
public:
    bool sliceFollowsMe() const;
    void setSliceFollowsMe(bool on);
private:
    qint64 lostSliceAgeMs() const;
    // The slice as a session ended (or the app went away while connected)
    // into the settings, and back from them at the start (roadmap 242).
    void saveLastSlice(const SliceState& slice);
    void loadLastSlice();
    QString sliceRadioId() const;
    // Tests: the slice the session has when it is lost next (losttest).
    SliceState m_testLostSlice;
    void noteSliceState();
    QString m_twoToneRestoreMode;    // the radio's tune mode before a two-tone TUNE
    bool m_twoToneOn{false};         // that tune seen on
    bool keyTune();                  // TUNE keyed: false when refused
    void atuPress(bool tuneOnly);
    // The DX cluster: the last line it sent (what it said before closing a
    // login), and when the network last changed (a login refused then is
    // this device's own session from the network before, not another device).
    QString m_dxLastLine;
    QElapsedTimer m_dxNetworkMoved;
    bool m_dxClosedSinceMove{false};   // the closes in a row began after a network change
    // Closed by the radio before it answered: once more with a pause before
    // "wan validate" (Mohammed A71AT's iPad on 5G, 2026-11-16).
    bool m_wanValidateRetried{false};
    bool m_testRefuseFirst{false};   // development: the first remote connection refused
    QHostAddress m_testNat64Prefix;  // development: the radio's TLS through this NAT64 prefix (OKSASDR_TEST_NAT64)
    QString m_smartLinkState{QStringLiteral("signedOut")};
    QVariantMap m_smartLinkReset;
    QString m_smartLinkResetEmail;
    // SmartLink accounts (roadmap 62, MobileEngineSmartLink.cpp): the list
    // (id, email, label) in AppSettings, each account's refresh token in the
    // secure store under smartLinkTokenKey(id); the first account keeps the
    // single key of the builds before (id "").
    QJsonArray loadSmartLinkAccounts() const;
    void storeSmartLinkAccounts(const QJsonArray& accounts);
    int smartLinkAccountIndex(const QString& id) const;
    static QString smartLinkTokenKey(const QString& id);
    QString activeSmartLinkTokenKey() const { return smartLinkTokenKey(m_smartLinkActiveId); }
    void migrateSmartLinkAccounts();
    // A password sign-in done: that e-mail's account made (or found) and active.
    void adoptSmartLinkSignIn();
    void noteSmartLinkAccountLabel();
    void forgetSmartLinkAccount(const QString& id);
    void useSmartLinkAccount(const QString& id);
    void favouriteRadioListed();
    // Connect at start (MobileEngineStart.cpp).
    void noteConnectWay(const QString& kind, const QString& key, const QString& account, const QString& name);
    void rememberLastRadio();
    void beginStartConnect();
    void connectToLastRadio(const QString& what);
    void tryStartConnect();
    void endStartConnect(const QString& why);
    QJsonObject m_connectWay;    // the connect being made: kind, key, account, name
    QJsonObject m_startConnect;  // the radio awaited at this start
    QString m_startConnectName;
    QTimer m_startConnectTimer;
    QString m_smartLinkActiveId;
    QString m_smartLinkPendingEmail;   // a password sign-in under way
    QString m_smartLinkFallbackId;     // the account active before it, if it fails
    bool m_smartLinkHasFallback{false};
    QStringList smartLinkFavouriteSerials() const;   // the active account's
    QString m_favouriteSerial;         // a favourite waiting for its account's list
    QTimer m_favouriteTimer;
    double m_systemTextScale{1.0};   // read at start and on each return to the front
    // The connection doctor's state (MobileEngineDoctor.cpp). m_lastTarget is
    // the radio last tried: an address or host name, or "smartlink:<serial>".
    QString m_lastTarget;
    QString m_checkTarget;
    QVariantList m_check;
    bool m_checkRunning{false};
    int m_checkRun{0};
    void checkStep(const QString& title, const QString& state, const QString& detail);
    void checkFinish();
    void checkSmartLink(const QString& serial);
    void checkAddress(const QString& host, const QHostAddress& address);
    double m_micLevelDbfs{-100.0};
    double m_micPeakDbfs{-100.0};
    double m_forwardPowerW{0.0};
    int m_digiTxLevelDb{0};
    bool m_previewTx{false};
    qint64 m_lastInterlockMs{0};  // when the radio last gave a reason for refusing transmit
    bool m_digiAutoCq{false};
    bool m_digiAutoAnswer{false};
    bool m_digiAutoQso{false};  // the QSO under way is one Answer CQ started
    int m_digiPresenceMin{10};
    int m_digiAnswerCalls{5};
    bool m_digiSkipTx1{false};
    qint64 m_operatorMs{0};     // the last touch, click or key on the app
    // Stations Answer CQ called, and when: not called again for a while.
    QHash<QString, qint64> m_digiAutoTried;
    bool digiOperatorAway() const;
    bool digiFilterPasses(const QVariantMap& row) const;
    void digiAutoAnswerPick(const QVariantList& decodes);
    // FT8 / FT4: a tap on a station's spot calls it (roadmap 224): at once
    // from its latest transmission when it was heard lately, else when it is
    // next heard. digiTune hands the call on at its end (m_digiSpotCall).
    void digiCallSpotted(const QString& spotted, const QString& band);
    bool digiWaitTry(int newRows);
    void digiEndWait(const QString& status);
    int digiRowFrom(const QString& call, const QString& band, qint64 maxAgeMs, int limit) const;
    // Roadmap 378 (Sloan Davis N3UPS): up to three spotted stations waited
    // for at once, base calls in the order tapped; the first one heard is
    // called, the others keep waiting. Empty: none.
    QStringList m_digiWaitCalls;
    QHash<QString, qint64> m_digiWaitAddedMs;  // a double tap's second half does not take one out
    QString m_digiWaitBand;
    QString digiWaitStatus() const;
    QString m_digiSpotCall;       // a spot tap's call on its way through digiTune
    qint64 m_digiSpotCallMs{0};
    // FT8 / FT4 keying its own tones: past setPtt's voice-only check (DIGU
    // is where they transmit; builds 108-112 refused them there).
    bool m_digiKeying{false};
    bool m_pskReporterOn{false};
    class PskReporterUpload* m_psk{nullptr};
    QString m_digiCqParity{QStringLiteral("auto")};
    QString m_digiCqTarget;
    QStringList m_digiCqTargets;
    bool m_digiFromCq{false};  // the QSO under way answered our CQ
    // Hound: on, the pileup shown, the Hz we call on (back after a QSO at
    // the Fox's frequency; not saved), the R+reports sent in this QSO (the second goes
    // 300 Hz off), the Fox as heard (m_digiDx is its base call, as Hounds
    // call it) and when we last called it (a late report from its queue is
    // still answered for three minutes, its QSO timeout).
    bool m_digiHound{false};
    bool m_digiHoundAllHz{false};
    int m_digiHoundCallHz{0};
    int m_digiHoundPrevHz{0};  // FT8's TX Hz before Hound, back when it goes off
    int m_digiHoundRrpts{0};
    QString m_digiHoundFox;
    qint64 m_digiHoundCallMs{0};
    // A Fox's message to us, handled by the Hound rules (true: taken).
    bool digiHoundHandle(const QVariantMap& d);
    void digiHoundReply(int foxHz, const QString& report, int snr);
    bool m_digiDryRun{false};
    // The radio's speech processor, switched off for FT8 / FT4 transmit
    // (it would distort the tones) and back on when decoding stops.
    bool m_digiProcRestore{false};
    // The pan's width before FT8 / FT4 zoomed it to 4 kHz (0: not zoomed),
    // back when the slice leaves DIGU / DIGL for voice.
    double m_digiPrevPanBw{0.0};
    bool m_importing{false};
    // Edits and deletions of the log being written on workers (130).
    int m_qsoChanges{0};
    void changeQsoLog(const QVariantMap& original, const QVariantMap& replacement);
    // The decodes' median DT, smoothed: far from 0 means this device's
    // clock is off (FT8 needs it within about a second).
    double m_digiClockOffset{0.0};
    bool m_digiClockKnown{false};
    // The time server FT8 / FT4 run on (NtpClock), when it last answered.
    NtpClock* m_ntp{nullptr};
    QTimer m_ntpTimer;
    QElapsedTimer m_ntpSynced;
    QString m_digiClockServer;
    void digiFinishQso(const QString& status);
    // Both our call and the other station's are nonstandard (OH6OKSA and,
    // say, SN9Q/QRP): FT8 has no message for a report between them, so the
    // QSO is calls and RR73 only (type 4 messages).
    bool digiNoReports() const;
    double m_digiTxPeakW{0.0};
    // The forward power's peak since PTT was keyed (the release logs it).
    double m_pttPeakW{0.0};
    qint64 m_pttPressedMs{0};   // the last PTT press (a headset's microphone held a second from it)
    quint64 m_pttGen{0};        // counts PTT presses: a delayed release step skips a newer press
    // Peaks of the transmission under way and the last one (radio and a
    // linked amplifier), for the log's TX power.
    bool m_txPeakOn{false};
    double m_txPeakRadioW{0.0};
    double m_txPeakAmpW{0.0};
    double m_lastTxRadioW{0.0};
    double m_lastTxAmpW{0.0};
    qint64 m_lastTxEndMs{0};
    bool linkedAmpOperating() const;
    double linkedAmpForwardW() const;
    double m_digiTxPeakSwr{0.0};
    // The last transmission's peak power and SWR, for the Digi tab.
    double m_digiLastTxW{0.0};
    double m_digiLastTxSwr{0.0};
    double m_swr{1.0};
    bool m_swrValid{false};
    QPointer<SliceModel> m_slice;
    // Roadmap 382: made at the first frame with Auto on; the slices fed while
    // on (each gets one more frame after it goes off, to restore its filter).
    AdaptiveFilterEngine* m_adaptiveEngine{nullptr};
    QSet<int> m_adaptiveFed;
    void applyAdaptiveSettings(SliceModel* slice);
    void bindAdaptiveSlice(SliceModel* slice);
    void feedAdaptiveFilter(const QVector<float>& bins, qint64 emittedNs);
    QPointer<PanadapterModel> m_pan;
    QString m_connectionState{QStringLiteral("idle")};
    QString m_lastError;
    // Roadmap 138: the cause of the coming disconnect, set by whoever asks
    // for it; the link's last error and when it came, for a drop no one asked
    // for; what the connect page shows after an unasked end.
    QString m_disconnectWhy;
    QString m_lastLinkError;
    QElapsedTimer m_lastLinkErrorAge;
    QString m_disconnectCause;
    void noteSessionEnd();
    QString m_radioName;
    // Where this connection reached the radio (383): the address or host
    // name entered, the found radio's address, SmartLink's public address.
    QString m_radioAddress;
    // The saved radio's address this connection was made to, to learn what
    // the radio calls itself (empty for SmartLink and the radios found on
    // the network).
    QString m_savedRadioAddress;
    QJsonArray loadSavedRadios() const;
    void storeSavedRadios(const QJsonArray& radios);
    void rememberSavedRadio(const QString& address);
    void noteSavedRadioName();
    // Roadmap 596 (b): SmartLink used from inside the radio's own network
    // (the server names the same public address for both) does not carry the
    // voice to the radio: such a radio is reached by its own address there.
    bool onOwnNetwork(const WanRadioInfo& radio) const;
    QString homeAddressOf(const QString& serial) const;
    void noteHomeAddress();
    QVariantMap ownNetworkState(const WanRadioInfo& radio) const;
    int m_testSmartLink{0};   // 0 no, 1 away, 2 on the own network
    QString m_homeTriedSerial;         // its address did not answer: SmartLink next
    double m_sMeterDbm{-130.0};
    QTimer m_panPixelsTimer;
    QTimer m_panMoveTimer;
    double m_pendingPanCenterMhz{0.0};
    QTimer m_centreSettleTimer;
    qint64 m_centreUntilMs{0};
    double m_centredMhz{0.0};
    // addTnfWith's settings until the radio reports the new notch: the ids
    // there were before it was asked, and until when to wait.
    struct PendingTnf {
        double freqMhz{0.0};
        int widthHz{0};
        int depth{0};
        bool permanent{false};
        QSet<int> known;
        qint64 untilMs{0};
    };
    PendingTnf m_pendingTnf;
    void applyPendingTnf(int id);
    QTimer m_panPreviewEndTimer;
    double m_panPreviewMhz{0.0};
    qint64 m_panPreviewUntilMs{0};
    int m_panWidth{0};
    int m_panHeight{0};
};

// Exposes the existing MobileEngine to QML as the Engine singleton instead of
// letting QML default-construct a second engine.
struct MobileEngineForeign {
    Q_GADGET
    QML_FOREIGN(AetherSDR::mobile::MobileEngine)
    QML_NAMED_ELEMENT(Engine)
    QML_SINGLETON

public:
    static MobileEngine* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
};

} // namespace AetherSDR::mobile
