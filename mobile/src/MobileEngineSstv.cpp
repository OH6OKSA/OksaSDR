// Roadmap 327: SSTV in the Digi tab, beside RTTY and PSK: the pictures
// received on the text modes' receive audio (DAX), shown as they come and
// kept in the app's SSTV folder (the gallery).
#include "MobileEngine.h"

#include "QsoLog.h"
#include "ShareText.h"
#include "core/AppSettings.h"
#include "core/SstvDecoder.h"
#include "core/SstvEncoder.h"
#include "core/SstvModes.h"
#include "models/DecoderAudioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMutexLocker>
#include <QPainter>
#include <QTimer>
#include <QUrl>

#include <QStandardPaths>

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
    shareFile(QFileInfo(file).fileName(), file, QStringLiteral("image/png"));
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

} // namespace AetherSDR::mobile
