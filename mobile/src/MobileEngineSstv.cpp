// Roadmap 327: SSTV in the Digi tab, beside RTTY and PSK: the pictures
// received on the text modes' receive audio (DAX), shown as they come and
// kept in the app's SSTV folder (the gallery).
#include "MobileEngine.h"

#include "PhotoPicker.h"
#include "QsoLog.h"
#include "ShareText.h"
#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/CwxLocalKeyer.h"
#include "core/SstvDecoder.h"
#include "core/SstvEncoder.h"
#include "core/SstvModes.h"
#include "models/DecoderAudioModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kSstvLockKey = QStringLiteral("MobileSstvModeLock");
constexpr int kSstvKeep = 100;   // the newest pictures kept
}

bool MobileEngine::sstvActive() const
{
    return m_slice && textMode() == QLatin1String("SSTV") && !m_digiOn && !radeActive();
}

QString MobileEngine::sstvDir() const
{
    // Beside the log: on an iPhone or iPad in the app's folder in Files.
    const QString base = m_qsoLog ? QFileInfo(m_qsoLog->path()).absolutePath()
                                  : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("SSTV"));
}

void MobileEngine::setupSstv()
{
    m_sstvDecoder = std::make_unique<SstvDecoder>();
    m_sstvDecoder->setModeLock(AppSettings::instance().value(kSstvLockKey).toString());
    connect(m_rttyAudio.get(), &DecoderAudioModel::pcmReady, m_sstvDecoder.get(), &SstvDecoder::feedPcmBlock);
    connect(m_rttyAudio.get(), &DecoderAudioModel::sourceReset, m_sstvDecoder.get(), &SstvDecoder::resetInput);
    connect(m_sstvDecoder.get(), &SstvDecoder::imageStarted, this,
            [this](const QString& id, const QString& name, bool vis, int width, int height) {
        m_sstvState.insert(QStringLiteral("receiving"), true);
        m_sstvState.insert(QStringLiteral("modeId"), id);
        m_sstvState.insert(QStringLiteral("modeName"), name);
        m_sstvState.insert(QStringLiteral("vis"), vis);
        m_sstvState.insert(QStringLiteral("line"), 0);
        m_sstvState.insert(QStringLiteral("width"), width);
        m_sstvState.insert(QStringLiteral("height"), height);
        m_sstvState.insert(QStringLiteral("mhz"), m_slice ? m_slice->frequency() : 0.0);
        m_sstvState.insert(QStringLiteral("viewing"), QString());
        {
            QMutexLocker lock(&m_sstvImageMutex);
            m_sstvLive = QImage(width, height, QImage::Format_RGB32);
            m_sstvLive.fill(Qt::black);
        }
        ++m_sstvLiveVersion;
        m_sstvState.insert(QStringLiteral("version"), m_sstvLiveVersion);
        qCInfo(lcMobile).noquote() << "SSTV:" << name << (vis ? "(VIS)" : "(no VIS: joined late)") << "at"
                                   << QString::number(m_sstvState.value(QStringLiteral("mhz")).toDouble(), 'f', 4) << "MHz";
        emit sstvChanged();
    });
    connect(m_sstvDecoder.get(), &SstvDecoder::imageUpdated, this, [this](const QImage& image, int lines, int total) {
        {
            QMutexLocker lock(&m_sstvImageMutex);
            m_sstvLive = image;
        }
        ++m_sstvLiveVersion;
        m_sstvState.insert(QStringLiteral("version"), m_sstvLiveVersion);
        m_sstvState.insert(QStringLiteral("line"), lines);
        m_sstvState.insert(QStringLiteral("lines"), total);
        emit sstvChanged();
    });
    connect(m_sstvDecoder.get(), &SstvDecoder::statsUpdated, this, [this](double offsetHz, bool receiving) {
        const int off = int(std::lround(offsetHz));
        if (off != m_sstvState.value(QStringLiteral("offsetHz")).toInt()
            || receiving != m_sstvState.value(QStringLiteral("receiving")).toBool()) {
            m_sstvState.insert(QStringLiteral("offsetHz"), off);
            emit sstvChanged();
        }
    });
    connect(m_sstvDecoder.get(), &SstvDecoder::imageFinished, this,
            [this](const QImage& image, const QString& id, bool vis, bool complete, double offsetHz) {
        {
            QMutexLocker lock(&m_sstvImageMutex);
            m_sstvLive = image;
        }
        ++m_sstvLiveVersion;
        m_sstvState.insert(QStringLiteral("version"), m_sstvLiveVersion);
        m_sstvState.insert(QStringLiteral("receiving"), false);
        m_sstvState.insert(QStringLiteral("complete"), complete);
        // Kept as UTC_frequency_mode.png in the SSTV folder.
        const QDateTime utc = QDateTime::currentDateTimeUtc();
        const double mhz = m_sstvState.value(QStringLiteral("mhz")).toDouble();
        QDir().mkpath(sstvDir());
        const QString file = QDir(sstvDir()).filePath(
            QStringLiteral("%1_%2_%3%4.png").arg(utc.toString(QStringLiteral("yyyyMMdd-HHmmss")))
                .arg(QString::number(mhz, 'f', 3)).arg(id).arg(complete ? QString() : QStringLiteral("_part")));
        if (image.save(file)) {
            m_sstvState.insert(QStringLiteral("lastFile"), file);
            qCInfo(lcMobile).noquote() << "SSTV:" << id << (complete ? "complete" : "partial") << (vis ? "VIS" : "no VIS")
                                       << "offset" << QString::number(offsetHz, 'f', 0) << "Hz, kept as" << QFileInfo(file).fileName();
            loadSstvGallery();
        } else {
            qCWarning(lcMobile).noquote() << "SSTV: could not write" << file;
        }
        emit sstvChanged();
    });
    loadSstvGallery();
}

