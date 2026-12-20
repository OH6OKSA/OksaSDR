// Roadmap 450 (Joe Word, the OksaSDR Users group 2026-12-19; the user's B,
// 2026-12-20): the eSSB recorder. The eSSB tab's chain (gate, EQ, comp,
// de-ess, tube, EVO, reverb) works on this device; what it sends to the
// radio can be recorded without transmitting and heard back here, four
// recordings side by side for comparing microphones and settings:
//  - Rec records the chain's output (the stream on its way to the radio)
//    and the microphone before the chain into the target slot, up to 30 s;
//    the settings in use are kept with it (Use these settings);
//  - a slot plays on this device, receive silent meanwhile; another slot
//    switches at the same point;
//  - As recorded plays the output as it was; Current settings plays the
//    same speech through the chain as it is set now (AudioEngine's replay
//    in the microphone's place, never to the radio).

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kEssbSlots = 4;
constexpr int kEssbMaxMs = 30000;
constexpr int kEssbOutRate = 24000;
QString essbDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/essb");
}
QChar essbLetter(int slot) { return QChar(u'A' + slot); }
QString essbRawPath(int slot) { return essbDir() + QStringLiteral("/%1.mic.f32").arg(essbLetter(slot)); }
QString essbOutPath(int slot) { return essbDir() + QStringLiteral("/%1.out.f32").arg(essbLetter(slot)); }
QString essbMetaKey(int slot) { return QStringLiteral("MobileEssbSlot%1").arg(essbLetter(slot)); }
const QString kEssbCurrentKey = QStringLiteral("MobileEssbPlayCurrent");

QJsonObject essbMeta(int slot)
{
    const QByteArray json = AppSettings::instance().value(essbMetaKey(slot), QString()).toString().toUtf8();
    return json.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(json).object();
}
bool essbHas(int slot) { return essbMeta(slot).value(QStringLiteral("ms")).toInt() > 0; }
double essbSeconds(int slot) { return essbMeta(slot).value(QStringLiteral("ms")).toInt() / 1000.0; }
QByteArray essbRead(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
} // namespace

QVariantList MobileEngine::essbSlots() const
{
    QVariantList out;
    for (int i = 0; i < kEssbSlots; ++i) {
        const QJsonObject meta = essbMeta(i);
        const int ms = meta.value(QStringLiteral("ms")).toInt();
        out.append(QVariantMap{{QStringLiteral("index"), i},
                               {QStringLiteral("letter"), QString(essbLetter(i))},
                               {QStringLiteral("name"), meta.value(QStringLiteral("name")).toString()},
                               {QStringLiteral("seconds"), ms > 0 ? std::max(1, int(std::lround(ms / 1000.0))) : 0},
                               {QStringLiteral("has"), ms > 0}});
    }
    return out;
}

int MobileEngine::essbTarget() const
{
    if (m_essbTargetSlot >= 0) {
        return m_essbTargetSlot;
    }
    for (int i = 0; i < kEssbSlots; ++i) {
        if (!essbHas(i)) {
            return i;
        }
    }
    return kEssbSlots - 1;
}

