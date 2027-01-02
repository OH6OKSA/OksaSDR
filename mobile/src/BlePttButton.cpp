#include "BlePttButton.h"

#include <QLoggingCategory>

#ifdef HAVE_BLE_PTT
#include <QBluetoothAddress>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothUuid>
#include <QCoreApplication>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyController>
#include <QLowEnergyDescriptor>
#include <QLowEnergyService>
#if QT_CONFIG(permissions)
#include <QPermissions>
#endif
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

int BlePttButton::pressOf(const QByteArray& value)
{
    // Buttons made for push-to-talk apps that send words instead of a byte.
    if (value.startsWith("+PTT=")) {
        const char what = value.size() > 5 ? value.at(5) : '\0';
        return what == 'P' ? 1 : what == 'R' ? 0 : -1;
    }
    // One byte is what the others send; anything longer is another kind of
    // device behind the same service (a serial module), and it must never
    // key the transmitter.
    if (value.size() != 1) {
        return -1;
    }
    return value.at(0) == 0x01 ? 1 : value.at(0) == 0x00 ? 0 : -1;
}

#ifdef HAVE_BLE_PTT
namespace {
// A kept button's link that has not come up in this time is given up and the
// button is looked for instead (roadmap 567 h): Android waits for half a
// minute and then says only "Unknown Error".
constexpr int kLinkMs = 12000;
} // namespace
#endif

BlePttButton::BlePttButton(QObject* parent) : QObject(parent)
{
#ifdef HAVE_BLE_PTT
    m_findTimer.setSingleShot(true);
    m_candidateTimer.setSingleShot(true);
    m_retryTimer.setSingleShot(true);
    connect(&m_findTimer, &QTimer::timeout, this, [this] {
        qCInfo(lcMobile) << "PTT button: none found in 45 s";
        endFind(State::NotFound);
    });
    connect(&m_candidateTimer, &QTimer::timeout, this, [this] {
        // Linked, but nobody has pressed it yet: listened to for as long as
        // no other is near, while the others are looked for (roadmap 567 g,
        // Tim Vite K9RZL: his microphone was let go after 12 s of the 45).
        if (m_subscribed) {
            qCInfo(lcMobile).noquote() << "PTT button: no press yet from" << m_current.name() << "- still listening, and looking for others";
            m_listeningOn = true;
            startSearch();
            return;
        }
        // This one did not answer: the next.
        qCInfo(lcMobile).noquote() << "PTT button: no answer from" << m_current.name();
        dropLink();
        nextCandidate();
    });
    connect(&m_retryTimer, &QTimer::timeout, this, &BlePttButton::connectKept);
    m_linkTimer.setSingleShot(true);
    connect(&m_linkTimer, &QTimer::timeout, this, [this] { onLinkEnded(QStringLiteral("no answer in %1 s").arg(kLinkMs / 1000)); });
#endif
}

BlePttButton::~BlePttButton() = default;

void BlePttButton::setState(State state)
{
    if (state != m_state) {
        m_state = state;
        emit changed();
    }
}

void BlePttButton::setPressed(bool pressed)
{
    if (pressed != m_pressed) {
        m_pressed = pressed;
        emit pressedChanged(pressed);
    }
}

#ifndef HAVE_BLE_PTT

bool BlePttButton::available()
{
    return false;
}

void BlePttButton::setKept(const QString& kept)
{
    m_kept = kept;
    m_name = kept.section(QLatin1Char('|'), 1);
}

void BlePttButton::use(const QString& kept) { setKept(kept); }
void BlePttButton::find(const QStringList&) {}
void BlePttButton::cancelFind() {}
void BlePttButton::forget() {}
void BlePttButton::setInFront(bool inFront)
{
    m_inFront = inFront;
}

#else

