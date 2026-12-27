// Roadmap 163: a picture of the user's own behind the 2D spectrum (Larry
// Averbeck W9FLA: "the ability to select and add different wall paper for the
// Pan Adapter display"; Leon Singh 9Z4BM, 2026-12-27: "Would be nice to put in
// my world map background"; the user: "163 mukaan"). The picture is copied
// into the app's own data, at most 2560 x 1600; SpectrumItem draws it once as
// a texture under the grid and the trace with a dark layer over it, so it
// costs nothing per frame. 2D only: the 3D view covers that part.

#include "MobileEngine.h"
#include "PhotoPicker.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// The file's name only: the app's folder moves at an update on iOS.
const QString kPictureKey = QStringLiteral("MobileDisplayPicture");

QString pictureDir()
{
    // Tests keep theirs beside their own settings.
    const QString test = qEnvironmentVariable("OKSASDR_TEST_PICTURE_DIR");
    return !test.isEmpty() ? test
                           : QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                                 .filePath(QStringLiteral("display"));
}

QString picturePath()
{
    const QString name = AppSettings::instance().value(kPictureKey, QString()).toString();
    return name.isEmpty() ? QString() : QDir(pictureDir()).filePath(QFileInfo(name).fileName());
}
} // namespace

QString MobileEngine::displayPicture() const
{
    const QString path = picturePath();
    return path.isEmpty() || !QFileInfo::exists(path) ? QString() : QUrl::fromLocalFile(path).toString();
}

QImage MobileEngine::displayPictureImage()
{
    if (m_displayPicture.isNull()) {
        const QString path = picturePath();
        if (!path.isEmpty()) {
            m_displayPicture = QImage(path).convertToFormat(QImage::Format_RGB32);
        }
    }
    return m_displayPicture;
}

bool MobileEngine::pickDisplayPicture()
{
    if (pickPhoto(false, [this](const QString& path, const QString& error) {
            if (!error.isEmpty()) {
                setLastError(error);
            }
            if (!path.isEmpty()) {
                setDisplayPicture(QUrl::fromLocalFile(path));
                QFile::remove(path);
            }
        })) {
        return true;
    }
    return pickDocument(QStringLiteral("displayPicture"));  // Android's own
}

bool MobileEngine::setDisplayPicture(const QUrl& url)
{
    // Android hands a content:// URL, which QFile reads as it is.
    QFile f(url.isLocalFile() ? url.toLocalFile() : url.toString());
    QImage img;
    if (f.open(QIODevice::ReadOnly)) {
        QImageReader reader(&f);
        reader.setAutoTransform(true);
        // A large photo is read at the size it is kept at: no hundreds of
        // megabytes for a moment on a phone.
        const QSize size = reader.size();
        if (size.isValid() && (size.width() > 2560 || size.height() > 2560)) {
            reader.setScaledSize(size.scaled(2560, 2560, Qt::KeepAspectRatio));
        }
        img = reader.read();
    }
    if (img.isNull()) {
        setLastError(tr("That picture could not be read."));
        return false;
    }
    if (img.width() > 2560 || img.height() > 1600) {
        img = img.scaled(2560, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    img = img.convertToFormat(QImage::Format_RGB32);
    QDir().mkpath(pictureDir());
    const QString old = picturePath();
    // A name of its own each time, so that no picture cache shows the old one.
    const QString name = QStringLiteral("background-%1.jpg").arg(QDateTime::currentMSecsSinceEpoch());
    if (!img.save(QDir(pictureDir()).filePath(name), "JPG", 90)) {
        setLastError(tr("The picture could not be kept."));
        return false;
    }
    AppSettings::instance().setValue(kPictureKey, name);
    AppSettings::instance().save();
    if (!old.isEmpty()) {
        QFile::remove(old);
    }
    m_displayPicture = img;
    qCInfo(lcMobile).noquote() << "display picture" << img.width() << "x" << img.height();
    emit displayPictureChanged();
    return true;
}

void MobileEngine::removeDisplayPicture()
{
    const QString old = picturePath();
    if (old.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(kPictureKey, QString());
    AppSettings::instance().save();
    QFile::remove(old);
    m_displayPicture = QImage();
    qCInfo(lcMobile) << "display picture removed";
    emit displayPictureChanged();
}

} // namespace AetherSDR::mobile
