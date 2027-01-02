// Two radios at once (roadmap 413 a; Ian Gilchrist VK1HF: "I just tried two
// slices ... do you reckon it could handle a slice on radio A and a second
// slice or panadapter even on radio B"). Each radio has an engine and a page
// of its own (TwoRadios makes the second one's); this file is what the two
// engines are to each other:
//
//  - One of them has TX. PTT keys that radio from either page, as it keys
//    another slice of one radio; every other transmission is refused on the
//    radio without TX (txLockRefuses). The microphone goes with TX.
//  - What belongs to the app stays with the first radio's engine: the log and
//    its logbooks, the SmartLink sign-in, the DX cluster and the feeds, the
//    alerts, the controllers and keys, the amplifiers on the network.
//  - The settings are one store. The page that comes into view reads them
//    again (refreshAll), as the other page may have changed them.

#include "MobileEngine.h"

#include "MobileWorkspace.h"
#include "ScreenAwake.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/SpotModel.h"

#include <QLoggingCategory>
#include <QMetaMethod>
#include <QSet>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kSmartLinkPrefix = QStringLiteral("smartlink:");   // as MobileEngineFlexRx.cpp
}

void MobileEngine::setPeer(MobileEngine* peer)
{
    if (peer == m_peer) {
        return;
    }
    for (const QMetaObject::Connection& c : std::as_const(m_peerConns)) {
        disconnect(c);
    }
    m_peerConns.clear();
    MobileEngine* const old = m_peer;
    if (!m_txHere) {
        duckReceive(false, "one radio again");
    }
    m_peer = peer;
    if (old && old->m_peer == this) {
        old->setPeer(nullptr);
    }
    // The first radio starts with TX; alone, a radio has it.
    m_txHere = !peer || !m_first;
    if (peer) {
        // While the other radio transmits this one is silent, as the receivers
        // of 413 (d) are: its sound would go back out through the microphone.
        m_peerConns << connect(peer, &MobileEngine::transmittingChanged, this, [this] {
            if (m_peer && !m_txHere) {
                duckReceive(m_peer->transmitting(), "the other radio transmits");
            }
        });
        if (peer->m_peer != this) {
            peer->setPeer(this);
        }
    }
    emit otherChanged();
    emit radioTitleChanged();
    emit txRadioChanged();
    emit slicesChanged();
    emit txLockChanged();
}

QObject* MobileEngine::other() const
{
    return m_peer;
}

QObject* MobileEngine::txRadio() const
{
    return m_txHere || !m_peer ? const_cast<MobileEngine*>(this) : m_peer.data();
}

QString MobileEngine::radioLabel() const
{
    // The second one by the name it was chosen by.
    return !m_secondName.isEmpty() ? m_secondName : m_radioName.isEmpty() ? m_session.radioModel().model() : m_radioName;
}

QString MobileEngine::radioModelText() const
{
    return m_session.radioModel().model();
}

QVariantList MobileEngine::secondCandidates() const
{
    return m_first ? QVariantList{} : otherRadios({});
}

void MobileEngine::openSecondRadio(const QString& name, const QString& address)
{
    if (m_first || m_peer || address.isEmpty()) {
        return;
    }
    qCInfo(lcMobile) << "two radios: a second one asked for" << (address.startsWith(kSmartLinkPrefix) ? "over SmartLink" : "by address");
    emit secondRadioWanted(name, address);
}

void MobileEngine::closeSecondRadio()
{
    if (MobileEngine* first = m_first ? m_first : this) {
        emit first->secondRadioEndWanted();
    }
}

void MobileEngine::connectAsSecond(const QString& name, const QString& address)
{
    if (!m_first) {
        return;
    }
    m_secondName = name;
    emit radioTitleChanged();
    // The model comes with the radio's own information.
    connect(&m_session.radioModel(), &RadioModel::infoChanged, this, &MobileEngine::radioTitleChanged);
    if (address.startsWith(kSmartLinkPrefix)) {
        const QString serial = address.mid(kSmartLinkPrefix.size());
        for (qsizetype i = 0; i < m_wanRadios.size(); ++i) {
            if (m_wanRadios.at(i).serial == serial) {
                connectSmartLinkRadio(int(i));
                return;
            }
        }
        setLastError(tr("%1 does not answer over SmartLink now: is the radio on, and are you signed in to SmartLink?").arg(name));
        return;
    }
    connectToAddress(address);
}

void MobileEngine::showRadio(int sliceId)
{
    if (sliceId >= 0) {
        chooseSlice(sliceId);
    }
    emit pageWanted();
}

void MobileEngine::placeDisplay(QQuickItem* slot)
{
    emit displayWanted(slot);
}

// The radio's page and its display are out of sight (a phone shows one of the
// two): the spectrum and the waterfall as slow as with the app away. The sound
// goes on.
void MobileEngine::setOutOfView(bool on)
{
    if (on == m_outOfView) {
        return;
    }
    m_outOfView = on;
    updateAwayRates();
    updateBandMuf();
    updateSpaceWeather();
}