namespace {
constexpr int kFindMs = 45000;
// One device of the kind near by: its link, and a press from it.
constexpr int kCandidateMs = 12000;
// Links tried to the same device in one search.
constexpr int kTries = 3;
// The press that found the button, or one right after it, is not a
// transmission.
constexpr int kLearnQuietMs = 3000;

const QBluetoothUuid kButtonService(quint16(0xFFE0));
const QBluetoothUuid kButtonState(quint16(0xFFE1));

// What tells the device from the others: its address, or on Apple's systems
// (no address given) the identifier the system has for it.
QString idOf(const QBluetoothDeviceInfo& info)
{
#if defined(Q_OS_MACOS) || defined(Q_OS_IOS)
    return info.deviceUuid().toString();
#else
    return info.address().toString();
#endif
}

QBluetoothDeviceInfo infoOf(const QString& id, const QString& name)
{
#if defined(Q_OS_MACOS) || defined(Q_OS_IOS)
    QBluetoothDeviceInfo info(QBluetoothUuid(id), name, 0);
#else
    QBluetoothDeviceInfo info(QBluetoothAddress(id), name, 0);
#endif
    info.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);
    return info;
}

bool namedPtt(const QString& name)
{
    return name.startsWith(QLatin1String("PTT"), Qt::CaseInsensitive)
        || name.contains(QLatin1String("-PTT"), Qt::CaseInsensitive);
}

// A hand microphone with a PTT (567 c; Sloan Davis N3UPS's TIDRADIO
// TID-MIC-Q2L): looked at too, so that the log tells what it offers. It is
// kept only like every other button, after a press from it.
bool namedMic(const QString& name)
{
    // The hand microphones made for the walkie-talkie apps go by a bare model
    // name (Tim Vite K9RZL: a Uniwa BM008; the Inrico B01 and B02).
    static const QStringList models{QStringLiteral("BM008"), QStringLiteral("BM-008"), QStringLiteral("B01"), QStringLiteral("B02")};
    const QString plain = name.trimmed();
    return plain.contains(QLatin1String("-MIC"), Qt::CaseInsensitive)
        || plain.contains(QLatin1String("Inrico"), Qt::CaseInsensitive)
        || plain.startsWith(QLatin1String("BM008"), Qt::CaseInsensitive)
        || models.contains(plain, Qt::CaseInsensitive);
}
} // namespace

bool BlePttButton::available()
{
    return true;
}

bool BlePttButton::looksLikeButton(const QBluetoothDeviceInfo& info) const
{
    return (info.coreConfigurations() & QBluetoothDeviceInfo::LowEnergyCoreConfiguration)
        && (info.serviceUuids().contains(kButtonService) || namedPtt(info.name()) || namedMic(info.name()));
}

void BlePttButton::setKept(const QString& kept)
{
    m_kept = kept;
    m_name = kept.section(QLatin1Char('|'), 1);
    if (m_kept.isEmpty()) {
        setState(State::None);
        return;
    }
    if (!m_inFront) {
        setState(State::Waiting); // setInFront connects it
        return;
    }
    withPermission([this] { connectKept(); });
}

// The system's Bluetooth permission, asked only here: at Find, or for a
// button already kept.
void BlePttButton::withPermission(const std::function<void()>& then)
{
#if QT_CONFIG(permissions)
    QBluetoothPermission permission;
    permission.setCommunicationModes(QBluetoothPermission::Access);
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Granted:
        break;
    case Qt::PermissionStatus::Denied:
        qCInfo(lcMobile) << "PTT button: Bluetooth is not allowed for the app";
        m_finding = false;
        setState(State::Denied);
        return;
    case Qt::PermissionStatus::Undetermined:
        setState(State::Asking);
        qApp->requestPermission(permission, this, [this, then](const QPermission& result) {
            if (m_state != State::Asking) {
                return; // cancelled meanwhile
            }
            if (result.status() == Qt::PermissionStatus::Granted) {
                then();
                return;
            }
            qCInfo(lcMobile) << "PTT button: the Bluetooth permission was refused";
            m_finding = false;
            setState(State::Denied);
        });
        return;
    }
#endif
    then();
}

void BlePttButton::use(const QString& kept)
{
    m_finding = false;
    m_findTimer.stop();
    m_retryTimer.stop();
    m_retries = 0;
    m_sinceKept.invalidate();
    stopSearch();
    dropLink();
    if (!kept.isEmpty()) {
        m_name = kept.section(QLatin1Char('|'), 1);
        setState(State::Connecting); // not the state of the one let go
    }
    setKept(kept);
}

