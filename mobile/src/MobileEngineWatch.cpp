// The watch in the engine (roadmap 531): Setup › App › Watch, off by itself.
// The watch asks for the frequency, a band, a mode and mute; it is told the
// state four times a second while its app is in view, never otherwise.
//
// PTT on the watch is a setting of its own, off by itself too. It keys through
// setPtt as Space and the Bluetooth PTT button do, so the transmit lock, the
// link's transmit block and the radio's own interlock hold it the same way, but
// also with the phone in a pocket: its safety is the watch's word, heard at
// least every second and a half (WatchPtt). It is let go when that stops, when the link
// drops, when the radio has not begun or has stopped by itself, when no sound
// comes, when somebody ends it on the phone, and after three minutes. With Tap
// on / off, as the app's own PTT has it, the same holds: the word is then the
// watch's app's, not a finger's.
#include "MobileEngine.h"
#include "WatchLink.h"
#include "WatchPtt.h"
#include "WatchTalk.h"
#include "WatchVoice.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/TxCoordinator.h"
#include "models/BandSettings.h"
#include "models/SliceModel.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#ifdef Q_OS_ANDROID
#include <QPermissions>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kWatchKey = QStringLiteral("MobileWatch");
const QString kWatchPttKey = QStringLiteral("MobileWatchPtt");
const QString kWatchTapKey = QStringLiteral("MobileWatchPttToggle");
const QString kWatchEarKey = QStringLiteral("MobileWatchSpeaker");
const QString kWatchMicKey = QStringLiteral("MobileWatchMic");
constexpr int kTellMs = 250, kGoneMs = 5000;
constexpr int kGuardMs = 50;         // how often the over is looked after
constexpr int kStartsMs = 2000;      // the radio transmits within this, or the over ends
constexpr int kStopsMs = 700;        // and may be off this long: pressed again, it goes off and on
constexpr int kMicMs = 1500;         // the phone's microphone gives sound within this, and all the time
constexpr int kWatchMicMs = 2500;    // the watch's is started by the press, and its sound has the link to cross
constexpr int kLateMs = 250;         // the main thread may be this late before the other one lets go
constexpr quint32 kDeadmanSeq = 4000000000u;
constexpr int kLateWordMs = 600;     // the link lags: the watch is told, and its voice makes way
constexpr int kWhyMs = 6000;         // a reason stays this long on the watch

bool isOn(const QString& key)
{
    return AppSettings::instance().value(key, QStringLiteral("False")).toString() == QLatin1String("True");
}

void setOn(const QString& key, bool on)
{
    AppSettings::instance().setValue(key, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
}
} // namespace

void MobileEngine::setupWatch()
{
    if (!watchLinkAvailable()) {
        return;
    }
    m_watchTell = new QTimer(this);
    connect(m_watchTell, &QTimer::timeout, this, &MobileEngine::tellTheWatch);
    m_watchPtt = std::make_unique<WatchPtt>(QRandomGenerator::global()->generate());
    m_watchGuard = new QTimer(this);
    m_watchGuard->setTimerType(Qt::PreciseTimer);
    m_watchGuard->setInterval(kGuardMs);
    connect(m_watchGuard, &QTimer::timeout, this, &MobileEngine::guardWatchPtt);
    m_watchEarGuard = new QTimer(this);
    m_watchEarGuard->setInterval(100);
    connect(m_watchEarGuard, &QTimer::timeout, this, &MobileEngine::lookAfterWatchEar);
    // On the air and off it: told at once, not at the next quarter second.
    connect(&m_session.radioModel(), &RadioModel::radioTransmittingChanged, this, [this] {
        m_watchOnAir = m_watchOnAir || (m_watchPtt->keyed() && m_session.radioModel().isRadioTransmitting());
        if (m_watchTell->isActive()) {
            tellTheWatch();
        }
    });
    // The link outlives the engine at closing: its callbacks may not.
    connect(this, &QObject::destroyed, qApp, [] { stopWatchLink(); });
    if (watchOn()) {
        openWatchLink();
    }
}

bool MobileEngine::watchPossible() const
{
    return watchLinkAvailable();
}