void MobileEngine::updateSstvDecoder(bool run)
{
    if (!m_sstvDecoder) {
        return;
    }
    if (run && !m_sstvDecoder->isRunning()) {
        qCInfo(lcMobile) << "SSTV decoder on";
        m_sstvDecoder->start();
    } else if (!run && m_sstvDecoder->isRunning()) {
        m_sstvDecoder->stop();
        m_sstvState.insert(QStringLiteral("receiving"), false);
        qCInfo(lcMobile) << "SSTV decoder off";
        emit sstvChanged();
    }
}

QVariantMap MobileEngine::sstv() const
{
    QVariantMap s = m_sstvState;
    s.insert(QStringLiteral("active"), sstvActive());
    s.insert(QStringLiteral("running"), m_sstvDecoder && m_sstvDecoder->isRunning());
    s.insert(QStringLiteral("lock"), AppSettings::instance().value(kSstvLockKey).toString());
    s.insert(QStringLiteral("version"), m_sstvLiveVersion);
    return s;
}

QVariantList MobileEngine::sstvModes() const
{
    QVariantList list;
    for (const sstv::Mode& m : sstv::modes()) {
        list.append(QVariantMap{{QStringLiteral("id"), m.id}, {QStringLiteral("name"), m.name},
                                {QStringLiteral("seconds"), int(std::lround(m.durationS()))},
                                {QStringLiteral("width"), m.width}, {QStringLiteral("height"), m.height}});
    }
    return list;
}

void MobileEngine::setSstvLock(const QString& id)
{
    const QString lock = sstv::modeById(id) ? sstv::modeById(id)->id : QString();
    AppSettings::instance().setValue(kSstvLockKey, lock);
    AppSettings::instance().save();
    if (m_sstvDecoder) {
        m_sstvDecoder->setModeLock(lock);
    }
    qCInfo(lcMobile).noquote() << "SSTV mode:" << (lock.isEmpty() ? QStringLiteral("Auto") : lock);
    emit sstvChanged();
}

void MobileEngine::sstvStop()
{
    if (m_sstvDecoder) {
        m_sstvDecoder->finishNow();
    }
}

QImage MobileEngine::sstvLiveImage() const
{
    QMutexLocker lock(&m_sstvImageMutex);
    return m_sstvLive;
}