void BlePttButton::find(const QStringList& skip)
{
    if (m_finding || found()) {
        return;
    }
    m_finding = true;
    m_tried.clear();
    m_skip = skip;
    withPermission([this] {
        qCInfo(lcMobile) << "PTT button: looking for one";
        m_findTimer.start(kFindMs);
        setState(State::Searching);
        startSearch();
    });
}

void BlePttButton::cancelFind()
{
    if (m_finding) {
        qCInfo(lcMobile) << "PTT button: search cancelled";
        endFind(State::None);
    }
}

void BlePttButton::endFind(State state)
{
    m_finding = false;
    m_findTimer.stop();
    stopSearch();
    dropLink();
    setState(state);
}

void BlePttButton::forget()
{
    if (!found()) {
        return;
    }
    qCInfo(lcMobile).noquote() << "PTT button: forgotten," << m_name;
    m_retryTimer.stop();
    stopSearch();
    dropLink();
    m_kept.clear();
    m_name.clear();
    emit keptChanged();
    setState(State::None);
    emit changed();
}

void BlePttButton::setInFront(bool inFront)
{
    if (inFront == m_inFront) {
        return;
    }
    m_inFront = inFront;
    if (!inFront) {
        m_retryTimer.stop();
        if (m_finding) {
            // Android's own permission question comes in front too; the
            // answer brings the app back, and the search goes on from it.
            if (m_state != State::Asking) {
                cancelFind();
            }
        } else if (!m_link) {
            stopSearch();
        }
    } else if (found() && !m_link && !m_finding) {
        m_retries = 0;
        withPermission([this] { connectKept(); });
    }
}