bool MobileEngine::watchOn() const
{
    return watchLinkAvailable() && isOn(kWatchKey);
}

void MobileEngine::setWatchOn(bool on)
{
    if (!m_watchTell || on == watchOn()) {
        return;
    }
    setOn(kWatchKey, on);
    qCInfo(lcMobile) << "watch" << (on ? "on" : "off");
    if (on) {
#ifdef Q_OS_ANDROID
        // Asked only now, when the operator turns the watch on.
        QBluetoothPermission nearby;
        nearby.setCommunicationModes(QBluetoothPermission::Access);
        if (qApp->checkPermission(nearby) == Qt::PermissionStatus::Undetermined) {
            qApp->requestPermission(nearby, this, [this](const QPermission&) {
                if (watchOn()) {
                    openWatchLink();
                }
            });
            return;
        }
#endif
        openWatchLink();
        return;
    }
    watchGone();
    m_watchTell->stop();
    m_watchThere = false;
    m_watchEar.off();
    lookAfterWatchEar();
    stopWatchLink();
    emit watchChanged();
}

int MobileEngine::watchPtt() const
{
    return !isOn(kWatchPttKey) ? 0 : isOn(kWatchTapKey) ? 2 : 1;
}

void MobileEngine::setWatchPtt(int how)
{
    if (!m_watchPtt || how == watchPtt() || how < 0 || how > 2) {
        return;
    }
    // As the app's own: changing it never leaves a transmission on.
    watchGone();
    setOn(kWatchPttKey, how > 0);
    if (how > 0) {
        setOn(kWatchTapKey, how == 2);
    }
    qCInfo(lcMobile) << "PTT on the watch:" << (how == 0 ? "off" : how == 1 ? "hold to talk" : "tap on / off");
    emit watchChanged();
}

bool MobileEngine::watchMic() const
{
    return isOn(kWatchMicKey);
}

void MobileEngine::setWatchMic(bool on)
{
    if (on == watchMic()) {
        return;
    }
    watchGone();
    setOn(kWatchMicKey, on);
    qCInfo(lcMobile) << "the watch's microphone" << (on ? "on" : "off");
    emit watchChanged();
}

bool MobileEngine::watchEar() const
{
    return isOn(kWatchEarKey);
}

void MobileEngine::setWatchEar(bool on)
{
    if (!m_watchEarGuard || on == watchEar()) {
        return;
    }
    setOn(kWatchEarKey, on);
    qCInfo(lcMobile) << "listen on" << (on ? "the watch" : "this device");
    if (!on) {
        m_watchEar.off();
        lookAfterWatchEar();
    }
    emit watchChanged();
}

// Ten times a second while the watch can play: whose turn it is. With Listen
// on: Phone nothing is tapped, encoded or sent.
void MobileEngine::lookAfterWatchEar()
{
    const qint64 now = TxCoordinator::monotonicMs();
    if (m_pttHeld || m_pttTail.isActive() || radioTransmitting()) {
        m_watchEar.hold(now);
    }
    m_watchEar.tick(now);
    const bool plays = m_watchEar.onWatch() && m_connected && watchEar();
    if (!m_watchEar.onWatch() && (!m_watchHeard.isValid() || m_watchHeard.elapsed() > kGoneMs || !watchEar())) {
        m_watchEarGuard->stop();
    }
    if (plays == m_watchPlays || !m_audio) {
        return;
    }
    m_watchPlays = plays;
    qCInfo(lcMobile) << "receive sound:" << (plays ? "on the watch" : "on this device");
    std::function<void(const QByteArray&, int)> tap;
    if (plays) {
        // On the audio's thread; the message goes from this one, where PTT's do.
        tap = [this, sound = std::make_shared<WatchSound>()](const QByteArray& chunk, int rate) {
            sound->feed(reinterpret_cast<const float*>(chunk.constData()), chunk.size() / qsizetype(2 * sizeof(float)), rate, [this](const QByteArray& piece) {
                QMetaObject::invokeMethod(this, [this, piece] {
                    if (!m_watchPlays || muted() || m_pttHeld || m_pttTail.isActive() || radioTransmitting()) {
                        return;
                    }
                    if (const qint64 k = m_watchEar.next(TxCoordinator::monotonicMs()); k > 0) {
                        tellWatch(watchSoundTell(k, piece));
                    }
                }, Qt::QueuedConnection);
            });
        };
    }
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, tap] { audio->setRxAway(tap); }, Qt::QueuedConnection);
    emit watchChanged();
}

