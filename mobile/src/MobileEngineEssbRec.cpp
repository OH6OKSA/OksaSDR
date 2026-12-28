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
#include "ShareText.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"
#include "models/SliceModel.h"

#include <QDir>
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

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
                               {QStringLiteral("has"), ms > 0},
                               {QStringLiteral("radio"), meta.value(QStringLiteral("source")).toString() == QLatin1String("radio")}});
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
    // Roadmap 462: the radio's own microphone.
    if (m_essbRadioStage == EssbRadioStage::Keyed || m_essbRadioStage == EssbRadioStage::Recording) {
        essbRadioStop(QStringLiteral("tapped"));
        return;
    }
    if (m_essbRadioStage == EssbRadioStage::Saving) {
        return;
    }
    if (essbRadioSource()) {
        if (const QString why = essbRadioRefusal(); !why.isEmpty()) {
            setLastError(why);
            return;
        }
        essbRadioStart();
        return;
    }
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
    // A recording of the radio's microphone (462) holds no speech for the
    // chain: it always plays as recorded.
    const bool radioSlot = essbMeta(slot).value(QStringLiteral("source")).toString() == QLatin1String("radio");
    const bool current = essbPlayCurrent() && !radioSlot;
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
    // Roadmap 482 (Joe Word N9VX): with Sound from: The radio nothing plays
    // on this device, so a replay opens this device's output for its length
    // (the radio keeps playing the receive audio on its own outputs).
    if (audioOnRadio() && !m_essbOpenedOutput) {
        m_essbOpenedOutput = true;
        qCInfo(lcMobile) << "eSSB recorder: Sound from is the radio: this device's output opened for the replay";
        startAudio();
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

// Roadmap 489 (Joe Word N9VX): recordings kept from A-D under their names
// (the slot's hold menu › Save), as recorded (what the chain sent), in
// essb/saved/<id>.out.f32 (24 kHz mono float), listed in MobileEssbSaved.
namespace {
const QString kEssbSavedKey = QStringLiteral("MobileEssbSaved");
QString essbSavedPath(const QString& id) { return essbDir() + QStringLiteral("/saved/%1.out.f32").arg(id); }
QJsonArray essbSavedList()
{
    return QJsonDocument::fromJson(AppSettings::instance().value(kEssbSavedKey, QString()).toString().toUtf8()).array();
}
void essbSetSavedList(const QJsonArray& list)
{
    AppSettings::instance().setValue(kEssbSavedKey, QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}
} // namespace

QVariantList MobileEngine::essbSaved() const
{
    QVariantList out;
    const QJsonArray list = essbSavedList();
    for (const QJsonValue& v : list) {
        const QJsonObject o = v.toObject();
        const QDateTime t = QDateTime::fromSecsSinceEpoch(qint64(o.value(QStringLiteral("t")).toDouble()));
        out.append(QVariantMap{{QStringLiteral("id"), o.value(QStringLiteral("id")).toString()},
                               {QStringLiteral("name"), o.value(QStringLiteral("name")).toString()},
                               {QStringLiteral("date"), QLocale().toString(t, QStringLiteral("d.M. HH.mm"))},
                               {QStringLiteral("seconds"), std::max(1, int(std::lround(o.value(QStringLiteral("ms")).toInt() / 1000.0)))}});
    }
    return out;
}

void MobileEngine::essbSave(int slot)
{
    if (slot < 0 || slot >= kEssbSlots || !essbHas(slot)) {
        return;
    }
    const QJsonObject meta = essbMeta(slot);
    const QString id = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")) + QString(essbLetter(slot));
    QDir().mkpath(essbDir() + QStringLiteral("/saved"));
    QFile::remove(essbSavedPath(id));
    if (!QFile::copy(essbOutPath(slot), essbSavedPath(id))) {
        setLastError(tr("Recording %1 could not be saved.").arg(essbLetter(slot)));
        return;
    }
    QString name = meta.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) {
        name = tr("Recording %1").arg(essbLetter(slot));
    }
    QJsonArray list = essbSavedList();
    list.prepend(QJsonObject{{QStringLiteral("id"), id},
                             {QStringLiteral("name"), name},
                             {QStringLiteral("ms"), meta.value(QStringLiteral("ms")).toInt()},
                             {QStringLiteral("t"), double(QDateTime::currentSecsSinceEpoch())}});
    essbSetSavedList(list);
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: %1 saved as \"%2\" (%3 saved)").arg(essbLetter(slot)).arg(name).arg(list.size());
    setLastError(tr("Saved: %1").arg(name));
    emit essbRecorderChanged();
}