void BlePttButton::startSearch()
{
    if (!m_agent) {
        m_agent = new QBluetoothDeviceDiscoveryAgent(this);
        connect(m_agent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this, &BlePttButton::onDevice);
        // A name or a service may come after the first advertisement.
        connect(m_agent, &QBluetoothDeviceDiscoveryAgent::deviceUpdated, this,
                [this](const QBluetoothDeviceInfo& info, QBluetoothDeviceInfo::Fields) { onDevice(info); });
        connect(m_agent, &QBluetoothDeviceDiscoveryAgent::finished, this, [this] {
            if (m_link && !m_listeningOn) {
                return;
            }
            if (m_finding) {
                startSearch(); // until the 45 s are over
            } else if (found()) {
                retryLater();
            }
        });
        connect(m_agent, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this, [this](QBluetoothDeviceDiscoveryAgent::Error error) {
            qCInfo(lcMobile).noquote() << "PTT button: Bluetooth search:" << m_agent->errorString();
            if (m_listeningOn) {
                return;   // the one linked is listened to all the same
            }
            const State why = error == QBluetoothDeviceDiscoveryAgent::MissingPermissionsError ? State::Denied : State::Off;
            if (m_finding) {
                endFind(why);
            } else {
                setState(why);
                retryLater();
            }
        });
    }
    m_agent->setLowEnergyDiscoveryTimeout(m_finding ? kFindMs : 10000);
    m_agent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

void BlePttButton::stopSearch()
{
    if (m_agent && m_agent->isActive()) {
        m_agent->stop();
    }
}

void BlePttButton::onDevice(const QBluetoothDeviceInfo& info)
{
    if (m_link && !m_listeningOn) {
        return;
    }
    if (!m_finding) {
        // A kept button seen again: a system that finds it only so.
        if (found() && idOf(info) == m_kept.section(QLatin1Char('|'), 0, 0)) {
            connectTo(info);
        }
        return;
    }
    if (!looksLikeButton(info) || m_skip.contains(idOf(info)) || m_tried.value(idOf(info)) >= kTries) {
        return;
    }
    if (m_listeningOn) {
        if (idOf(info) == idOf(m_current)) {
            return;
        }
        dropLink();
    }
    connectTo(info);
}

void BlePttButton::nextCandidate()
{
    if (m_finding) {
        setState(State::Searching);
        startSearch();
    }
}

void BlePttButton::connectKept()
{
    if (!found() || m_link || m_finding) {
        return;
    }
    connectTo(infoOf(m_kept.section(QLatin1Char('|'), 0, 0), m_name));
}

void BlePttButton::connectTo(const QBluetoothDeviceInfo& info)
{
    // A search and a link at once disturb each other on several systems.
    if (m_agent && m_agent->isActive()) {
        m_agent->stop();
    }
    m_current = info;
    m_subscribed = false;
    m_ignoreUntilUp = false;
    m_otherValues = 0;
    if (m_finding) {
        ++m_tried[idOf(info)];
        m_candidateTimer.start(kCandidateMs);
        qCInfo(lcMobile).noquote() << "PTT button: trying" << info.name();
    } else {
        m_linkTimer.start(kLinkMs);
        if (m_retries > 0) {
            qCInfo(lcMobile).noquote() << "PTT button: trying" << m_name << "again, try" << m_retries;
        }
        if (m_state != State::Waiting) {
            setState(State::Connecting);
        }
    }
    m_link = QLowEnergyController::createCentral(info, this);
    connect(m_link, &QLowEnergyController::connected, this, [this] { m_link->discoverServices(); });
    connect(m_link, &QLowEnergyController::discoveryFinished, this, &BlePttButton::onServices);
    connect(m_link, &QLowEnergyController::disconnected, this, [this] { onLinkEnded(QStringLiteral("disconnected")); });
    connect(m_link, &QLowEnergyController::errorOccurred, this, [this](QLowEnergyController::Error) {
        onLinkEnded(m_link->errorString());
    });
    m_link->connectToDevice();
}

void BlePttButton::onServices()
{
    if (!m_link) {
        return;
    }
    m_service = m_link->createServiceObject(kButtonService, m_link);
    if (!m_service) {
        if (!listenToOthers()) {
            m_tried[idOf(m_current)] = kTries;
            onLinkEnded(QStringLiteral("not a button (no service of its own)"));
        }
        return;
    }
    connect(m_service, &QLowEnergyService::characteristicChanged, this,
            [this](const QLowEnergyCharacteristic& c, const QByteArray& value) {
                if (c.uuid() == kButtonState) {
                    onValue(value);
                }
            });
    connect(m_service, &QLowEnergyService::descriptorWritten, this,
            [this](const QLowEnergyDescriptor&, const QByteArray&) { onSubscribed(); });
    connect(m_service, &QLowEnergyService::stateChanged, this, [this](QLowEnergyService::ServiceState state) {
        if (state != QLowEnergyService::RemoteServiceDiscovered) {
            return;
        }
        const QLowEnergyCharacteristic c = m_service->characteristic(kButtonState);
        if (!c.isValid() || !(c.properties() & QLowEnergyCharacteristic::Notify)) {
            m_tried[idOf(m_current)] = kTries;
            onLinkEnded(QStringLiteral("not a button (no notifications on FFE1)"));
            return;
        }
        const QLowEnergyDescriptor cccd = c.clientCharacteristicConfiguration();
        qCInfo(lcMobile).noquote() << "PTT button: FFE1 properties" << QString::number(int(c.properties()), 16) << "descriptors"
                                   << c.descriptors().size() << (cccd.isValid() ? "" : "(no way to turn its presses on)");
        if (cccd.isValid()) {
            m_service->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
        } else {
            onSubscribed();
        }
    });
    connect(m_service, &QLowEnergyService::errorOccurred, this, [](QLowEnergyService::ServiceError error) {
        qCInfo(lcMobile) << "PTT button: service error" << int(error);
    });
    // Without the values Qt's Apple code never looks for the descriptors
    // either (btcentralmanager.mm, didDiscoverCharacteristicsForService), so
    // there was nothing to turn the presses on with: Sloan Davis N3UPS's
    // PTT-Z was connected and silent on an iPhone (roadmap 567). FFE1 is not
    // readable on these buttons, so the full way asks them no more than that.
#if defined(Q_OS_MACOS) || defined(Q_OS_IOS)
    m_service->discoverDetails(QLowEnergyService::FullDiscovery);
#else
    m_service->discoverDetails(QLowEnergyService::SkipValueDiscovery);
#endif

    // The battery, when the button tells it.
    m_batteryService = m_link->createServiceObject(QBluetoothUuid(QBluetoothUuid::ServiceClassUuid::BatteryService), m_link);
    if (m_batteryService) {
        const auto level = [this](const QLowEnergyCharacteristic& c, const QByteArray& value) {
            if (c.uuid() == QBluetoothUuid(QBluetoothUuid::CharacteristicType::BatteryLevel) && value.size() == 1) {
                const int percent = quint8(value.at(0));
                if (percent <= 100 && percent != m_battery) {
                    m_battery = percent;
                    emit changed();
                }
            }
        };
        connect(m_batteryService, &QLowEnergyService::characteristicRead, this, level);
        connect(m_batteryService, &QLowEnergyService::characteristicChanged, this, level);
        connect(m_batteryService, &QLowEnergyService::stateChanged, this, [this, level](QLowEnergyService::ServiceState state) {
            if (state != QLowEnergyService::RemoteServiceDiscovered) {
                return;
            }
            const QLowEnergyCharacteristic c =
                m_batteryService->characteristic(QBluetoothUuid(QBluetoothUuid::CharacteristicType::BatteryLevel));
            if (!c.isValid()) {
                return;
            }
            level(c, c.value());
            const QLowEnergyDescriptor cccd = c.clientCharacteristicConfiguration();
            if (cccd.isValid() && (c.properties() & QLowEnergyCharacteristic::Notify)) {
                m_batteryService->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
            }
        });
        m_batteryService->discoverDetails();
    }
}

// A button or a hand microphone without the usual service (roadmap 567 c):
// every service of its own is listened to, and only a press known by its
// bytes counts. False when it has none.
bool BlePttButton::listenToOthers()
{
    QStringList offered;
    QList<QBluetoothUuid> own;
    for (const QBluetoothUuid& id : m_link->services()) {
        offered << id.toString(QUuid::WithoutBraces);
        bool isShort = false;
        const quint16 number = id.toUInt16(&isShort);
        // Not the ones every device has: access, attributes, who made it,
        // its battery, and a keyboard's (the system takes that one).
        if (!isShort || (number != 0x1800 && number != 0x1801 && number != 0x180A && number != 0x180F && number != 0x1812)) {
            own << id;
        }
    }
    qCInfo(lcMobile).noquote() << "PTT button:" << m_current.name() << "offers"
                               << (offered.isEmpty() ? QStringLiteral("no services") : offered.join(QLatin1String(", ")));
    for (const QBluetoothUuid& id : std::as_const(own)) {
        QLowEnergyService* service = m_link->createServiceObject(id, m_link);
        if (!service) {
            continue;
        }
        connect(service, &QLowEnergyService::characteristicChanged, this,
                [this](const QLowEnergyCharacteristic&, const QByteArray& value) { onValue(value); });
        connect(service, &QLowEnergyService::descriptorWritten, this,
                [this](const QLowEnergyDescriptor&, const QByteArray&) { onSubscribed(); });
        connect(service, &QLowEnergyService::stateChanged, this, [service](QLowEnergyService::ServiceState state) {
            if (state != QLowEnergyService::RemoteServiceDiscovered) {
                return;
            }
            for (const QLowEnergyCharacteristic& c : service->characteristics()) {
                const QLowEnergyDescriptor cccd = c.clientCharacteristicConfiguration();
                qCInfo(lcMobile).noquote() << "PTT button:" << service->serviceUuid().toString(QUuid::WithoutBraces) << "has"
                                           << c.uuid().toString(QUuid::WithoutBraces) << "properties" << QString::number(int(c.properties()), 16);
                if (cccd.isValid() && (c.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate))) {
                    service->writeDescriptor(cccd, c.properties() & QLowEnergyCharacteristic::Notify
                                                       ? QLowEnergyCharacteristic::CCCDEnableNotification
                                                       : QLowEnergyCharacteristic::CCCDEnableIndication);
                }
            }
        });
#if defined(Q_OS_MACOS) || defined(Q_OS_IOS)
        service->discoverDetails(QLowEnergyService::FullDiscovery);  // as above: the descriptors come only so
#else
        service->discoverDetails(QLowEnergyService::SkipValueDiscovery);
#endif
    }
    return !own.isEmpty();
}