QString MobileEngine::watchStatus() const
{
    if (!watchOn()) {
        return {};
    }
    switch (m_watchFault) {
    case 1: return tr("Bluetooth is off on this phone.");
    case 2: return tr("OksaSDR may not use Bluetooth yet: allow Nearby devices for it in the phone's settings, then turn this off and on.");
    case 3: return tr("OksaSDR is not on the watch yet: install it from the watch's app store.");
    default: return m_watchPlays ? tr("The watch is connected and plays the radio's sound.") : m_watchThere ? tr("The watch is connected.") : tr("Waiting for the watch: open OksaSDR on it.");
    }
}

void MobileEngine::openWatchLink()
{
    m_watchFault = startWatchLink([this](const QByteArray& line) { watchSaid(line); }, [this](bool there) {
        m_watchThere = there;
        qCInfo(lcMobile) << "watch" << (there ? "connected" : "gone");
        m_watchLists = there;      // the lists once to a watch that just came
        if (!there) {
            watchGone();
            m_watchTell->stop();
        }
        emit watchChanged();
    });
    emit watchChanged();
}

void MobileEngine::watchSaid(const QByteArray& line)
{
    const std::optional<WatchAsk> ask = watchAsk(line);
    if (!ask) {
        return;
    }
    m_watchHeard.restart();
    if (!m_watchTell->isActive()) {
        m_watchLists = true;
        m_watchTell->start(kTellMs);
        tellTheWatch();
    }
    if (ask->ear > 0 && watchEar() && m_watchThere && m_connected) {
        m_watchEar.heard(ask->ear, TxCoordinator::monotonicMs());
        if (!m_watchEarGuard->isActive()) {
            m_watchEarGuard->start();
        }
    }
    if (ask->what == WatchAsk::What::Ptt) {
        if (const int how = watchPtt(); how > 0) {
            // A tap from a watch that has not heard yet of Hold to talk begins nothing.
            const bool on = ask->on && (!ask->tap || how == 2);
            const qint64 over = m_watchPtt->over();
            takeWatchOrder(m_watchPtt->heard(on, ask->over, ask->seen, TxCoordinator::monotonicMs(), ask->tap));
            if (m_watchPtt->over() != over && m_watchPtt->lastEnd() == WatchPtt::End::LateTap) {
                qCInfo(lcMobile) << "PTT on the watch: a tap that came too late";
                tellWatchWhy(tr("The tap reached the phone too late: tap again."));
            }
        }
        return;
    }
    if (ask->what == WatchAsk::What::Voice) {
        if (ask->seen) {        // spoken with PTT held: as good as "held"
            takeWatchOrder(m_watchPtt->heardVoice(ask->over, ask->seen, TxCoordinator::monotonicMs()));
        }
        // Only into this watch's own over, and what was spoken before the finger
        // rose while the end of that over still goes out.
        const bool its = m_watchPtt->keyed() ? ask->over == m_watchPtt->over()
                                             : m_pttTail.isActive() && m_watchPtt->lastEnd() == WatchPtt::End::Released && ask->over == m_watchPtt->over() - 1;
        if (m_watchVoice && its) {
            if (const QByteArray sound = watchVoiceDecode(ask->voice); !sound.isEmpty()) {
                m_watchVoiceAt = TxCoordinator::monotonicMs();
                m_watchPieceMs = int(sound.size() / 2 * 1000 / kWatchVoiceRate);
                QMetaObject::invokeMethod(m_audio, [audio = m_audio, sound] { audio->feedTxLiveVoice(sound); }, Qt::QueuedConnection);
            }
        }
        return;
    }
    // Nothing from the watch while transmitting, as from every other remote knob.
    if (!m_connected || transmitting()) {
        return;
    }
    switch (ask->what) {
    case WatchAsk::What::Tune: tuneTo(ask->hz / 1e6); break;
    case WatchAsk::What::Band: if (bands().contains(ask->word)) { selectBand(ask->word); } break;
    case WatchAsk::What::Mode: if (modes().contains(ask->word)) { setMode(ask->word); } break;
    case WatchAsk::What::Mute: setMuted(ask->on); break;
    default: return;
    }
    tellTheWatch();
}