void MobileEngine::essbPlaySaved(const QString& id)
{
    // A tap on the one playing stops it.
    if (!m_essbSavedPlaying.isEmpty()) {
        const bool same = m_essbSavedPlaying == id;
        m_essbSavedPlaying.clear();
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopLocalPlayback, Qt::QueuedConnection);
        QTimer::singleShot(100, this, [this] {
            if (m_essbSavedPlaying.isEmpty() && m_essbPlayingSlot < 0) {
                m_audio->setLocalPlaybackSolo(false);
            }
        });
        emit essbRecorderChanged();
        if (same) {
            return;
        }
    }
    if (const QString why = essbRefusal(false); !why.isEmpty()) {
        setLastError(why);
        return;
    }
    essbStopPlay(QStringLiteral("a saved one plays"));
    const QByteArray mono = essbRead(essbSavedPath(id));
    const qsizetype frames = mono.size() / qsizetype(sizeof(float));
    if (frames < 2) {
        setLastError(tr("That recording could not be read."));
        return;
    }
    QByteArray stereo(frames * 2 * qsizetype(sizeof(float)), Qt::Uninitialized);
    const auto* in = reinterpret_cast<const float*>(mono.constData());
    auto* out = reinterpret_cast<float*>(stereo.data());
    for (qsizetype i = 0; i < frames; ++i) {
        out[2 * i] = out[2 * i + 1] = in[i];
    }
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, stereo] { audio->startLocalPlayback(stereo, 0); }, Qt::QueuedConnection);
    if (audioOnRadio() && !m_essbOpenedOutput) {
        m_essbOpenedOutput = true;
        startAudio();
    }
    m_audio->setLocalPlaybackSolo(true);
    m_essbSavedPlaying = id;
    m_essbPlayClock.start();
    qCInfo(lcMobile).noquote() << "eSSB recorder: playing saved" << id;
    emit essbRecorderChanged();
}

void MobileEngine::essbShareSaved(const QString& id)
{
    const QByteArray mono = essbRead(essbSavedPath(id));
    const qsizetype frames = mono.size() / qsizetype(sizeof(float));
    QString name;
    for (const QJsonValue& v : essbSavedList()) {
        if (v.toObject().value(QStringLiteral("id")).toString() == id) {
            name = v.toObject().value(QStringLiteral("name")).toString();
        }
    }
    if (frames < 2) {
        setLastError(tr("That recording could not be read."));
        return;
    }
    // 16-bit PCM WAV, 24 kHz mono, in the folder Android shares from.
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    QString base = name;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9 ._+-]")), QStringLiteral("_"));
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-%1.wav").arg(base.trimmed().isEmpty() ? id : base.trimmed()));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        setLastError(tr("The recording could not be prepared for sharing."));
        return;
    }
    const quint32 dataBytes = quint32(frames * 2);
    auto le32 = [&](quint32 v) { const char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; f.write(b, 4); };
    auto le16 = [&](quint16 v) { const char b[2] = {char(v), char(v >> 8)}; f.write(b, 2); };
    f.write("RIFF", 4); le32(36 + dataBytes); f.write("WAVEfmt ", 8); le32(16); le16(1); le16(1);
    le32(kEssbOutRate); le32(kEssbOutRate * 2); le16(2); le16(16); f.write("data", 4); le32(dataBytes);
    const auto* in = reinterpret_cast<const float*>(mono.constData());
    QByteArray pcm(qsizetype(dataBytes), Qt::Uninitialized);
    auto* o = reinterpret_cast<qint16*>(pcm.data());
    for (qsizetype i = 0; i < frames; ++i) {
        const float v = std::isfinite(in[i]) ? std::clamp(in[i], -1.0f, 1.0f) : 0.0f;
        o[i] = qint16(std::lround(v * 32767.0f));
    }
    f.write(pcm);
    f.close();
    qCInfo(lcMobile).noquote() << "eSSB recorder: sharing saved" << id << "as WAV";
    shareOut(tr("OksaSDR recording %1").arg(name), path, QStringLiteral("audio/wav"));
}

