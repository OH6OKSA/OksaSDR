#include "ShareText.h"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

void copyText(const QString& text)
{
    QGuiApplication::clipboard()->setText(text);
}

bool shareText(const QString&, const QString& text)
{
    copyText(text);
    return false;
}

bool shareFile(const QString&, const QString& path, const QString&)
{
    copyText(path);
    return false;
}

namespace {
QString s_savedReport;
}

QString savedReportPath()
{
    return s_savedReport;
}

// A desktop (the Linux AppImage, roadmap 379, Joe N9VX): the report is
// saved in Documents, where the operator finds it; the desktop's mail
// opens with it attached (xdg-email; Thunderbird, Evolution, KMail ...).
// No mail program, or it did not open: the folder opens instead, the page
// says where the file is. The address is copied either way: a webmail
// handler opened by xdg-email leaves the attachment out.
DeveloperMail sendToDeveloper(const QString& address, const QString& subject, const QString& body, const QString& path)
{
    copyText(address);
    s_savedReport.clear();
    QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        folder = QDir::homePath();
    }
    const QString name = QFileInfo(path).fileName();
    // Only the newest of a kind stays there (OksaSDR-log-*, OksaSDR-usage-*).
    const QString kind = name.section(QLatin1Char('-'), 0, 1) + QStringLiteral("-*.txt");
    for (const QString& old : QDir(folder).entryList({kind}, QDir::Files)) {
        QFile::remove(QDir(folder).filePath(old));
    }
    const QString saved = QDir(folder).filePath(name);
    if (path.isEmpty() || !QFile::copy(path, saved)) {
        qCWarning(lcMobile).noquote() << "developer mail: the report could not be saved in" << folder;
        return DeveloperMail::NotShown;
    }
    s_savedReport = saved;
    QProcess mail;
    mail.start(QStringLiteral("xdg-email"), {QStringLiteral("--subject"), subject, QStringLiteral("--body"), body,
                                             QStringLiteral("--attach"), saved, address});
    if (mail.waitForStarted(2000) && mail.waitForFinished(8000) && mail.exitStatus() == QProcess::NormalExit
        && mail.exitCode() == 0) {
        qCInfo(lcMobile).noquote() << "developer mail: the desktop's mail opened, the report saved as" << saved;
        return DeveloperMail::Mail;
    }
    qCInfo(lcMobile).noquote() << "developer mail: no mail opened (xdg-email:" << mail.exitCode() << mail.errorString()
                               << "), the report saved as" << saved;
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    return DeveloperMail::SavedFile;
}

QString deviceModel()
{
    return QSysInfo::currentCpuArchitecture();
}

} // namespace AetherSDR::mobile
