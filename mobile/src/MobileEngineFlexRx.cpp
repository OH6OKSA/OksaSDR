// Another FlexRadio of the operator's own as a slice's receive antenna
// (roadmap 413 d; Ian Gilchrist VK1HF: his 500 W station hears worse than the
// other one, so transmit on one and listen on the other). It stands in the RX
// antenna list as FLEX:<name>, beside KIWI:<name>, and takes the Kiwi's place
// in the engine: the slice's own audio is muted, its volume, mute and pan
// steer the other radio, which is silent while this one transmits. The sound,
// the S meter, the spectrum and the waterfall come from there. FlexReceiver
// cannot transmit.

#include "MobileEngine.h"

#include "FlexReceiver.h"
#include "FramePacer.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "models/PanadapterModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>

#include <algorithm>
#include <utility>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kFlexReceiversKey = QStringLiteral("MobileFlexReceivers");
const QString kSmartLinkPrefix = QStringLiteral("smartlink:");   // and the radio's serial
}

QVariantList MobileEngine::flexReceivers() const
{
    const QByteArray kept = AppSettings::instance().value(kFlexReceiversKey).toString().toUtf8();
    return QJsonDocument::fromJson(kept).array().toVariantList();
}

QVariantList MobileEngine::flexCandidates() const
{
    return otherRadios(flexReceivers());
}

// The operator's radios but the one in use here and the TAKEN ones.
QVariantList MobileEngine::otherRadios(const QVariantList& taken) const
{
    QStringList known{m_session.radioModel().radioAddress().toString()};
    if (!m_savedRadioAddress.isEmpty()) {
        known << m_savedRadioAddress;
    }
    QStringList names;
    for (const QVariant& v : taken) {
        known << v.toMap().value(QStringLiteral("address")).toString();
        names << v.toMap().value(QStringLiteral("name")).toString();
    }
    QVariantList out;
    const auto offer = [&](QString name, const QString& address) {
        if (address.isEmpty() || known.contains(address, Qt::CaseInsensitive)) {
            return;
        }
        name = name.simplified();
        if (name.isEmpty()) {
            name = address;
        }
        // Two radios may have one name.
        for (int n = 2; names.contains(name, Qt::CaseInsensitive); ++n) {
            name = QStringLiteral("%1 %2").arg(name.section(QLatin1Char(' '), 0, 0)).arg(n);
        }
        known << address;
        names << name;
        out << QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("address"), address}};
    };
    for (const QVariant& v : savedRadios()) {
        const QVariantMap m = v.toMap();
        const QString given = m.value(QStringLiteral("name")).toString();
        offer(given.isEmpty() ? m.value(QStringLiteral("radio")).toString().section(QStringLiteral(" — "), 0, 0) : given,
              m.value(QStringLiteral("address")).toString());
    }
    for (int row = 0; row < m_radios.rowCount(); ++row) {
        const QModelIndex i = m_radios.index(row);
        if (m_radios.data(i, RadioListModel::FamilyRole).toString() == QLatin1String("flex")) {
            const QString nickname = m_radios.data(i, RadioListModel::NicknameRole).toString();
            offer(nickname.isEmpty() ? m_radios.data(i, RadioListModel::ModelRole).toString() : nickname,
                  m_radios.data(i, RadioListModel::AddressRole).toString());
        }
    }
    // Over SmartLink those of the account signed in, but not one that is in
    // the list by its address already (the serial is not known for those).
    for (const WanRadioInfo& radio : m_wanRadios) {
        if (radio.serial != m_session.radioModel().chassisSerial()) {
            offer(radio.nickname.isEmpty() ? radio.model : radio.nickname, kSmartLinkPrefix + radio.serial);
        }
    }
    return out;
}

// Of the radios in My radios, by its address and the name shown there.
bool MobileEngine::addFlexReceiver(const QString& name, const QString& address)
{
    const QString n = name.simplified();
    const QString a = address.trimmed();
    if (n.isEmpty() || a.isEmpty()) {
        return false;
    }
    QVariantList list = flexReceivers();
    for (const QVariant& v : std::as_const(list)) {
        if (v.toMap().value(QStringLiteral("name")).toString().compare(n, Qt::CaseInsensitive) == 0) {
            setLastError(tr("A radio named %1 is already in the list.").arg(n));
            return false;
        }
    }
    list << QVariantMap{{QStringLiteral("name"), n}, {QStringLiteral("address"), a}};
    keepFlexReceivers(list);
    return true;
}