// Its presses come from now on.
void BlePttButton::onSubscribed()
{
    if (m_subscribed) {
        return;
    }
    m_subscribed = true;
    m_linkTimer.stop();
    if (m_finding) {
        qCInfo(lcMobile).noquote() << "PTT button: listening to" << m_current.name();
    }
    if (!m_finding) {
        m_retries = 0;
        qCInfo(lcMobile).noquote() << "PTT button: connected," << m_name;
        setState(State::Connected);
    } else if (namedPtt(m_current.name())) {
        // Made for this, by its name. Another kind of device behind the
        // same service is kept only when a press comes from it.
        keep();
    }
}

void BlePttButton::keep()
{
    m_finding = false;
    m_findTimer.stop();
    m_candidateTimer.stop();
    m_name = m_current.name().trimmed();
    if (m_name.isEmpty()) {
        m_name = tr("Button");
    }
    m_kept = idOf(m_current) + QLatin1Char('|') + m_name;
    m_retries = 0;
    m_sinceKept.start();
    qCInfo(lcMobile).noquote() << "PTT button: found and kept," << m_name;
    emit keptChanged();
    setState(State::Connected);
}

void BlePttButton::onValue(const QByteArray& value)
{
    const int press = pressOf(value);
    if (press < 0) {
        // Not a press as these buttons are known to send it. Written down
        // (a few times only), so that a log tells what another make sends.
        if (m_otherValues < (m_finding ? 40 : 12)) {
            ++m_otherValues;
            qCInfo(lcMobile).noquote() << "PTT button: not a press," << value.size() << "bytes:" << value.left(16).toHex(' ');
        }
        return;
    }
    if (m_finding) {
        if (press == 1) {
            m_ignoreUntilUp = true;
            keep();
        }
        return;
    }
    if (press == 1 && m_sinceKept.isValid() && m_sinceKept.elapsed() < kLearnQuietMs) {
        m_ignoreUntilUp = true;
        return;
    }
    if (press == 0) {
        m_ignoreUntilUp = false;
    }
    if (!m_ignoreUntilUp) {
        setPressed(press == 1);
    }
}

