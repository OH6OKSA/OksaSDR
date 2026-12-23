// Roadmap 509 (Ranjith Unnikrishnan, build 263: "an option to save the audio
// recording and share it via WhatsApp or email"; the user's B, 2026-12-23):
// the info row's dot records in the radio as before (its quick record, ▶
// plays it there); with Keep a copy here on (on at first), the receive audio
// the app itself plays, RadioModel::rxDemodAudioReady (the slice audio the
// speaker gets), is written to a WAV file on the device while the dot
// records. A press and hold on the dot opens Recordings: ▶ plays one on the
// device, Send shares it as a WAV file (WhatsApp, mail), ✕ deletes it.
// Nothing is tapped while no copy is being made; the files never leave the
// device but by Send.
#include "MobileEngine.h"

#include "ShareText.h"
#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/PcmFrame.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

constexpr qint64 kRxRecMaxMs = 20LL * 60 * 1000;  // ~115 MB at 24 kHz stereo
const char kKeepKey[] = "MobileRxRecKeepCopy";
const char kListKey[] = "MobileRxRecordings";

QString rxRecDir()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("rxrec"));
}

QString rxRecPath(const QString& id)
{
    return QDir(rxRecDir()).filePath(id + QStringLiteral(".wav"));
}

QJsonArray rxRecList()
{
    return QJsonDocument::fromJson(AppSettings::instance().value(QLatin1String(kListKey)).toString().toUtf8()).array();
}

void setRxRecList(const QJsonArray& list)
{
    AppSettings::instance().setValue(QLatin1String(kListKey), QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}

// 16-bit PCM WAV header (44 bytes), patched with the sizes at the end.
void writeWavHeader(QFile& f, int rate, int channels, quint32 dataBytes)
{
    auto le32 = [&](quint32 v) { const char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; f.write(b, 4); };
    auto le16 = [&](quint16 v) { const char b[2] = {char(v), char(v >> 8)}; f.write(b, 2); };
    f.write("RIFF", 4);
    le32(36 + dataBytes);
    f.write("WAVEfmt ", 8);
    le32(16);
    le16(1);
    le16(quint16(channels));
    le32(quint32(rate));
    le32(quint32(rate * channels * 2));
    le16(quint16(channels * 2));
    le16(16);
    f.write("data", 4);
    le32(dataBytes);
}

} // namespace