void MobileEngine::removeFlexReceiver(int index)
{
    QVariantList list = flexReceivers();
    if (index < 0 || index >= list.size()) {
        return;
    }
    if (m_kiwiFlex && list.at(index).toMap().value(QStringLiteral("name")).toString() == m_kiwiActive) {
        stopKiwi();
    }
    list.removeAt(index);
    keepFlexReceivers(list);
}

void MobileEngine::keepFlexReceivers(const QVariantList& list)
{
    AppSettings& settings = AppSettings::instance();
    settings.setValue(kFlexReceiversKey,
                      QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact)));
    settings.save();
    qCInfo(lcMobile) << "flex receiver:" << list.size() << "radios in the list";
    emit kiwiChanged();
    emit antennaChanged();
}

void MobileEngine::keepRxForReconnect()
{
    if (m_kiwiActive.isEmpty() || m_kiwiStopping) {
        return;
    }
    m_rxAgain = (m_kiwiFlex ? QStringLiteral("FLEX:") : QStringLiteral("KIWI:")) + m_kiwiActive;
    m_rxAgainLetter = m_servedLetter;
    m_rxAgainAge.start();
}

void MobileEngine::takeRxAgain(int tries)
{
    constexpr qint64 kKeepMs = 10 * 60 * 1000;
    if (m_rxAgain.isEmpty() || !m_connected) {
        return;
    }
    if (!m_rxAgainAge.isValid() || m_rxAgainAge.elapsed() > kKeepMs || !m_kiwiActive.isEmpty()) {
        m_rxAgain.clear();
        return;
    }
    // The slice may still be on its way, and SmartLink signs in by itself
    // after a change of network.
    const QVariantList mine = flexReceivers();
    const bool remote = std::any_of(mine.cbegin(), mine.cend(), [this](const QVariant& v) {
        const QVariantMap m = v.toMap();
        return QStringLiteral("FLEX:") + m.value(QStringLiteral("name")).toString() == m_rxAgain
            && m.value(QStringLiteral("address")).toString().startsWith(kSmartLinkPrefix);
    });
    if ((!m_slice || (remote && !m_smartLink.isConnected())) && tries > 0) {
        QTimer::singleShot(2000, this, [this, tries] { takeRxAgain(tries - 1); });
        return;
    }
    const QString again = std::exchange(m_rxAgain, QString());
    if (m_slice && m_slice->letter() == m_rxAgainLetter) {
        qCInfo(lcMobile) << "receive antenna: after the reconnect again through the same receiver";
        setRxAntenna(again);
    }
}