void BlePttButton::dropLink()
{
    m_candidateTimer.stop();
    m_linkTimer.stop();
    m_listeningOn = false;
    m_subscribed = false;
    m_service = nullptr; // children of the link
    m_batteryService = nullptr;
    if (m_link) {
        QLowEnergyController* link = m_link;
        m_link = nullptr;
        link->disconnect(this);
        if (link->state() != QLowEnergyController::UnconnectedState) {
            link->disconnectFromDevice();
        }
        link->deleteLater();
    }
    m_battery = -1;
    setPressed(false);
}

void BlePttButton::onLinkEnded(const QString& why)
{
    if (!m_link) {
        return;
    }
    const bool held = m_pressed;
    const bool was = m_state == State::Connected;
    if (was || m_finding || m_retries < 12) {
        qCInfo(lcMobile).noquote() << "PTT button: link ended:" << why << (held ? "(while held)" : "");
    }
    if (held) {
        emit lostWhilePressed(); // the transmission ends before anything else
    }
    dropLink();
    if (m_finding) {
        nextCandidate();
        return;
    }
    if (found()) {
        setState(State::Waiting);
        if (was) {
            // Asleep or out of reach: at once the first time.
            m_retries = 0;
        }
        retryLater();
    }
}

// A kept button that does not answer: tried again while the app is in
// front, at first soon, then every half a minute.
void BlePttButton::retryLater()
{
    if (!found() || !m_inFront || m_link) {
        return;
    }
#if !defined(Q_OS_MACOS) && !defined(Q_OS_IOS)
    // Windows and Linux connect only to a device they have just heard, and
    // on Android a microphone that had gone did not answer a direct link for
    // a minute (roadmap 567 h, Tim Vite K9RZL's BM008): every second try
    // listens for it.
    if (m_retries % 2 == 1) {
        if (m_retries < 12) {
            qCInfo(lcMobile).noquote() << "PTT button: looking for" << m_name;
        }
        ++m_retries;
        startSearch();
        return;
    }
#endif
    const int seconds = m_retries < 2 ? 1 : m_retries < 6 ? 5 : m_retries < 12 ? 10 : 30;
    ++m_retries;
    m_retryTimer.start(seconds * 1000);
}

#endif // HAVE_BLE_PTT

} // namespace AetherSDR::mobile