void MobileEngine::loadSstvGallery()
{
    QDir dir(sstvDir());
    QFileInfoList files = dir.entryInfoList({QStringLiteral("*.png")}, QDir::Files, QDir::Name | QDir::Reversed);
    // The newest kept; older ones go.
    while (files.size() > kSstvKeep) {
        QFile::remove(files.takeLast().absoluteFilePath());
    }
    QVariantList list;
    for (const QFileInfo& f : files) {
        // UTC_frequency_mode[_part][_tx].png
        const QStringList parts = f.completeBaseName().split(QLatin1Char('_'));
        const QDateTime utc = QDateTime::fromString(parts.value(0), QStringLiteral("yyyyMMdd-HHmmss"));
        list.append(QVariantMap{{QStringLiteral("file"), f.absoluteFilePath()},
                                {QStringLiteral("url"), QUrl::fromLocalFile(f.absoluteFilePath()).toString()},
                                {QStringLiteral("utc"), utc.isValid() ? utc.toString(QStringLiteral("dd.MM. HH:mm")) + QStringLiteral(" UTC")
                                                                      : QString()},
                                {QStringLiteral("mhz"), parts.value(1)},
                                {QStringLiteral("mode"), parts.value(2)},
                                {QStringLiteral("partial"), parts.contains(QStringLiteral("part"))},
                                {QStringLiteral("tx"), parts.contains(QStringLiteral("tx"))}});
    }
    m_sstvGallery = list;
    emit sstvGalleryChanged();
}

bool MobileEngine::deleteSstvPicture(const QString& file)
{
    if (QFileInfo(file).absolutePath() != QDir(sstvDir()).absolutePath() || !QFile::remove(file)) {
        return false;
    }
    loadSstvGallery();
    return true;
}

void MobileEngine::shareSstvPicture(const QString& file)
{
    if (!QFileInfo::exists(file)) {
        return;
    }
    shareOut(QFileInfo(file).fileName(), file, QStringLiteral("image/png"));
}

// The render tool's "sstvfeed MODE": a test card sent in that mode into the
// decoder in real time, as off the air (the radio's audio held off).
void MobileEngine::testSstvFeed(const QString& modeId)
{
    const sstv::Mode* mode = sstv::modeById(modeId);
    if (!mode || !m_sstvDecoder || !m_sstvDecoder->isRunning()) {
        qCWarning(lcMobile) << "SSTV test: no such mode or the decoder is not running" << modeId;
        return;
    }
    QImage card(mode->width, mode->height, QImage::Format_RGB32);
    {
        QPainter p(&card);
        const QColor bars[] = {Qt::white, Qt::yellow, Qt::cyan, Qt::green, Qt::magenta, Qt::red, Qt::blue, Qt::black};
        for (int i = 0; i < 8; ++i) {
            p.fillRect(QRect(i * card.width() / 8, 0, card.width() / 8 + 1, card.height() * 2 / 3), bars[i]);
        }
        for (int x = 0; x < card.width(); ++x) {
            const int g = 255 * x / (card.width() - 1);
            p.fillRect(QRect(x, card.height() * 2 / 3, 1, card.height() / 3 + 1), QColor(g, g, g));
        }
        QFont f = p.font();
        f.setPixelSize(card.height() / 7);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::black);
        p.drawText(card.rect().adjusted(2, 2, 2, 2), Qt::AlignCenter, QStringLiteral("OksaSDR\n%1").arg(mode->name));
        p.setPen(Qt::white);
        p.drawText(card.rect(), Qt::AlignCenter, QStringLiteral("OksaSDR\n%1").arg(mode->name));
    }
    sstv::SstvEncoder enc(card, *mode, 24000.0, true, 0.3f);
    // A second of quiet after it, as the air goes on, so its last line ends.
    auto samples = std::make_shared<QVector<float>>(enc.renderAll() + QVector<float>(24000, 0.0f));
    quint32 seed = 12345;
    for (float& v : *samples) {
        seed = seed * 1664525u + 1013904223u;
        v += float((seed >> 8) / double(1 << 24) - 0.5) * 0.06f;
    }
    qCInfo(lcMobile).noquote() << "SSTV test:" << mode->name << samples->size() / 24000.0 << "s";
    m_rttyAudio->setEnabled(false);
    auto at = std::make_shared<int>(0);
    auto* timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this, samples, at, timer] {
        const int n = std::min(2400, int(samples->size()) - *at);
        if (n <= 0 || !m_sstvDecoder) {
            timer->deleteLater();
            updateRttyDecoder();
            return;
        }
        QByteArray stereo(n * 2 * int(sizeof(float)), Qt::Uninitialized);
        auto* d = reinterpret_cast<float*>(stereo.data());
        for (int i = 0; i < n; ++i) {
            d[2 * i] = d[2 * i + 1] = samples->at(*at + i);
        }
        *at += n;
        m_sstvDecoder->feedAudio(stereo);
    });
    timer->start();
}