void MobileEngine::essbDeleteSaved(const QString& id)
{
    if (m_essbSavedPlaying == id) {
        essbPlaySaved(id);  // stops it
    }
    QJsonArray list = essbSavedList();
    for (qsizetype i = 0; i < list.size(); ++i) {
        if (list.at(i).toObject().value(QStringLiteral("id")).toString() == id) {
            list.removeAt(i);
            break;
        }
    }
    essbSetSavedList(list);
    QFile::remove(essbSavedPath(id));
    qCInfo(lcMobile).noquote() << "eSSB recorder: saved" << id << "deleted";
    emit essbRecorderChanged();
}

void MobileEngine::onEssbLocalPlaybackFinished()
{
    // Roadmap 489: a saved recording played to its end.
    if (!m_essbSavedPlaying.isEmpty() && m_essbPlayClock.elapsed() >= 300) {
        m_essbSavedPlaying.clear();
        QTimer::singleShot(100, this, [this] {
            if (m_essbSavedPlaying.isEmpty() && m_essbPlayingSlot < 0) {
                m_audio->setLocalPlaybackSolo(false);
                if (m_essbOpenedOutput) {
                    m_essbOpenedOutput = false;
                    if (audioOnRadio()) {
                        stopAudio();
                    }
                }
            }
        });
        emit essbRecorderChanged();
        return;
    }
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
            // 482: the output opened for the replay closes with it, unless
            // Sound from was turned to this device meanwhile.
            if (m_essbOpenedOutput) {
                m_essbOpenedOutput = false;
                if (audioOnRadio()) {
                    qCInfo(lcMobile) << "eSSB recorder: the replay's output closed (Sound from is the radio)";
                    stopAudio();
                }
            }
        }
    });
    emit essbRecorderChanged();
}

void MobileEngine::essbStopAll(const QString& why)
{
    essbRadioAbort(why);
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

// Roadmap 462 (Joe N9VX, mail 2026-12-20: his microphone is on the radio,
// and on his FLEX-8400 "When I hit the dot while I am transmitting it
// records my transmission and it responds to EQ changes"). With the radio's
// own microphone, Rec keys the radio at 0 W, starts the radio's quick record
// on the TX slice while the operator speaks, then plays that recording back
// and saves what this device receives of it into the slot. Measured on a
// FLEX-6600 (SmartSDR 4.3.16, 2026-12-21): there the quick record holds the
// receiver, muted while transmitting, so the playback is silent; such a
// take is not saved and the reason is said. The RF power comes back as it
// was; an amplifier in Operate is never keyed.
bool MobileEngine::essbRadioSource() const
{
    if (!m_connected || cwMode() || radeActive()) {
        return false;
    }
    if (m_session.radioModel().transmitModel().micSelection() == QLatin1String("PC")) {
        return false;
    }
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s && s->isTxSlice()) {
            return true;
        }
    }
    return false;
}