bool MobileEngine::essbPlayCurrent() const
{
    return AppSettings::instance().value(kEssbCurrentKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setEssbPlayCurrent(bool on)
{
    if (on == essbPlayCurrent()) {
        return;
    }
    AppSettings::instance().setValue(kEssbCurrentKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    // Playing: on in the other way from the same point.
    if (m_essbPlayingSlot >= 0) {
        essbStartPlay(m_essbPlayingSlot, essbPlayPosition());
    }
    emit essbRecorderChanged();
}

// Why the recorder cannot run now, or empty. MICROPHONE: what needs this
// device's microphone through the chain (Rec, Current settings).
QString MobileEngine::essbRefusal(bool microphone) const
{
    if (m_pttHeld || radioTransmitting()) {
        return tr("Transmitting: the recordings wait until it ends.");
    }
    if (!microphone) {
        return {};
    }
    if (!m_connected || m_session.radioModel().transmitModel().micSelection() != QLatin1String("PC")) {
        return tr("The eSSB chain works on this device's microphone: choose it as the radio's microphone (TX › Mic) first.");
    }
    if (m_session.radioModel().transmitModel().voxEnable()) {
        return tr("VOX is on: speech would key the radio. Turn VOX off to record or play through the chain.");
    }
    if (radeActive()) {
        return tr("RADE sends its own audio, not the eSSB chain's: turn RADE off first.");
    }
    if (m_audio && m_audio->isDaxTxMode()) {
        return tr("DAX feeds the transmit audio now, not this device's microphone.");
    }
    if (m_voiceState != QLatin1String("idle") || m_dvkRecordingMic) {
        return tr("The voice keyer is busy: stop it first.");
    }
    return {};
}

void MobileEngine::essbRecord()
{
    if (m_essbRecordingNow) {
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopEssbRecording, Qt::QueuedConnection);
        return;
    }
    if (const QString why = essbRefusal(true); !why.isEmpty()) {
        setLastError(why);
        return;
    }
    essbStopPlay(QStringLiteral("Rec"));
    holdMicCheck(&m_essbHolder, true);
    m_essbTargetSlot = essbTarget();
    m_essbRecordChain = txChain();
    m_essbRecordingNow = true;
    QMetaObject::invokeMethod(m_audio, [audio = m_audio] { audio->startEssbRecording(kEssbMaxMs); },
                              Qt::QueuedConnection);
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: recording into %1").arg(essbLetter(m_essbTargetSlot));
    emit essbRecorderChanged();
}

void MobileEngine::onEssbRecorded(const QByteArray& raw, int rate, const QByteArray& processed)
{
    if (!m_essbRecordingNow) {
        return;
    }
    m_essbRecordingNow = false;
    if (m_essbPlayingSlot < 0) {
        holdMicCheck(&m_essbHolder, false);
    }
    const int slot = std::clamp(essbTarget(), 0, kEssbSlots - 1);
    const qsizetype rawFrames = raw.size() / qsizetype(sizeof(float));
    const int ms = rate > 0 ? int(rawFrames * 1000 / rate) : 0;
    const qsizetype outFrames = processed.size() / qsizetype(sizeof(float));
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: %1 recorded, %2 ms (mic %3 frames at %4 Hz, chain %5 frames at 24 kHz)")
                                      .arg(essbLetter(slot)).arg(ms).arg(rawFrames).arg(rate).arg(outFrames);
    if (ms < 300 || outFrames < kEssbOutRate / 10) {
        setLastError(tr("Nothing was recorded: is this device's microphone on?"));
        emit essbRecorderChanged();
        return;
    }
    QDir().mkpath(essbDir());
    QFile rawFile(essbRawPath(slot));
    QFile outFile(essbOutPath(slot));
    if (!rawFile.open(QIODevice::WriteOnly) || rawFile.write(raw) != raw.size()
        || !outFile.open(QIODevice::WriteOnly) || outFile.write(processed) != processed.size()) {
        setLastError(tr("The recording could not be saved on this device."));
        emit essbRecorderChanged();
        return;
    }
    QJsonObject meta = essbMeta(slot);
    meta.insert(QStringLiteral("ms"), ms);
    meta.insert(QStringLiteral("rate"), rate);
    meta.insert(QStringLiteral("chain"), QJsonObject::fromVariantMap(m_essbRecordChain));
    AppSettings::instance().setValue(essbMetaKey(slot), QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    // The next Rec into the next empty slot (or this one again).
    m_essbTargetSlot = -1;
    for (int i = 1; i <= kEssbSlots; ++i) {
        const int next = (slot + i) % kEssbSlots;
        if (!essbHas(next)) {
            m_essbTargetSlot = next;
            break;
        }
    }
    if (m_essbTargetSlot < 0) {
        m_essbTargetSlot = slot;
    }
    emit essbRecorderChanged();
}

void MobileEngine::essbTap(int slot)
{
    if (slot < 0 || slot >= kEssbSlots || m_essbRecordingNow) {
        return;
    }
    if (!essbHas(slot)) {
        m_essbTargetSlot = slot;
        emit essbRecorderChanged();
        return;
    }
    if (slot == m_essbPlayingSlot) {
        essbStopPlay(QStringLiteral("tapped"));
        return;
    }
    // From the same point as the one playing (A-B comparison), else from
    // the start.
    essbStartPlay(slot, m_essbPlayingSlot >= 0 ? essbPlayPosition() : 0.0);
}

double MobileEngine::essbPlayPosition() const
{
    return m_essbPlayingSlot < 0 ? 0.0 : m_essbPlayOffset + m_essbPlayClock.elapsed() / 1000.0;
}

void MobileEngine::essbStartPlay(int slot, double offsetSeconds)
{
    const bool current = essbPlayCurrent();
    if (const QString why = essbRefusal(current); !why.isEmpty()) {
        setLastError(why);
        essbStopPlay(QStringLiteral("refused"));
        return;
    }
    const double length = essbSeconds(slot);
    double offset = offsetSeconds < length - 0.2 ? std::max(0.0, offsetSeconds) : 0.0;
    if (current) {
        const QByteArray raw = essbRead(essbRawPath(slot));
        const int rate = essbMeta(slot).value(QStringLiteral("rate")).toInt();
        if (raw.isEmpty() || rate <= 0) {
            setLastError(tr("Recording %1 could not be read.").arg(essbLetter(slot)));
            return;
        }
        if (m_essbPlayingSlot >= 0 && !m_essbPlayingCurrent) {
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopLocalPlayback, Qt::QueuedConnection);
        }
        holdMicCheck(&m_essbHolder, true);
        QMetaObject::invokeMethod(m_audio, [audio = m_audio, raw, rate, offset] { audio->startEssbReplay(raw, rate, offset); },
                                  Qt::QueuedConnection);
    } else {
        const QByteArray mono = essbRead(essbOutPath(slot));
        const qsizetype frames = mono.size() / qsizetype(sizeof(float));
        if (frames < 2) {
            setLastError(tr("Recording %1 could not be read.").arg(essbLetter(slot)));
            return;
        }
        // A Current settings replay running gives way.
        if (m_essbPlayingSlot >= 0 && m_essbPlayingCurrent) {
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopEssbReplay, Qt::QueuedConnection);
        }
        holdMicCheck(&m_essbHolder, false);
        QByteArray stereo(frames * 2 * qsizetype(sizeof(float)), Qt::Uninitialized);
        const auto* in = reinterpret_cast<const float*>(mono.constData());
        auto* out = reinterpret_cast<float*>(stereo.data());
        for (qsizetype i = 0; i < frames; ++i) {
            out[2 * i] = out[2 * i + 1] = in[i];
        }
        const qint64 start = qint64(offset * kEssbOutRate) * 2 * qint64(sizeof(float));
        QMetaObject::invokeMethod(m_audio, [audio = m_audio, stereo, start] { audio->startLocalPlayback(stereo, start); },
                                  Qt::QueuedConnection);
    }
    m_audio->setLocalPlaybackSolo(true);
    m_essbPlayingSlot = slot;
    m_essbPlayingCurrent = current;
    m_essbPlayOffset = offset;
    m_essbPlayClock.start();
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: playing %1 %2 from %3 s")
                                      .arg(essbLetter(slot))
                                      .arg(current ? QStringLiteral("through the current settings") : QStringLiteral("as recorded"))
                                      .arg(offset, 0, 'f', 1);
    emit essbRecorderChanged();
}

void MobileEngine::onEssbLocalPlaybackFinished()
{
    // The recording as recorded played to its end (not one replaced just now).
    if (m_essbPlayingSlot < 0 || m_essbPlayingCurrent || m_essbPlayClock.elapsed() < 300) {
        return;
    }
    essbStopPlay(QStringLiteral("ended"));
}

void MobileEngine::onEssbReplayFinished(bool ended)
{
    // A replay's own end; a stop that came from a switch just made is not
    // this playback's.
    if (m_essbPlayingSlot < 0 || !m_essbPlayingCurrent || m_essbPlayClock.elapsed() < 300) {
        return;
    }
    essbStopPlay(ended ? QStringLiteral("ended") : QStringLiteral("stopped"));
}

void MobileEngine::essbStopPlay(const QString& why)
{
    if (m_essbPlayingSlot < 0) {
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: %1 stopped (%2)").arg(essbLetter(m_essbPlayingSlot)).arg(why);
    QMetaObject::invokeMethod(m_audio, m_essbPlayingCurrent ? &AudioEngine::stopEssbReplay : &AudioEngine::stopLocalPlayback,
                              Qt::QueuedConnection);
    m_essbPlayingSlot = -1;
    m_essbPlayingCurrent = false;
    if (!m_essbRecordingNow) {
        holdMicCheck(&m_essbHolder, false);
    }
    // Receive back once the stop has reached the audio thread.
    QTimer::singleShot(100, this, [this] {
        if (m_essbPlayingSlot < 0) {
            m_audio->setLocalPlaybackSolo(false);
        }
    });
    emit essbRecorderChanged();
}

void MobileEngine::essbStopAll(const QString& why)
{
    if (m_essbRecordingNow) {
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopEssbRecording, Qt::QueuedConnection);
    }
    essbStopPlay(why);
}

void MobileEngine::essbRename(int slot, const QString& name)
{
    if (slot < 0 || slot >= kEssbSlots) {
        return;
    }
    QJsonObject meta = essbMeta(slot);
    meta.insert(QStringLiteral("name"), name.trimmed().left(24));
    AppSettings::instance().setValue(essbMetaKey(slot), QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit essbRecorderChanged();
}

void MobileEngine::essbUseSettings(int slot)
{
    if (slot < 0 || slot >= kEssbSlots) {
        return;
    }
    const QVariantMap chain = essbMeta(slot).value(QStringLiteral("chain")).toObject().toVariantMap();
    if (chain.isEmpty()) {
        return;
    }
    // The order last, as its own key; every stage's settings first.
    for (auto it = chain.cbegin(); it != chain.cend(); ++it) {
        if (it.key() != QLatin1String("order")) {
            setTxChain(it.key(), it.value());
        }
    }
    if (chain.contains(QStringLiteral("order"))) {
        setTxChain(QStringLiteral("order"), chain.value(QStringLiteral("order")));
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: the settings of %1 in use").arg(essbLetter(slot));
}

void MobileEngine::essbClear(int slot)
{
    if (slot < 0 || slot >= kEssbSlots) {
        return;
    }
    if (slot == m_essbPlayingSlot) {
        essbStopPlay(QStringLiteral("cleared"));
    }
    QFile::remove(essbRawPath(slot));
    QFile::remove(essbOutPath(slot));
    AppSettings::instance().remove(essbMetaKey(slot));
    AppSettings::instance().save();
    // The next Rec goes here.
    if (!m_essbRecordingNow) {
        m_essbTargetSlot = slot;
    }
    emit essbRecorderChanged();
}

} // namespace AetherSDR::mobile