// ---- Sending (roadmap 327) ------------------------------------------------

namespace {
// The picture to the mode's size, filling it (the middle kept), and the
// text over its top left, white with a dark edge as SSTV pictures carry it.
QImage sstvPicture(const QImage& src, const sstv::Mode& mode, const QString& text)
{
    QImage pic = src.convertToFormat(QImage::Format_RGB32)
                     .scaled(mode.width, mode.height, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    pic = pic.copy((pic.width() - mode.width) / 2, (pic.height() - mode.height) / 2, mode.width, mode.height);
    if (!text.trimmed().isEmpty()) {
        QPainter p(&pic);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f;
        f.setBold(true);
        f.setPixelSize(std::max(16, mode.height / 8));
        QPainterPath path;
        const int margin = std::max(4, mode.width / 40);
        int y = margin + QFontMetrics(f).ascent();
        for (const QString& line : text.split(QLatin1Char('\n')).mid(0, 3)) {
            path.addText(margin, y, f, line);
            y += QFontMetrics(f).lineSpacing();
        }
        p.setPen(QPen(QColor(0, 0, 0), std::max(2, mode.height / 80), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawPath(path);
    }
    return pic;
}
} // namespace

namespace {

// Roadmap 405 (Charles Reiche N3CRT: "Can we get a cwid at the end of sstv
// transmissions?"): the CW ID after the picture as MMSSTV sends it (Option
// > CW ID: "DE %m", a tone after a 250 ms pause, in the same
// transmission). PARIS timing (a dot is 1.2 s / WPM; 3 dots between
// letters, 7 between words) and 5 ms raised-cosine edges, so the keying
// does not click. At the picture's level (the encoder's peak).
QVector<float> cwIdSamples(const QString& text, int wpm, int hz, float amplitude, double rate)
{
    constexpr double kPi = 3.14159265358979323846;
    QVector<float> out;
    const int dot = int(std::lround(rate * 1.2 / std::max(5, wpm)));
    const int edge = int(rate * 0.005);
    const double step = 2.0 * kPi * hz / rate;
    double phase = 0.0;
    const auto silence = [&out](int n) { out.insert(out.size(), n, 0.0f); };
    const auto tone = [&](int n) {
        for (int i = 0; i < n; ++i) {
            double g = 1.0;
            if (i < edge) {
                g = 0.5 - 0.5 * std::cos(kPi * i / edge);
            } else if (i >= n - edge) {
                g = 0.5 - 0.5 * std::cos(kPi * (n - 1 - i) / edge);
            }
            out.append(float(amplitude * g * std::sin(phase)));
            phase += step;
        }
    };
    silence(int(rate * 0.25));
    for (const QChar c : text.toUpper()) {
        if (c == QLatin1Char(' ')) {
            silence(dot * 4);  // with the letter's 3: a word's 7
            continue;
        }
        const QString code = CwxLocalKeyer::morseFor(c);
        for (const QChar e : code) {
            tone(e == QLatin1Char('-') ? dot * 3 : dot);
            silence(dot);
        }
        if (!code.isEmpty()) {
            silence(dot * 2);  // a letter's 3
        }
    }
    return out;
}

} // namespace

bool MobileEngine::sstvSend(const QString& file, const QString& modeId, const QString& text)
{
    const auto refuse = [this](const QString& why) {
        qCInfo(lcMobile).noquote() << "SSTV TX refused:" << why;
        setLastError(why);
        return false;
    };
    if (!m_connected || !m_slice) {
        return refuse(tr("Not connected to a radio."));
    }
    if (textMode() != QLatin1String("SSTV")) {
        return refuse(tr("Choose SSTV first on the Digi tab."));
    }
    if (m_sstvTransmitting || m_textTransmitting) {
        return refuse(tr("A picture or text is going out: wait for it, or Stop it."));
    }
    if (!transmitAvailable()) {
        return refuse(transmitUnavailableReason());
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return refuse(other);
    }
    if (txLocked()) {
        return refuse(tr("Transmit is locked (SB): hold PTT for a second to unlock it."));
    }
    if (!m_slice->isTxSlice()) {
        return refuse(tr("Slice %1 is not the TX slice: make it TX to send SSTV from it.").arg(m_slice->letter()));
    }
    if (m_digiTransmitting || m_digiState != QLatin1String("idle")) {
        return refuse(tr("FT8 / FT4 is transmitting: halt it on the FTx tab first."));
    }
    if (m_pttHeld) {
        return refuse(tr("PTT is held: release it first."));
    }
    const sstv::Mode* mode = sstv::modeById(modeId);
    if (!mode) {
        return refuse(tr("No SSTV mode %1.").arg(modeId));
    }
    const QImage src(file.startsWith(QLatin1String("file:")) ? QUrl(file).toLocalFile() : file);
    if (src.isNull()) {
        return refuse(tr("The picture could not be read."));
    }
    QString overlay;
    if (!text.trimmed().isEmpty()) {
        QString error;
        overlay = expandTextMacro(text, &error);
        if (!error.isEmpty()) {
            return refuse(error);
        }
    }
    const QImage picture = sstvPicture(src, *mode, overlay);
    // Roadmap 405: "DE" and the call after the picture; without a call the
    // picture goes alone and the notice says why.
    QString cwId;
    if (sstvCwId()) {
        if (callsign().isEmpty()) {
            qCInfo(lcMobile) << "SSTV TX: no CW ID, no callsign set";
            setLastError(tr("No CW ID after the picture: set your callsign in Setup › Radio."));
        } else {
            cwId = QStringLiteral("DE ") + callsign();
        }
    }
    const int cwIdWpm = sstvCwIdWpm();
    const int cwIdHz = sstvCwIdHz();
    m_sstvTransmitting = true;
    m_sstvState.insert(QStringLiteral("sending"), true);
    m_sstvState.insert(QStringLiteral("txMode"), mode->id);
    m_sstvState.insert(QStringLiteral("txModeName"), mode->name);
    m_sstvState.insert(QStringLiteral("txSeconds"), int(std::lround(sstv::kHeaderMs / 1000.0 + mode->durationS())));
    m_sstvState.insert(QStringLiteral("txStartMs"), QDateTime::currentMSecsSinceEpoch());
    emit sstvChanged();
    // The power under Digital max before the carrier comes (in any sideband);
    // a changed power gets 400 ms for the radio to take it before the key.
    const int powerBefore = rfPower();
    checkDigitalMax();
    const int keyDelayMs = rfPower() != powerBefore ? 400 : 0;
    // Rendered off the GUI thread (a PD-290 is 7 million samples), then keyed.
    const double amplitude = std::pow(10.0, m_digiTxLevelDb / 20.0);
    const sstv::Mode m = *mode;
    const int seq = ++m_sstvTxSeq;
    QThread* worker = QThread::create([this, picture, m, amplitude, seq, keyDelayMs, cwId, cwIdWpm, cwIdHz] {
        sstv::SstvEncoder enc(picture, m, 24000.0, true, float(amplitude));
        QVector<float> samples = enc.renderAll();
        if (!cwId.isEmpty()) {
            const QVector<float> id = cwIdSamples(cwId, cwIdWpm, cwIdHz, float(amplitude), 24000.0);
            qCInfo(lcMobile).noquote() << QStringLiteral("SSTV TX: CW ID \"%1\" after the picture, %2 WPM at %3 Hz, %4 s")
                                              .arg(cwId).arg(cwIdWpm).arg(cwIdHz).arg(id.size() / 24000.0, 0, 'f', 1);
            samples += id;
        }
        const QByteArray audio(reinterpret_cast<const char*>(samples.constData()), samples.size() * int(sizeof(float)));
        const double seconds = samples.size() / 24000.0;
        QMetaObject::invokeMethod(this, [this, audio, picture, id = m.id, seconds, seq, keyDelayMs] {
            QTimer::singleShot(keyDelayMs, this, [this, audio, picture, id, seconds, seq] {
                if (seq == m_sstvTxSeq && m_sstvTransmitting) {
                    startSstvTx(audio, picture, id, seconds);
                }
            });
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
    qCInfo(lcMobile).noquote() << "SSTV TX:" << mode->name << "from" << QFileInfo(src.isNull() ? file : file).fileName()
                               << (overlay.isEmpty() ? QString() : QStringLiteral("text \"%1\"").arg(overlay));
    return true;
}

void MobileEngine::startSstvTx(const QByteArray& audio, const QImage& picture, const QString& modeId, double seconds)
{
    RadioModel& rm = m_session.radioModel();
    rm.setDigitalVoiceTxSlice(m_slice ? m_slice->sliceId() : -1);
    // As for FT8 / FT4 and the text modes: no speech processor on the tones.
    if (procEnabled()) {
        m_sstvProcRestore = true;
        setProcEnabled(false);
    }
    m_digiKeying = true;
    setPtt(true, QStringLiteral("SSTV transmit"));
    m_digiKeying = false;
    if (!m_pttHeld) {
        setLastError(tr("Transmit refused."));
        onSstvTxFinished();
        return;
    }
    AudioEngine* engine = m_audio;
    QMetaObject::invokeMethod(engine, [engine, audio] { engine->playTxDigital(audio); }, Qt::QueuedConnection);
    m_sstvState.insert(QStringLiteral("txStartMs"), QDateTime::currentMSecsSinceEpoch());
    // The length sent, the CW ID's too (roadmap 405).
    m_sstvState.insert(QStringLiteral("txSeconds"), int(std::lround(seconds)));
    emit sstvChanged();
    // Never left keyed: 3 s past its end, it stops.
    const int seq = m_sstvTxSeq;
    QTimer::singleShot(int(seconds * 1000.0) + 3000, this, [this, seq] {
        if (m_sstvTransmitting && seq == m_sstvTxSeq) {
            qCWarning(lcMobile) << "SSTV TX: the audio did not end in time; unkeying";
            sstvTxStop();
        }
    });
    // What went out is kept in the gallery too.
    QDir().mkpath(sstvDir());
    const double mhz = m_slice ? m_slice->frequency() : 0.0;
    const QString sentFile = QDir(sstvDir()).filePath(QStringLiteral("%1_%2_%3_tx.png")
                                                          .arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss")))
                                                          .arg(QString::number(mhz, 'f', 3)).arg(modeId));
    picture.save(sentFile);
    // Shown in the picture's place while it goes.
    m_sstvState.insert(QStringLiteral("txUrl"), QUrl::fromLocalFile(sentFile).toString());
    loadSstvGallery();
    qCInfo(lcMobile).noquote() << "SSTV TX: keyed," << QString::number(seconds, 'f', 1) << "s at" << QString::number(mhz, 'f', 4)
                               << "MHz" << (m_slice ? m_slice->mode() : QString()) << "RF power" << rfPower();
}

void MobileEngine::onSstvTxFinished()
{
    if (!m_sstvTransmitting) {
        return;
    }
    m_sstvTransmitting = false;
    ++m_sstvTxSeq;
    if (m_pttHeld) {
        releasePtt(QStringLiteral("SSTV sent"));
    }
    if (m_sstvProcRestore) {
        m_sstvProcRestore = false;
        setProcEnabled(true);
    }
    m_session.radioModel().setDigitalVoiceTxSlice(-1);
    // The power back from Digital max if it was lowered for this.
    checkDigitalMax();
    m_sstvState.insert(QStringLiteral("sending"), false);
    qCInfo(lcMobile) << "SSTV TX: done";
    emit sstvChanged();
}

void MobileEngine::sstvTxStop()
{
    if (!m_sstvTransmitting) {
        return;
    }
    QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
    qCInfo(lcMobile) << "SSTV TX: stopped";
    onSstvTxFinished();
}

// ---- The Send slots (roadmap 327) -----------------------------------------

namespace {
const QString kSstvSlotsKey = QStringLiteral("MobileSstvSlots");
const QString kSstvTxModeKey = QStringLiteral("MobileSstvTxMode");
const QString kSstvTxTextKey = QStringLiteral("MobileSstvTxText");
const QString kSstvCwIdKey = QStringLiteral("MobileSstvCwId");
const QString kSstvCwIdWpmKey = QStringLiteral("MobileSstvCwIdWpm");
const QString kSstvCwIdHzKey = QStringLiteral("MobileSstvCwIdHz");

constexpr int kSstvSlots = 8;

QVariantList readSlots()
{
    QVariantList list = QJsonDocument::fromJson(AppSettings::instance().value(kSstvSlotsKey).toString().toUtf8()).array().toVariantList();
    while (list.size() < kSstvSlots) {
        list.append(QVariantMap{{QStringLiteral("name"), QString()}, {QStringLiteral("file"), QString()}});
    }
    return list.mid(0, kSstvSlots);
}

void writeSlots(const QVariantList& list)
{
    AppSettings::instance().setValue(kSstvSlotsKey,
                                     QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(list)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}
} // namespace

QVariantList MobileEngine::sstvSlots() const
{
    QVariantList out;
    for (const QVariant& v : readSlots()) {
        QVariantMap m = v.toMap();
        const QString file = m.value(QStringLiteral("file")).toString();
        const bool ok = !file.isEmpty() && QFileInfo::exists(file);
        m.insert(QStringLiteral("file"), ok ? file : QString());
        // The modification time keeps a replaced picture from the image cache.
        m.insert(QStringLiteral("url"), ok ? QUrl::fromLocalFile(file).toString() + QStringLiteral("?") +
                                                 QString::number(QFileInfo(file).lastModified().toMSecsSinceEpoch())
                                           : QString());
        out.append(m);
    }
    return out;
}

QString MobileEngine::sstvTxMode() const
{
    const QString id = AppSettings::instance().value(kSstvTxModeKey, QStringLiteral("M1")).toString();
    return sstv::modeById(id) ? sstv::modeById(id)->id : QStringLiteral("M1");
}

void MobileEngine::setSstvTxMode(const QString& id)
{
    if (!sstv::modeById(id) || id == sstvTxMode()) {
        return;
    }
    AppSettings::instance().setValue(kSstvTxModeKey, sstv::modeById(id)->id);
    AppSettings::instance().save();
    emit sstvChanged();
}

QString MobileEngine::sstvTxText() const
{
    return AppSettings::instance().value(kSstvTxTextKey, QStringLiteral("{CALL}")).toString();
}

void MobileEngine::setSstvTxText(const QString& text)
{
    if (text == sstvTxText()) {
        return;
    }
    AppSettings::instance().setValue(kSstvTxTextKey, text);
    AppSettings::instance().save();
    emit sstvChanged();
}

// Roadmap 405: off by default; 20 WPM and 1000 Hz (MMSSTV's tone, in every
// SSTV filter) until changed.
bool MobileEngine::sstvCwId() const
{
    return AppSettings::instance().value(kSstvCwIdKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setSstvCwId(bool on)
{
    if (on == sstvCwId()) {
        return;
    }
    AppSettings::instance().setValue(kSstvCwIdKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "SSTV CW ID" << (on ? "on" : "off");
    emit sstvChanged();
}

int MobileEngine::sstvCwIdWpm() const
{
    return std::clamp(AppSettings::instance().value(kSstvCwIdWpmKey, 20).toInt(), 10, 40);
}

void MobileEngine::setSstvCwIdWpm(int wpm)
{
    wpm = std::clamp(wpm, 10, 40);
    if (wpm == sstvCwIdWpm()) {
        return;
    }
    AppSettings::instance().setValue(kSstvCwIdWpmKey, wpm);
    AppSettings::instance().save();
    emit sstvChanged();
}

int MobileEngine::sstvCwIdHz() const
{
    return std::clamp(AppSettings::instance().value(kSstvCwIdHzKey, 1000).toInt(), 400, 2500);
}

void MobileEngine::setSstvCwIdHz(int hz)
{
    hz = std::clamp(hz, 400, 2500);
    if (hz == sstvCwIdHz()) {
        return;
    }
    AppSettings::instance().setValue(kSstvCwIdHzKey, hz);
    AppSettings::instance().save();
    emit sstvChanged();
}

bool MobileEngine::sstvCamera() const
{
    return cameraAvailable();
}

bool MobileEngine::setSstvSlotPicture(int slot, const QUrl& url)
{
    if (slot < 0 || slot >= kSstvSlots) {
        return false;
    }
    // Android hands a content:// URL, which QFile reads as it is.
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    QFile f(path);
    QImage img;
    if (f.open(QIODevice::ReadOnly)) {
        // A camera's photo is often stored sideways with a rotation tag
        // (EXIF): turned upright as the phone showed it.
        QImageReader reader(&f);
        reader.setAutoTransform(true);
        img = reader.read();
    }
    if (img.isNull()) {
        setLastError(tr("That picture could not be read."));
        return false;
    }
    // Kept at most the largest mode's size (800 x 616), as a PNG of its own.
    if (img.width() > 1600 || img.height() > 1232) {
        img = img.scaled(1600, 1232, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const QString dir = QDir(sstvDir()).filePath(QStringLiteral("slots"));
    QDir().mkpath(dir);
    const QString file = QDir(dir).filePath(QStringLiteral("slot%1.png").arg(slot + 1));
    if (!img.save(file)) {
        setLastError(tr("The picture could not be kept."));
        return false;
    }
    QVariantList list = readSlots();
    QVariantMap m = list.at(slot).toMap();
    m.insert(QStringLiteral("file"), file);
    list[slot] = m;
    writeSlots(list);
    qCInfo(lcMobile).noquote() << "SSTV slot" << slot + 1 << "picture" << img.width() << "x" << img.height();
    emit sstvChanged();
    return true;
}

QVariantMap MobileEngine::sstvTextPreview(const QString& text) const
{
    if (text.trimmed().isEmpty()) {
        return {{QStringLiteral("text"), QString()}};
    }
    QString error;
    const QString out = expandTextMacro(text, &error);
    if (!error.isEmpty()) {
        return {{QStringLiteral("error"), error}};
    }
    return {{QStringLiteral("text"), out}};
}

bool MobileEngine::pickSstvSlotPicture(int slot, bool camera)
{
    if (slot < 0 || slot >= kSstvSlots) {
        return false;
    }
    if (pickPhoto(camera, [this, slot](const QString& path, const QString& error) {
            if (!error.isEmpty()) {
                setLastError(error);
            }
            if (!path.isEmpty()) {
                setSstvSlotPicture(slot, QUrl::fromLocalFile(path));
                QFile::remove(path);
            }
        })) {
        return true;
    }
    // Android: its own picker for images (documentPicked follows).
    m_sstvPickSlot = slot;
    return !camera && pickDocument(QStringLiteral("sstvPicture"));
}

void MobileEngine::setSstvSlotName(int slot, const QString& name)
{
    if (slot < 0 || slot >= kSstvSlots) {
        return;
    }
    QVariantList list = readSlots();
    QVariantMap m = list.at(slot).toMap();
    m.insert(QStringLiteral("name"), name.simplified().left(16));
    list[slot] = m;
    writeSlots(list);
    emit sstvChanged();
}

void MobileEngine::clearSstvSlot(int slot)
{
    if (slot < 0 || slot >= kSstvSlots) {
        return;
    }
    QVariantList list = readSlots();
    const QString file = list.at(slot).toMap().value(QStringLiteral("file")).toString();
    if (!file.isEmpty()) {
        QFile::remove(file);
    }
    list[slot] = QVariantMap{{QStringLiteral("name"), QString()}, {QStringLiteral("file"), QString()}};
    writeSlots(list);
    emit sstvChanged();
}

bool MobileEngine::sendSstvSlot(int slot)
{
    const QVariantList list = sstvSlots();
    if (slot < 0 || slot >= list.size() || list.at(slot).toMap().value(QStringLiteral("file")).toString().isEmpty()) {
        setLastError(tr("F%1 has no picture: hold it to load one.").arg(slot + 1));
        return false;
    }
    m_sstvState.insert(QStringLiteral("txSlot"), slot);
    return sstvSend(list.at(slot).toMap().value(QStringLiteral("file")).toString(), sstvTxMode(), sstvTxText());
}

} // namespace AetherSDR::mobile