bool MobileEngine::rxRecKeepCopy() const
{
    return AppSettings::instance().value(QLatin1String(kKeepKey), QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setRxRecKeepCopy(bool on)
{
    if (on == rxRecKeepCopy()) {
        return;
    }
    AppSettings::instance().setValue(QLatin1String(kKeepKey), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "receive recordings: keep a copy here" << (on ? "on" : "off");
    emit rxRecChanged();
}

QVariantList MobileEngine::rxRecordings() const
{
    QVariantList out;
    for (const QJsonValue& v : rxRecList()) {
        const QJsonObject o = v.toObject();
        const QDateTime t = QDateTime::fromSecsSinceEpoch(qint64(o.value(QStringLiteral("t")).toDouble()));
        out.append(QVariantMap{{QStringLiteral("id"), o.value(QStringLiteral("id")).toString()},
                               {QStringLiteral("name"), o.value(QStringLiteral("name")).toString()},
                               {QStringLiteral("date"), QLocale().toString(t, QStringLiteral("d.M. HH.mm"))},
                               {QStringLiteral("seconds"), std::max(1, int(std::lround(o.value(QStringLiteral("ms")).toDouble() / 1000.0)))}});
    }
    return out;
}

void MobileEngine::setupRxRec()
{
    // The radio's recording ended (its own stop, another client's, a lost
    // slice): the copy ends with it.
    connect(this, &MobileEngine::recordPlayChanged, this, [this] {
        if (m_rxRecFile && (!m_slice || !m_slice->recordOn())) {
            rxRecStop(QStringLiteral("the radio's recording ended"));
        }
    });
    connect(this, &MobileEngine::connectionStateChanged, this, [this] {
        if (m_rxRecFile && !m_connected) {
            rxRecStop(QStringLiteral("disconnected"));
        }
    });
    connect(m_audio, &AudioEngine::localPlaybackFinished, this, [this] {
        if (m_rxRecPlaying.isEmpty() || m_rxRecPlayClock.elapsed() < 300) {
            return;
        }
        rxRecEndPlay();
    });
}

void MobileEngine::rxRecStart()
{
    if (m_rxRecFile || !rxRecKeepCopy() || !m_slice) {
        return;
    }
    QDir().mkpath(rxRecDir());
    m_rxRecId = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    m_rxRecName = QStringLiteral("%1 %2").arg(m_slice->frequency(), 0, 'f', 3).arg(m_slice->mode());
    auto* f = new QFile(rxRecPath(m_rxRecId), this);
    if (!f->open(QIODevice::WriteOnly)) {
        delete f;
        setLastError(tr("The recording could not be kept on this device."));
        return;
    }
    m_rxRecFile = f;
    m_rxRecRate = 0;
    m_rxRecChannels = 0;
    m_rxRecFrames = 0;
    writeWavHeader(*m_rxRecFile, 24000, 2, 0);
    m_rxRecConn = connect(&m_session.radioModel(), &RadioModel::rxDemodAudioReady, this, &MobileEngine::onRxRecFrame);
    qCInfo(lcMobile).noquote() << "receive recordings: a copy of" << m_rxRecName << "into" << m_rxRecId;
    emit rxRecChanged();
}

void MobileEngine::onRxRecFrame(const AetherSDR::PcmFrame& frame)
{
    if (!m_rxRecFile) {
        return;
    }
    const PcmFormat& fmt = frame.stream().format;
    const int ch = fmt.channels();
    const int rate = fmt.sampleRateHz;
    if (m_rxRecRate == 0) {
        m_rxRecRate = rate;
        m_rxRecChannels = ch;
    }
    if (rate != m_rxRecRate || ch != m_rxRecChannels) {
        rxRecStop(QStringLiteral("the receive audio's format changed"));
        return;
    }
    const QVector<float>& s = frame.samples();
    QByteArray pcm(s.size() * qsizetype(sizeof(qint16)), Qt::Uninitialized);
    auto* o = reinterpret_cast<qint16*>(pcm.data());
    for (qsizetype i = 0; i < s.size(); ++i) {
        const float v = std::isfinite(s[i]) ? std::clamp(s[i], -1.0f, 1.0f) : 0.0f;
        o[i] = qint16(std::lround(v * 32767.0f));
    }
    m_rxRecFile->write(pcm);
    m_rxRecFrames += frame.frameCount();
    if (m_rxRecFrames * 1000 / m_rxRecRate >= kRxRecMaxMs) {
        rxRecStop(QStringLiteral("20 min, the longest kept here"));
        setLastError(tr("The copy on this device stopped at 20 min; the radio goes on recording."));
    }
}

void MobileEngine::rxRecStop(const QString& why)
{
    if (!m_rxRecFile) {
        return;
    }
    disconnect(m_rxRecConn);
    const int rate = m_rxRecRate > 0 ? m_rxRecRate : 24000;
    const int ch = m_rxRecChannels > 0 ? m_rxRecChannels : 2;
    const qint64 ms = m_rxRecRate > 0 ? m_rxRecFrames * 1000 / m_rxRecRate : 0;
    const QString path = m_rxRecFile->fileName();
    m_rxRecFile->seek(0);
    writeWavHeader(*m_rxRecFile, rate, ch, quint32(m_rxRecFrames * ch * 2));
    m_rxRecFile->close();
    delete m_rxRecFile;
    m_rxRecFile = nullptr;
    if (ms < 500) {
        QFile::remove(path);
        qCInfo(lcMobile).noquote() << "receive recordings: nothing kept (" + why + "):" << ms << "ms of receive audio";
        setLastError(tr("Nothing was kept on this device: no receive audio came to it (Audio › Sound from: The radio?)."));
        emit rxRecChanged();
        return;
    }
    QJsonArray list = rxRecList();
    list.prepend(QJsonObject{{QStringLiteral("id"), m_rxRecId},
                             {QStringLiteral("name"), m_rxRecName},
                             {QStringLiteral("ms"), double(ms)},
                             {QStringLiteral("rate"), rate},
                             {QStringLiteral("ch"), ch},
                             {QStringLiteral("t"), double(QDateTime::currentSecsSinceEpoch())}});
    setRxRecList(list);
    qCInfo(lcMobile).noquote() << QStringLiteral("receive recordings: %1 kept, %2 s at %3 Hz, %4 ch (%5; %6 kept)")
                                      .arg(m_rxRecName).arg(ms / 1000.0, 0, 'f', 1).arg(rate).arg(ch).arg(why).arg(list.size());
    emit rxRecChanged();
}

void MobileEngine::rxRecEndPlay()
{
    m_rxRecPlaying.clear();
    QTimer::singleShot(100, this, [this] {
        if (m_rxRecPlaying.isEmpty() && m_essbSavedPlaying.isEmpty() && m_essbPlayingSlot < 0) {
            m_audio->setLocalPlaybackSolo(false);
            if (m_rxRecOpenedOutput) {
                m_rxRecOpenedOutput = false;
                if (audioOnRadio()) {
                    stopAudio();
                }
            }
        }
    });
    emit rxRecChanged();
}

void MobileEngine::rxRecPlay(const QString& id)
{
    // A tap on the one playing stops it.
    if (!m_rxRecPlaying.isEmpty()) {
        const bool same = m_rxRecPlaying == id;
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopLocalPlayback, Qt::QueuedConnection);
        rxRecEndPlay();
        if (same) {
            return;
        }
    }
    int rate = 24000, ch = 2;
    for (const QJsonValue& v : rxRecList()) {
        const QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("id")).toString() == id) {
            rate = o.value(QStringLiteral("rate")).toInt(24000);
            ch = o.value(QStringLiteral("ch")).toInt(2);
        }
    }
    QFile f(rxRecPath(id));
    if (!f.open(QIODevice::ReadOnly) || f.size() <= 44) {
        setLastError(tr("That recording could not be read."));
        return;
    }
    f.seek(44);
    const QByteArray raw = f.readAll();
    const auto* in = reinterpret_cast<const qint16*>(raw.constData());
    const qsizetype frames = raw.size() / qsizetype(sizeof(qint16)) / std::max(1, ch);
    // The local player takes 24 kHz stereo float: 48 kHz is halved by
    // averaging pairs, mono doubled.
    const int step = rate == 48000 ? 2 : 1;
    const qsizetype outFrames = frames / step;
    QByteArray stereo(outFrames * 2 * qsizetype(sizeof(float)), Qt::Uninitialized);
    auto* out = reinterpret_cast<float*>(stereo.data());
    for (qsizetype i = 0; i < outFrames; ++i) {
        float l = 0.0f, r = 0.0f;
        for (int k = 0; k < step; ++k) {
            const qsizetype j = (i * step + k) * ch;
            l += in[j] / 32768.0f;
            r += in[j + (ch > 1 ? 1 : 0)] / 32768.0f;
        }
        out[2 * i] = l / step;
        out[2 * i + 1] = r / step;
    }
    if (outFrames < 2) {
        setLastError(tr("That recording could not be read."));
        return;
    }
    if (!m_essbSavedPlaying.isEmpty()) {
        essbPlaySaved(m_essbSavedPlaying);  // stops it
    }
    QMetaObject::invokeMethod(m_audio, [audio = m_audio, stereo] { audio->startLocalPlayback(stereo, 0); }, Qt::QueuedConnection);
    if (audioOnRadio() && !m_rxRecOpenedOutput) {
        m_rxRecOpenedOutput = true;
        startAudio();
    }
    m_audio->setLocalPlaybackSolo(true);
    m_rxRecPlaying = id;
    m_rxRecPlayClock.start();
    qCInfo(lcMobile).noquote() << "receive recordings: playing" << id;
    emit rxRecChanged();
}