// --- PTT -------------------------------------------------------------------

// Why a press on the watch would key nothing, in words that fit a watch; empty
// when it may. setPtt has its own say after this.
QString MobileEngine::watchPttRefusal() const
{
    if (!m_connected || !m_caps.canTransmit) {
        return transmitUnavailableReason();
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return tr("TX is on the other radio.");
    }
    if (m_txBlocked) {
        return tr("Transmit is blocked on the phone.");
    }
    if (txLocked()) {
        return tr("Transmit is locked: unlock it on the phone.");
    }
    if (m_layoutEditing) {
        return tr("The layout is being changed on the phone.");
    }
    // Pressed again while the end of the last over is still going out: it goes on.
    const bool again = m_watchReleased.isValid() && m_watchReleased.elapsed() < 1500 && (!m_pttHeld || m_pttTail.isActive());
    if (!again && (m_pttHeld || radioTransmitting())) {
        return tr("The radio is transmitting already.");
    }
    const SliceModel* tx = txSlice();
    if (!tx) {
        return tr("No slice has TX on the phone.");
    }
    static const QStringList notVoice{QStringLiteral("CW"), QStringLiteral("CWL"), QStringLiteral("DIGU"), QStringLiteral("DIGL"), QStringLiteral("RTTY")};
    if (!radeActive() && notVoice.contains(tx->mode())) {
        return tr("PTT is for voice: the radio is in %1.").arg(tx->mode());
    }
    if (!pttAvailable()) {
        return tr("No microphone is chosen on the phone.");
    }
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    // Android gives a microphone only to an app in front (its service would
    // have to be a microphone one, started there), and iOS lets none begin
    // to record behind others: a carrier without a voice.
    if (transmitAvailable() && !watchMic() && qGuiApp->applicationState() != Qt::ApplicationActive) {
        return tr("Open OksaSDR on the phone, or choose Talk into: Watch in its Setup.");
    }
#endif
    return {};
}

SliceModel* MobileEngine::txSlice() const
{
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s && s->isTxSlice()) {
            return s;
        }
    }
    return nullptr;
}

void MobileEngine::takeWatchOrder(WatchPtt::Order order)
{
    if (order == WatchPtt::Order::None) {
        return;
    }
    const qint64 now = TxCoordinator::monotonicMs();
    if (order == WatchPtt::Order::Key) {
        m_watchWhy.clear();
        QString why = watchPttRefusal();
        if (why.isEmpty()) {
            m_watchOnAir = false;
            m_watchOffAt = 0;
            m_watchVoice = watchMic() && transmitAvailable();
            if (m_watchVoice) {
                QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->setTxLiveVoice(kWatchVoiceRate); }, Qt::QueuedConnection);
            }
            armWatchDeadman();      // from before the radio is keyed
            setPtt(true, QStringLiteral("PTT on the watch"));
            if (!m_pttHeld) {
                why = tr("The radio did not accept it: see the phone.");
            } else {
                armWatchDeadman();  // anew: the first may have fired before the radio was keyed
            }
        }
        if (!why.isEmpty()) {
            m_watchDeadman.disarm();
            endWatchVoice();
            m_watchPtt->ended();
            qCInfo(lcMobile).noquote() << "PTT on the watch: refused," << why;
            tellWatchWhy(why);
            return;
        }
        qCInfo(lcMobile).noquote() << (m_watchPtt->tapped() ? "PTT on the watch: tapped on," : "PTT on the watch: down,") << (m_watchVoice ? "the watch's microphone" : "the microphone in use here");
        m_watchGuard->start();
        m_watchTell->start(int(WatchPtt::kBeatMs));
        tellTheWatch();
        return;
    }
    m_watchGuard->stop();
    if (m_watchTell->isActive()) {
        m_watchTell->start(kTellMs);
    }
    QString why;
    // "released" gives the end of the voice its time; anything else stops at once.
    QString reason = QStringLiteral("PTT on the watch: released");
    switch (m_watchPtt->lastEnd()) {
    case WatchPtt::End::Released:
        m_watchReleased.start();
        break;
    case WatchPtt::End::Silent:
        reason = QStringLiteral("PTT on the watch: nothing heard from it");
        why = tr("The link to the watch was too slow: the transmission ended.");
        break;
    case WatchPtt::End::LinkGone:
        reason = QStringLiteral("PTT on the watch: its link is gone");
        break;
    case WatchPtt::End::TooLong:
        reason = QStringLiteral("PTT on the watch: time limit");
        why = tr("The transmission ended after %1 minutes.").arg(WatchPtt::kLongestMs / 60000);
        setLastError(tr("Transmit stopped after %1 minutes (PTT on the watch).").arg(WatchPtt::kLongestMs / 60000));
        break;
    default: break;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("%1; %2 s, the watch's longest silence %3 ms")
                                      .arg(reason).arg((now - m_watchPtt->keyedAt()) / 1000.0, 0, 'f', 1).arg(m_watchPtt->longestGapMs());
    setPtt(false, reason);
    m_watchDeadman.keep(pttTailNowMs() + kLateMs);     // until the end of the voice has gone out
    if (m_watchPtt->lastEnd() == WatchPtt::End::Silent || m_watchPtt->lastEnd() == WatchPtt::End::LinkGone) {
        setLastError(tr("The watch's link was lost: the transmission ended."));
    }
    if (!why.isEmpty()) {
        tellWatchWhy(why);
    } else if (m_watchTell->isActive()) {
        tellTheWatch();
    }
}

