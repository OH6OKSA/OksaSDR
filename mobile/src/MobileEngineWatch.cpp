// The watch in the engine (roadmap 531): Setup › App › Watch, off by itself.
// The watch asks for the frequency, a band, a mode and mute; it is told the
// state four times a second while its app is in view, never otherwise.
#include "MobileEngine.h"
#include "WatchLink.h"
#include "WatchTalk.h"

#include "core/AppSettings.h"
#include "models/BandSettings.h"

#include <QLoggingCategory>
#include <QTimer>
#include <QGuiApplication>
#ifdef Q_OS_ANDROID
#include <QPermissions>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kWatchKey = QStringLiteral("MobileWatch");
constexpr int kTellMs = 250, kGoneMs = 5000;
} // namespace

void MobileEngine::setupWatch()
{
    if (!watchLinkAvailable()) {
        return;
    }
    m_watchTell = new QTimer(this);
    m_watchTell->setInterval(kTellMs);
    connect(m_watchTell, &QTimer::timeout, this, &MobileEngine::tellTheWatch);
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
    return watchLinkAvailable()
           && AppSettings::instance().value(kWatchKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setWatchOn(bool on)
{
    if (!m_watchTell || on == watchOn()) {
        return;
    }
    AppSettings::instance().setValue(kWatchKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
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
    m_watchTell->stop();
    m_watchThere = false;
    stopWatchLink();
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
    default: return m_watchThere ? tr("The watch is connected.") : tr("Waiting for the watch: open OksaSDR on it.");
    }
}

void MobileEngine::openWatchLink()
{
    m_watchFault = startWatchLink([this](const QByteArray& line) { watchSaid(line); }, [this](bool there) {
        m_watchThere = there;
        qCInfo(lcMobile) << "watch" << (there ? "connected" : "gone");
        m_watchLists = there;      // the lists once to a watch that just came
        if (!there) {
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
        m_watchTell->start();
    }
    // Nothing from the watch while transmitting, as from every other remote knob.
    if (!m_connected || transmitting()) {
        return;
    }
    switch (ask->what) {
    case WatchAsk::What::Here: break;
    case WatchAsk::What::Tune: tuneTo(ask->hz / 1e6); break;
    case WatchAsk::What::Band: if (bands().contains(ask->word)) { selectBand(ask->word); } break;
    case WatchAsk::What::Mode: if (modes().contains(ask->word)) { setMode(ask->word); } break;
    case WatchAsk::What::Mute: setMuted(ask->on); break;
    }
    if (ask->what != WatchAsk::What::Here) {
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
    s.connected = m_connected;
    if (s.connected) {
        s.radio = radioName();
        s.hz = frequencyMhz() * 1e6;
        s.mode = mode();
        s.band = BandSettings::bandForFrequency(frequencyMhz());
        s.s = sMeterText();
        s.dbm = sMeterDbm();
        s.mute = muted();
        s.tx = transmitting();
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