void MobileEngine::takeTx(const char* why)
{
    if (m_txHere || !m_peer) {
        return;
    }
    qCInfo(lcMobile) << "two radios: TX to the" << (m_first ? "second" : "first") << "radio," << why;
    // Whatever the other one sends ends first, and its voice control, which
    // would key it on speech.
    m_peer->haltAutoTransmit(QStringLiteral("TX went to the other radio"));
    m_peer->stopTransmit(QStringLiteral("TX went to the other radio"));
    m_peer->standbyTransmit();
    m_peer->m_txHere = false;
    m_txHere = true;
    duckReceive(false, "TX is on this radio");
    for (MobileEngine* e : {m_peer.data(), this}) {
        e->updateMicCheck();
        emit e->slicesChanged();
        emit e->txLockChanged();
        emit e->txRadioChanged();   // whose radio transmits shows on both pages
    }
}

QString MobileEngine::txElsewhere() const
{
    return m_txHere || !m_peer ? QString()
                               : tr("TX is on %1. To transmit with this radio, hold its slice button and choose Make TX slice.").arg(m_peer->radioLabel());
}

void MobileEngine::shareLogOf(MobileEngine* first)
{
    m_redactIdentity = first->m_redactIdentity;
    m_qsoLog = first->m_qsoLog;
    // A log started anew or opened in the first radio's Setup is this one's too.
    connect(first, &MobileEngine::qsoLogChanged, this, [this, first] {
        m_qsoLog = first->m_qsoLog;
        m_wkDirty = true;
        emit qsoLogChanged();
    });
    // What the pages show of the app's own connections is the first one's.
    connect(first, &MobileEngine::qsoLogBusyChanged, this, &MobileEngine::qsoLogBusyChanged);
    connect(first, &MobileEngine::dxClusterChanged, this, &MobileEngine::dxClusterChanged);
    connect(first, &MobileEngine::dxSpotStatusChanged, this, &MobileEngine::dxSpotStatusChanged);
    connect(first, &MobileEngine::spotFeedsChanged, this, &MobileEngine::spotFeedsChanged);
    connect(first, &MobileEngine::heardMeChanged, this, &MobileEngine::heardMeChanged);
    connect(first, &MobileEngine::parkSpotsChanged, this, &MobileEngine::parkSpotsChanged);
    connect(first, &MobileEngine::onlineLogChanged, this, &MobileEngine::onlineLogChanged);
    connect(first, &MobileEngine::qrzLogChanged, this, &MobileEngine::qrzLogChanged);
    connect(first, &MobileEngine::sharedAdifChanged, this, &MobileEngine::sharedAdifChanged);
    connect(first, &MobileEngine::spotLotwChanged, this, [this] {
        emit spotLotwChanged();
        if (!m_spotsNotifyTimer.isActive()) {
            m_spotsNotifyTimer.start();
        }
    });
    connect(first, &MobileEngine::logger32Changed, this, &MobileEngine::logger32Changed);
    connect(first, &MobileEngine::loggerUdpChanged, this, &MobileEngine::loggerUdpChanged);
}

bool MobileEngine::setupIsFirsts(int section) const
{
    // Amp, MIDI/Keys, Logging, Spots, Alert (RadioSetupPage.qml's order).
    static const QSet<int> kApps{7, 9, 10, 12, 14};
    return m_first && kApps.contains(section);
}

void MobileEngine::openSetup(int section)
{
    if (setupIsFirsts(section)) {
        m_first->showRadio();
        emit m_first->setupRequested(section);
        return;
    }
    emit setupRequested(section);
}

// Every property read again: the settings are shared, and each engine tells
// its page only of the changes made through itself.
void MobileEngine::refreshAll()
{
    if (m_workspace) {
        m_workspace->reload();
    }
    loadUiColours();
    m_wkDirty = true;   // a contact edited or removed on the other page
    // What is no setting but how the operator has the app now.
    if (m_peer) {
        setBigButtons(m_peer->m_bigButtons);
    }
    m_refreshing = true;
    QSet<int> done;
    const QMetaObject* mo = metaObject();
    for (int i = mo->propertyOffset(); i < mo->propertyCount(); ++i) {
        const QMetaProperty p = mo->property(i);
        const QMetaMethod notify = p.notifySignal();
        if (!notify.isValid() || notify.parameterCount() != 0 || done.contains(notify.methodIndex())) {
            continue;
        }
        done.insert(notify.methodIndex());
        // Not those the engine itself acts on.
        if (const QByteArray n = notify.name(); n == "connectionStateChanged" || n == "callsignChanged" || n == "otherChanged"
                                                || n == "txRadioChanged" || n == "displayActiveChanged"
                                                // An old notice would come up again.
                                                || n == "lastErrorChanged") {
            continue;
        }
        notify.invoke(this, Qt::DirectConnection);
    }
    m_refreshing = false;
}

} // namespace AetherSDR::mobile