// Everything above and below runs on the main thread. When that stands still,
// neither the watch nor the timers are heard, and the radio stayed on the air
// (36 s in a trial on a busy computer): then another thread lets it go, by the
// same second. Over SmartLink the connection is the main thread's own: there it
// can only end the sound.
void MobileEngine::armWatchDeadman()
{
    RadioConnection* const radio = m_session.radioModel().connection();
    m_watchDeadman.disarm();
    m_txSendStats->shut = false;
    m_watchDeadman.arm(WatchPtt::kSilentMs + kLateMs, [radio, stats = m_txSendStats] {
        stats->shut = true;
        if (radio) {
            // A number of its own: the model waits for no answer to it.
            QMetaObject::invokeMethod(radio, [radio] { radio->writeCommand(kDeadmanSeq, QStringLiteral("xmit 0")); }, Qt::QueuedConnection);
        }
        qCWarning(lcMobile) << "PTT on the watch: the app stands still, the radio let go by the other thread";
    });
}

// Every 50 ms while the watch holds the transmitter.
void MobileEngine::guardWatchPtt()
{
    takeWatchOrder(m_watchPtt->tick(TxCoordinator::monotonicMs()));
    if (!m_watchPtt->keyed()) {
        m_watchGuard->stop();
        return;
    }
    const qint64 now = TxCoordinator::monotonicMs(), since = now - m_watchPtt->keyedAt();
    const bool onAir = m_session.radioModel().isRadioTransmitting();
    m_watchOnAir = m_watchOnAir || onAir;
    m_watchOffAt = onAir || !m_watchOnAir ? 0 : m_watchOffAt ? m_watchOffAt : now;
    QString why;
    if (!m_pttHeld) {
        why = tr("The transmission was ended on the phone.");
    } else if (m_watchOffAt && now - m_watchOffAt > kStopsMs) {
        why = tr("The radio stopped transmitting.");
    } else if (!m_watchOnAir && since > kStartsMs) {
        why = tr("The radio did not begin to transmit.");
    } else if (m_watchVoice ? now - std::max<qint64>(m_watchVoiceAt, m_watchPtt->keyedAt()) > kWatchMicMs
                            : transmitAvailable() && now - std::max<qint64>(m_audio->txMicLastMs(), m_watchPtt->keyedAt()) > kMicMs) {
        // The phone may give an app behind others no microphone, and the watch's
        // may be taken, by a call for one, in the middle too: a transmitter
        // without a voice is not left on.
        why = m_watchVoice ? tr("The watch's microphone gives no sound.") : tr("The phone's microphone gives no sound.");
    }
    if (why.isEmpty()) {
        m_watchDeadman.keep(m_watchPtt->goodForMs(now) + kLateMs);
        return;
    }
    m_watchPtt->ended();
    m_watchGuard->stop();
    m_watchTell->start(kTellMs);
    if (m_pttHeld) {
        setPtt(false, QStringLiteral("PTT on the watch: ") + why);
    }
    qCInfo(lcMobile).noquote() << "PTT on the watch: ended," << why;
    tellWatchWhy(why);
}