void MobileEngine::startFlexReceiver(const QString& name)
{
    QString address;
    for (const QVariant& v : flexReceivers()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString() == name) {
            address = m.value(QStringLiteral("address")).toString();
        }
    }
    if (address.isEmpty() || !m_slice) {
        return;
    }
    if (!m_kiwiActive.isEmpty()) {
        stopKiwi();
    }
    SliceModel* slice = m_slice;
    m_kiwiFlex = true;
    m_kiwiSlice = slice;
    m_kiwiSliceId = slice->sliceId();
    m_kiwiActive = name;
    m_kiwiSource = QStringLiteral("flex:") + name;
    m_kiwiTrialFrames = 0;
    m_kiwiWfMs = 0;
    m_kiwiTxMuted = false;
    qCInfo(lcMobile) << "flex receiver: slice" << slice->sliceId() << "listens through another radio";
    slice->setExternalReceiveAudioReplacementMute(true);

    auto* flex = new FlexReceiver(this);
    m_kiwiTrial = flex;
    m_kiwiConns << connect(flex, &FlexReceiver::stateChanged, this,
                           [this, flex, name](FlexReceiver::State state, const QString& detail) {
        if (m_kiwiStopping || m_kiwiTrial != flex) {
            return;
        }
        if (state == FlexReceiver::State::Receiving) {
            pushKiwiAudio();
            setKiwiStatus(tr("connected"));
        } else if (state == FlexReceiver::State::Failed) {
            // Said in words, and the slice back on its own antenna. Not from
            // inside the receiver's own signal.
            setLastError(QStringLiteral("%1: %2").arg(name, detail));
            QTimer::singleShot(0, this, [this, flex] {
                if (m_kiwiTrial == flex) {
                    stopKiwi();
                    emit antennaChanged();
                }
            });
        } else {
            setKiwiStatus(tr("connecting…"));
        }
    });
    m_kiwiConns << connect(flex, &FlexReceiver::pcm, m_audio,
                           [a = m_audio, src = m_kiwiSource](const PcmFrame& frame) { a->feedKiwiPcmFrame(src, frame); },
                           Qt::QueuedConnection);
    m_kiwiConns << connect(flex, &FlexReceiver::pcm, this, [this](const PcmFrame&) {
        if (++m_kiwiTrialFrames % 5000 == 1) {
            qCInfo(lcMobile) << "flex receiver: audio frames" << m_kiwiTrialFrames;
        }
    });
    m_kiwiConns << connect(flex, &FlexReceiver::meterDbm, this, [this](double dbm) {
        if (m_slice && m_slice->sliceId() == m_kiwiSliceId) {
            m_sMeterDbm = dbm;
            m_sMeterPending = true;
            FramePacer::instance()->requestTick();
        }
    });
    const auto shown = [this] {
        return m_pan && m_kiwiSlice && m_kiwiSlice->panId() == m_pan->panId();
    };
    m_kiwiConns << connect(flex, &FlexReceiver::spectrum, this, [this, shown](const QVector<float>& bins) {
        if (shown()) {
            m_kiwiFftMs = QDateTime::currentMSecsSinceEpoch();
            if (m_displayActive) {
                emit spectrumFrame(bins);
                FramePacer::instance()->flush();
            }
        }
    });
    m_kiwiConns << connect(flex, &FlexReceiver::waterfallRow, this,
                           [this, shown](const QVector<float>& bins, double lowMhz, double highMhz) {
        if (shown()) {
            m_kiwiWfMs = QDateTime::currentMSecsSinceEpoch();
            if (m_displayActive) {
                emit waterfallRow(bins, lowMhz, highMhz);
            }
        }
    });
    m_kiwiConns << connect(this, &MobileEngine::displayActiveChanged, flex, [this, flex] { flex->setAway(!m_displayActive); });
    flex->setAway(!m_displayActive);
    followServedSlice(slice);
    syncKiwiTracking();
    pushKiwiAudio();
    syncKiwiTransmitMute();
    setKiwiStatus(tr("connecting…"));
    emit kiwiChanged();
    emit antennaChanged();

    if (address.startsWith(kSmartLinkPrefix)) {
        const QString serial = address.mid(kSmartLinkPrefix.size());
        const auto radio = std::find_if(m_wanRadios.cbegin(), m_wanRadios.cend(),
                                        [&serial](const WanRadioInfo& r) { return r.serial == serial; });
        if (!m_smartLink.isConnected() || radio == m_wanRadios.cend() || radio->publicIp.isEmpty()
            || radio->publicTlsPort <= 0) {
            setLastError(tr("%1 does not answer over SmartLink now: is the radio on, and are you signed in to SmartLink?").arg(name));
            stopKiwi();
            emit antennaChanged();
            return;
        }
        flex->openRemote(&m_smartLink, *radio);
        return;
    }
    // Compressed as this device's own audio is: Opus over the internet or a
    // private network, else as the setting says.
    const bool opus = m_session.radioModel().audioCompressionParam() != QLatin1String("none")
        || !QHostAddress(address).isPrivateUse();
    if (!QHostAddress(address).isNull()) {
        flex->open(address, opus);
        return;
    }
    QHostInfo::lookupHost(address, flex, [flex, opus](const QHostInfo& info) {
        flex->open(info.addresses().isEmpty() ? QString() : info.addresses().first().toString(), opus);
    });
}

} // namespace AetherSDR::mobile
