// Roadmap 585 (the user: other languages into English, on the device): the
// live translation's place in the engine. MobileTranslation has the feature;
// here it is told what the radio is at and given the received sound: what the
// speaker gets (RadioModel::rxDemodAudioReady; from the KiwiSDR or the other
// FLEX the slice listens through, when it does), tapped only while a language
// is on and its text is in view. Receive only; the sound and the words are
// neither kept, logged nor sent.
//
// In the build only with the CMake switch OKSASDR_LIVE_TRANSLATION.
#include "FlexReceiver.h"
#include "MobileEngine.h"
#include "MobileTranslation.h"

#include "core/AppSettings.h"
#include "core/KiwiSdrClient.h"
#include "core/PcmFrame.h"
#include "core/Resampler.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QSet>
#include <QStandardPaths>
#include <QtEndian>

#include <algorithm>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

// Where the languages are kept: not in the phone's backup, as they are large
// and can be downloaded again (Android's takes 25 MB of an app in all, Apple
// asks for it). iOS may empty its folder when the storage is short.
QString speechDir()
{
#ifdef Q_OS_ANDROID
    const QJniObject dir = QJniObject(QNativeInterface::QAndroidApplication::context())
                               .callObjectMethod("getNoBackupFilesDir", "()Ljava/io/File;");
    if (dir.isValid()) {
        return dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;").toString() + QStringLiteral("/speech");
    }
#endif
#ifdef Q_OS_IOS
    const auto place = QStandardPaths::CacheLocation;
#else
    const auto place = QStandardPaths::AppDataLocation;
#endif
    return QDir(QStandardPaths::writableLocation(place)).filePath(QStringLiteral("speech"));
}

} // namespace

QObject* MobileEngine::translation() const
{
    return m_translation;
}

void MobileEngine::setupTranslation()
{
    if (m_first) {
        m_translation = new MobileTranslation(m_first->m_translation, this);
    } else {
        m_translation = new MobileTranslation(
            {[](const QString& key) { return AppSettings::instance().value(key).toString(); },
             [](const QString& key, const QString& value) {
                 AppSettings::instance().setValue(key, value);
                 AppSettings::instance().save();
             }},
            speechDir(), this);
    }
    connect(m_translation, &MobileTranslation::log, this,
            [](const QString& what) { qCInfo(lcMobile).noquote() << "live translation:" << what; });
    for (const auto what : {&MobileEngine::connectionStateChanged, &MobileEngine::frequencyChanged, &MobileEngine::modeChanged,
                            &MobileEngine::slicesChanged, &MobileEngine::kiwiChanged, &MobileEngine::transmittingChanged,
                            &MobileEngine::audioRouteChanged, &MobileEngine::displayActiveChanged,
                            &MobileEngine::meterSelectionChanged /* previewTx */}) {
        connect(this, what, this, &MobileEngine::updateTranslation);
    }
    connect(m_translation, &MobileTranslation::wantsAudioChanged, this, [this](bool wants) {
        disconnect(m_translationConn);
        if (!wants) {
            return;
        }
        const auto hear = [this](const PcmFrame& frame) {
            const PcmFormat& f = frame.stream().format;
            if (m_translationTest.isEmpty()) {
                m_translation->feed(frame.samples().constData(), int(frame.frameCount()), f.channels(), f.sampleRateHz);
                return;
            }
            // rxwav: as much of the file as the radio sent.
            const qsizetype n = std::min(frame.frameCount(), m_translationTest.size() - m_translationTestAt);
            m_translation->feed(m_translationTest.constData() + m_translationTestAt, int(n), 1, 24000);
            m_translationTestAt += n;
            if (m_translationTestAt == m_translationTest.size()) {
                m_translationTest.clear();
                qCInfo(lcMobile) << "live translation: the test sound ended";
            }
        };
        // Through another receiver the radio's own sound of the slice is
        // silent, and the slice's mute is the app's.
        const auto hearOther = [this, hear](const PcmFrame& frame) {
            if (m_kiwiSlice && !m_kiwiSlice->audioMute()) {
                hear(frame);
            }
        };
        if (auto* kiwi = qobject_cast<KiwiSdrClient*>(m_translation->receiver())) {
            m_translationConn = connect(kiwi, &KiwiSdrClient::pcmFrameReady, this, hearOther);
        } else if (auto* flex = qobject_cast<FlexReceiver*>(m_translation->receiver())) {
            m_translationConn = connect(flex, &FlexReceiver::pcm, this, hearOther);
        } else {
            m_translationConn = connect(&m_session.radioModel(), &RadioModel::rxDemodAudioReady, this, hear);
        }
    });
    updateTranslation();
}

void MobileEngine::updateTranslation()
{
    static const QSet<QString> kVoice{QStringLiteral("USB"), QStringLiteral("LSB"), QStringLiteral("AM"),  QStringLiteral("SAM"),
                                      QStringLiteral("DSB"), QStringLiteral("FM"),  QStringLiteral("NFM"), QStringLiteral("DFM")};
    MobileTranslation::Scene s;
    s.connected = m_connected && m_slice;
    s.transmitting = transmitting() || m_previewTx;
    s.here = !audioOnRadio();
    s.front = m_displayActive;
    if (m_slice) {
        s.slice = m_slice->sliceId();
        s.mode = m_slice->mode();
        s.voice = kVoice.contains(s.mode) && !radeActive();
        s.mhz = m_slice->frequency();
        s.receiver = m_kiwiSlice == m_slice ? m_kiwiTrial.data() : nullptr;
    }
    m_translation->setScene(s);
}

bool MobileEngine::translationTest(const QString& wavFile)
{
    QFile file(wavFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray d = file.readAll();
    const auto u16 = [&d](qsizetype at) { return qFromLittleEndian<quint16>(d.constData() + at); };
    const auto u32 = [&d](qsizetype at) { return qFromLittleEndian<quint32>(d.constData() + at); };
    int channels = 0;
    int rate = 0;
    int bits = 0;
    std::vector<float> mono;
    for (qsizetype at = 12; at + 8 <= d.size();) {
        const QByteArray id = d.mid(at, 4);
        const qsizetype size = u32(at + 4);
        if (id == "fmt " && at + 24 <= d.size()) {
            channels = u16(at + 10);
            rate = int(u32(at + 12));
            bits = u16(at + 22);
        } else if (id == "data" && channels > 0 && bits == 16) {
            const qsizetype frames = std::min(size, d.size() - at - 8) / (2 * channels);
            for (qsizetype f = 0; f < frames; ++f) {
                mono.push_back(float(qint16(u16(at + 8 + f * channels * 2))) / 32768.0f);
            }
        }
        at += 8 + size + (size & 1);
    }
    if (mono.empty() || rate <= 0) {
        return false;
    }
    Resampler to24(double(rate), 24000.0, 4096);
    m_translationTest.clear();
    m_translationTestAt = 0;
    for (size_t at = 0; at < mono.size(); at += 4096) {
        const QByteArray out = to24.process(mono.data() + at, int(std::min<size_t>(4096, mono.size() - at)));
        const auto* f = reinterpret_cast<const float*>(out.constData());
        m_translationTest.append(QList<float>(f, f + out.size() / qsizetype(sizeof(float))));
    }
    return !m_translationTest.isEmpty();
}

} // namespace AetherSDR::mobile