QString MobileEngine::essbRadioRefusal() const
{
    if (m_pttHeld || radioTransmitting()) {
        return tr("Transmitting: the recordings wait until it ends.");
    }
    SliceModel* tx = nullptr;
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s && s->isTxSlice()) {
            tx = s;
        }
    }
    if (!tx || !m_caps.canTransmit) {
        return tr("No slice transmits: make one the TX slice first.");
    }
    const QString mode = tx->mode();
    if (mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL") || mode == QLatin1String("CW")
        || mode == QLatin1String("CWL") || mode == QLatin1String("RTTY")) {
        return tr("The TX slice is in %1: Rec records the microphone in a voice mode (USB, LSB, AM, FM).").arg(mode);
    }
    if (ampOperating()) {
        return essbRecZeroW() ? tr("The amplifier is in Operate: set it to Standby first (Rec keys the radio at 0 W).")
                              : tr("The amplifier is in Operate: set it to Standby first (Rec keys the radio at the RF power set).");
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return other;
    }
    if (txLocked()) {
        return tr("Transmit is locked (SB): hold PTT for a second to unlock it.");
    }
    if (m_session.radioModel().transmitModel().voxEnable()) {
        return tr("VOX is on: turn it off to record.");
    }
    if (AppSettings::instance().value(QStringLiteral("PcAudioEnabled"), QStringLiteral("True")).toString()
        != QLatin1String("True")) {
        return tr("The radio's audio does not come to this device now, so its playback cannot be saved here.");
    }
    if (m_voiceState != QLatin1String("idle") || m_txPlaybackOn) {
        return tr("The voice keyer is busy: stop it first.");
    }
    return {};
}