void MobileEngine::rxRecShare(const QString& id)
{
    QString name;
    for (const QJsonValue& v : rxRecList()) {
        if (v.toObject().value(QStringLiteral("id")).toString() == id) {
            name = v.toObject().value(QStringLiteral("name")).toString();
        }
    }
    // A copy under a readable name in the folder Android shares from.
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    QString base = name + QLatin1Char(' ') + id;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._+-]")), QStringLiteral("_"));
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-RX-%1.wav").arg(base));
    QFile::remove(path);
    if (!QFile::copy(rxRecPath(id), path)) {
        setLastError(tr("The recording could not be prepared for sharing."));
        return;
    }
    qCInfo(lcMobile).noquote() << "receive recordings: sharing" << id << "as WAV";
    shareFile(tr("OksaSDR recording %1").arg(name), path, QStringLiteral("audio/wav"));
}

void MobileEngine::rxRecDelete(const QString& id)
{
    if (m_rxRecPlaying == id) {
        rxRecPlay(id);  // stops it
    }
    QJsonArray list = rxRecList();
    for (qsizetype i = 0; i < list.size(); ++i) {
        if (list.at(i).toObject().value(QStringLiteral("id")).toString() == id) {
            list.removeAt(i);
            break;
        }
    }
    setRxRecList(list);
    QFile::remove(rxRecPath(id));
    qCInfo(lcMobile).noquote() << "receive recordings:" << id << "deleted";
    emit rxRecChanged();
}

} // namespace AetherSDR::mobile