// The link dropped, the watch's app left the front or a setting changed.
void MobileEngine::watchGone()
{
    if (m_watchPtt) {
        takeWatchOrder(m_watchPtt->linkGone());
    }
}

// The phone put away in the middle of the watch's over: with the watch's or the
// radio's own microphone nothing of it is missed, and the heartbeat goes on.
bool MobileEngine::watchTalksWithoutMe() const
{
    return m_watchPtt && m_watchPtt->keyed() && (m_watchVoice || !transmitAvailable());
}

void MobileEngine::endWatchVoice()
{
    if (m_watchVoice) {
        m_watchVoice = false;
        QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->setTxLiveVoice(0); }, Qt::QueuedConnection);
    }
}

void MobileEngine::tellWatchWhy(const QString& why)
{
    m_watchWhy = why;
    m_watchWhyAt.start();
    if (m_watchTell->isActive()) {
        tellTheWatch();
    }
}

void MobileEngine::tellTheWatch()
{
    if (!m_watchHeard.isValid() || m_watchHeard.elapsed() > kGoneMs) {
        m_watchTell->stop();
        return;
    }
    WatchState s;
    s.n = m_watchPtt->stamp(TxCoordinator::monotonicMs());
    s.connected = m_connected;
    if (s.connected) {
        s.radio = radioName();
        s.hz = frequencyMhz() * 1e6;
        s.mode = mode();
        s.band = BandSettings::bandForFrequency(frequencyMhz());
        s.s = sMeterText();
        s.dbm = sMeterDbm();
        s.mute = muted();
        // The radio's own word, not the button's: transmitting() turns true at
        // the press already.
        s.tx = transmitting() && m_session.radioModel().isRadioTransmitting();
        if (s.tx) {
            s.watts = forwardPowerW();
            s.swr = swrValid() ? swr() : 0.0;
        }
        s.ear = watchEar();
        s.ptt = watchPtt() > 0;
        if (s.ptt) {
            s.tap = watchPtt() == 2;
            if (const qint64 left = m_watchPtt->leftMs(TxCoordinator::monotonicMs()); left <= WatchPtt::kWarnMs) {
                s.left = int(std::max<qint64>(0, (left + 999) / 1000));
            }
            s.over = m_watchPtt->over();
            if (const qint64 age = m_watchPtt->proofAgeMs(TxCoordinator::monotonicMs()); age > kLateWordMs) {
                s.late = int(age);
            }
            // Let go, the end of the voice still goes out: that is the watch's too.
            s.mine = m_watchPtt->keyed() || (s.tx && m_watchReleased.isValid() && m_watchReleased.elapsed() < 1500);
            s.mic = m_caps.canTransmit && !transmitAvailable() ? QStringLiteral("radio") : watchMic() ? QStringLiteral("watch") : QStringLiteral("phone");
            if (const SliceModel* tx = txSlice(); tx && tx != m_slice) {
                s.txHz = tx->frequency() * 1e6;     // split: it is not the frequency shown
            }
            if (!m_watchWhy.isEmpty() && m_watchWhyAt.elapsed() > kWhyMs) {
                m_watchWhy.clear();
            }
            s.why = m_watchWhy;
        }
        s.bands = bands();
        s.modes = modes();
        if (s.bands != m_watchBands || s.modes != m_watchModes) {
            m_watchBands = s.bands;
            m_watchModes = s.modes;
            m_watchLists = true;
        }
    }
    tellWatch(watchTell(s, m_watchLists));
    m_watchLists = m_watchLists && !s.connected;
}

} // namespace AetherSDR::mobile