bool MobileEngine::essbRecZeroW() const
{
    return AppSettings::instance().value(QStringLiteral("MobileEssbRecZeroW"), QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setEssbRecZeroW(bool on)
{
    if (on == essbRecZeroW()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileEssbRecZeroW"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "eSSB recorder: Rec with the radio's microphone keys at" << (on ? "0 W" : "the RF power set");
    emit essbRecorderChanged();
}

void MobileEngine::essbRadioStart()
{
    SliceModel* tx = nullptr;
    for (SliceModel* s : m_session.radioModel().slices()) {
        if (s && s->isTxSlice()) {
            tx = s;
        }
    }
    if (!tx) {
        return;
    }
    essbStopPlay(QStringLiteral("Rec"));
    TransmitModel& t = m_session.radioModel().transmitModel();
    m_essbRadioSliceId = tx->sliceId();
    m_essbRadioSlot = essbTarget();
    m_essbRadioStage = EssbRadioStage::Keyed;
    m_essbRecordingNow = true;
    // Roadmap 490: at 0 W (put back after), or at the power set (a dummy
    // load: the user's choice, the power left as it is).
    const bool zeroW = essbRecZeroW();
    if (zeroW) {
        m_essbRadioPower = t.rfPower();
        t.setRfPower(0);
        qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: the radio's microphone into %1: RF power %2 -> 0, keying")
                                          .arg(essbLetter(m_essbRadioSlot)).arg(m_essbRadioPower);
    } else {
        m_essbRadioPower = -1;
        qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: the radio's microphone into %1: keying at %2 W (the user's choice)")
                                          .arg(essbLetter(m_essbRadioSlot)).arg(t.rfPower());
    }
    emit essbRecorderChanged();
    // Keyed only once the radio reports 0 (at most 2 s), then its record
    // starts a moment after the key.
    auto waited = std::make_shared<int>(0);
    auto step = std::make_shared<std::function<void()>>();
    // The step holds itself (it reschedules a copy of itself); every way
    // out empties it so the pair is freed (only copies ever run, so this
    // never destroys the running one).
    *step = [this, waited, step] {
        if (m_essbRadioStage != EssbRadioStage::Keyed) {
            *step = {};
            return;
        }
        TransmitModel& tm = m_session.radioModel().transmitModel();
        if (essbRecZeroW() && !(tm.rfPower() == 0 && tm.rfPowerIsFromRadio())) {
            if (++*waited > 20) {
                *step = {};
                essbRadioAbort(QStringLiteral("RF power not 0"));
                setLastError(tr("The radio did not take RF power 0, so it was not keyed."));
                return;
            }
            QTimer::singleShot(100, this, *step);
            return;
        }
        *step = {};
        setPtt(true, QStringLiteral("eSSB recording of the radio's microphone"));
        if (!m_pttHeld) {
            essbRadioAbort(QStringLiteral("not keyed"));
            return;
        }
        QTimer::singleShot(400, this, [this] {
            SliceModel* s = m_session.radioModel().slice(m_essbRadioSliceId);
            if (m_essbRadioStage != EssbRadioStage::Keyed || !s) {
                return;
            }
            s->setRecordOn(true);
            m_essbRadioStage = EssbRadioStage::Recording;
            m_essbRadioClock.start();
            m_essbRadioTimer.setSingleShot(true);
            disconnect(&m_essbRadioTimer, nullptr, this, nullptr);
            connect(&m_essbRadioTimer, &QTimer::timeout, this, [this] { essbRadioStop(QStringLiteral("30 s")); });
            m_essbRadioTimer.start(kEssbMaxMs);
            qCInfo(lcMobile) << "eSSB recorder: the radio records";
            emit essbRecorderChanged();
        });
    };
    QTimer::singleShot(100, this, *step);
}

void MobileEngine::essbRadioStop(const QString& why)
{
    SliceModel* s = m_session.radioModel().slice(m_essbRadioSliceId);
    if (m_essbRadioStage == EssbRadioStage::Keyed) {
        essbRadioAbort(why);
        return;
    }
    if (m_essbRadioStage != EssbRadioStage::Recording || !s) {
        essbRadioAbort(why);
        return;
    }
    m_essbRadioTimer.stop();
    m_essbRadioRecordMs = m_essbRadioClock.elapsed();
    s->setRecordOn(false);
    m_essbRecordingNow = false;
    m_essbRadioStage = EssbRadioStage::Saving;
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: the radio recorded %1 ms (%2), unkeying").arg(m_essbRadioRecordMs).arg(why);
    emit essbRecorderChanged();
    QTimer::singleShot(200, this, [this] {
        releasePtt(QStringLiteral("eSSB recording of the radio's microphone"));
        QTimer::singleShot(300, this, [this] {
            if (m_essbRadioPower >= 0) {
                m_session.radioModel().transmitModel().setRfPower(m_essbRadioPower);
                qCInfo(lcMobile) << "eSSB recorder: RF power back to" << m_essbRadioPower;
                m_essbRadioPower = -1;
            }
            SliceModel* sl = m_session.radioModel().slice(m_essbRadioSliceId);
            if (m_essbRadioStage != EssbRadioStage::Saving || !sl) {
                essbRadioAbort(QStringLiteral("slice gone"));
                return;
            }
            // The playback is heard through this device's receive audio:
            // this slice audible, the others quiet meanwhile.
            m_essbRadioWasMuted = sl->audioMute();
            if (m_essbRadioWasMuted) {
                sl->setAudioMute(false);
            }
            for (SliceModel* o : m_session.radioModel().slices()) {
                if (o && o != sl && !o->audioMute()) {
                    o->setAudioMute(true);
                    m_essbRadioOthersMuted.append(o->sliceId());
                }
            }
            m_essbRadioAudio.clear();
            m_essbRadioCapture = connect(m_audio, &AudioEngine::receivePresentationPostDspAudioReady, this,
                                         [this](const QString& source, const QString&, const QByteArray& pcm, int rate, int channels) {
                // Only while the radio says it plays: the band before it and
                // after it is not the recording.
                if (!m_essbRadioPlaying || source != QLatin1String("flex") || channels != 2 || rate <= 0) {
                    return;
                }
                m_essbRadioRate = rate;
                const auto* in = reinterpret_cast<const float*>(pcm.constData());
                const qsizetype frames = pcm.size() / qsizetype(2 * sizeof(float));
                const qsizetype at = m_essbRadioAudio.size();
                m_essbRadioAudio.resize(at + frames * qsizetype(sizeof(float)));
                auto* out = reinterpret_cast<float*>(m_essbRadioAudio.data() + at);
                for (qsizetype i = 0; i < frames; ++i) {
                    out[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
                }
            });
            m_essbRadioPlaying = false;
            m_essbRadioPlayEnd = connect(sl, &SliceModel::playOnChanged, this, [this](bool on) {
                if (m_essbRadioStage != EssbRadioStage::Saving) {
                    return;
                }
                if (on) {
                    m_essbRadioPlaying = true;
                    return;
                }
                if (m_essbRadioPlaying) {
                    m_essbRadioPlaying = false;
                    QTimer::singleShot(150, this, [this] { essbRadioSave(QStringLiteral("played")); });
                }
            });
            sl->setPlayOn(true);
            m_essbRadioClock.start();
            disconnect(&m_essbRadioTimer, nullptr, this, nullptr);
            connect(&m_essbRadioTimer, &QTimer::timeout, this, [this] { essbRadioSave(QStringLiteral("time")); });
            m_essbRadioTimer.start(int(m_essbRadioRecordMs) + 3000);
            qCInfo(lcMobile) << "eSSB recorder: the radio plays its recording back";
        });
    });
}

void MobileEngine::essbRadioSave(const QString& why)
{
    if (m_essbRadioStage != EssbRadioStage::Saving) {
        return;
    }
    m_essbRadioTimer.stop();
    disconnect(m_essbRadioCapture);
    disconnect(m_essbRadioPlayEnd);
    SliceModel* sl = m_session.radioModel().slice(m_essbRadioSliceId);
    if (sl && sl->playOn()) {
        sl->setPlayOn(false);
    }
    essbRadioRestoreAudio();
    m_essbRadioStage = EssbRadioStage::None;
    // To 24 kHz mono, as every slot.
    QByteArray mono = m_essbRadioAudio;
    m_essbRadioAudio.clear();
    const int rate = m_essbRadioRate > 0 ? m_essbRadioRate : kEssbOutRate;
    if (rate != kEssbOutRate) {
        const auto* in = reinterpret_cast<const float*>(mono.constData());
        const qsizetype n = mono.size() / qsizetype(sizeof(float));
        const qsizetype m = n * kEssbOutRate / rate;
        QByteArray out(m * qsizetype(sizeof(float)), Qt::Uninitialized);
        auto* o = reinterpret_cast<float*>(out.data());
        for (qsizetype i = 0; i < m; ++i) {
            const double x = double(i) * rate / kEssbOutRate;
            const qsizetype a = std::min<qsizetype>(qsizetype(x), n - 1);
            const qsizetype b = std::min<qsizetype>(a + 1, n - 1);
            const double f = x - double(a);
            o[i] = float(in[a] * (1.0 - f) + in[b] * f);
        }
        mono = out;
    }
    // The first 100 ms as the stream turns over to the playback.
    const qsizetype skip = std::min<qsizetype>(kEssbOutRate / 10, mono.size() / qsizetype(sizeof(float)));
    mono.remove(0, skip * qsizetype(sizeof(float)));
    const qsizetype frames = mono.size() / qsizetype(sizeof(float));
    const auto* s = reinterpret_cast<const float*>(mono.constData());
    double sum = 0.0;
    float peak = 0.0f;
    for (qsizetype i = 0; i < frames; ++i) {
        sum += double(s[i]) * s[i];
        peak = std::max(peak, std::abs(s[i]));
    }
    const double rms = frames > 0 ? std::sqrt(sum / double(frames)) : 0.0;
    // Silent: most 20 ms blocks digital silence (the FLEX-6000's quick record
    // of its muted receiver), whatever a few edge blocks hold.
    const qsizetype blk = kEssbOutRate / 50;
    qsizetype blocks = 0, quiet = 0;
    for (qsizetype b = 0; b + blk <= frames; b += blk) {
        double e = 0.0;
        for (qsizetype i = b; i < b + blk; ++i) {
            e += double(s[i]) * s[i];
        }
        ++blocks;
        if (std::sqrt(e / double(blk)) < 1e-4) {
            ++quiet;
        }
    }
    const int ms = int(frames * 1000 / kEssbOutRate);
    qCInfo(lcMobile).noquote() << QStringLiteral("eSSB recorder: the radio's playback %1 ms, rms %2, peak %3, %4 of %5 blocks silent (%6)")
                                      .arg(ms).arg(rms, 0, 'f', 5).arg(peak, 0, 'f', 5).arg(quiet).arg(blocks).arg(why);
    if (ms < 300 || peak < 1e-4f || (blocks > 0 && quiet * 10 >= blocks * 8)) {
        setLastError(tr("The radio played back silence: its quick record holds its receiver, which is quiet while it transmits (a FLEX-6000 does this), so it cannot record its own microphone. Recordings work with this device's microphone."));
        emit essbRecorderChanged();
        return;
    }
    const int slot = std::clamp(m_essbRadioSlot, 0, kEssbSlots - 1);
    QDir().mkpath(essbDir());
    QFile rawFile(essbRawPath(slot));
    QFile outFile(essbOutPath(slot));
    if (!rawFile.open(QIODevice::WriteOnly) || rawFile.write(mono) != mono.size()
        || !outFile.open(QIODevice::WriteOnly) || outFile.write(mono) != mono.size()) {
        setLastError(tr("The recording could not be saved on this device."));
        emit essbRecorderChanged();
        return;
    }
    QJsonObject meta = essbMeta(slot);
    meta.insert(QStringLiteral("ms"), ms);
    meta.insert(QStringLiteral("rate"), kEssbOutRate);
    meta.insert(QStringLiteral("source"), QStringLiteral("radio"));
    meta.remove(QStringLiteral("chain"));
    AppSettings::instance().setValue(essbMetaKey(slot), QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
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

void MobileEngine::essbRadioRestoreAudio()
{
    SliceModel* sl = m_session.radioModel().slice(m_essbRadioSliceId);
    if (sl && m_essbRadioWasMuted) {
        sl->setAudioMute(true);
    }
    m_essbRadioWasMuted = false;
    for (int id : std::as_const(m_essbRadioOthersMuted)) {
        if (SliceModel* o = m_session.radioModel().slice(id)) {
            o->setAudioMute(false);
        }
    }
    m_essbRadioOthersMuted.clear();
}

void MobileEngine::essbRadioAbort(const QString& why)
{
    if (m_essbRadioStage == EssbRadioStage::None) {
        return;
    }
    qCInfo(lcMobile).noquote() << "eSSB recorder: the radio's recording ends:" << why;
    m_essbRadioTimer.stop();
    disconnect(m_essbRadioCapture);
    disconnect(m_essbRadioPlayEnd);
    SliceModel* s = m_session.radioModel().slice(m_essbRadioSliceId);
    if (s && s->recordOn()) {
        s->setRecordOn(false);
    }
    if (s && s->playOn()) {
        s->setPlayOn(false);
    }
    if (m_pttHeld && m_essbRadioStage != EssbRadioStage::Saving) {
        releasePtt(QStringLiteral("eSSB recording ended"));
    }
    if (m_essbRadioPower >= 0 && m_connected) {
        m_session.radioModel().transmitModel().setRfPower(m_essbRadioPower);
    }
    m_essbRadioPower = -1;
    essbRadioRestoreAudio();
    m_essbRadioAudio.clear();
    m_essbRadioStage = EssbRadioStage::None;
    m_essbRecordingNow = false;
    emit essbRecorderChanged();
}

} // namespace AetherSDR::mobile
