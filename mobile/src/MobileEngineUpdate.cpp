// A newer version (roadmap 111): a copy no store updates reads GitHub's
// latest release once at start and then about once a day, and offers a newer
// one. Linux and Windows download the new AppImage or zip in the browser.
// Android's copies installed from an APK go to Google Play from build 282 on
// (roadmap 525, the user: the APK leaves GitHub): Play's copy has the same
// signing key, so it installs over this one and the settings stay. The
// release needs no .apk for the notice. Nothing is downloaded or installed
// by the app itself.
//
// iOS, iPadOS and the Mac update through TestFlight (later the App Store),
// so those are built without it (AETHER_MOBILE_UPDATE_CHECK). The Android
// program is the same from GitHub and from Google Play: installed by Play it
// has no check, as Play updates it and its rules allow no other way (548). A Linux build gets it
// once Linux builds are release assets with their own tag.
//
// Development: OKSASDR_UPDATE_CHECK=1 turns it on in any build,
// OKSASDR_UPDATE_STORE=1 gives Android's notice on a desktop,
// OKSASDR_UPDATE_OWN_BETA=N stands in for the app's own beta and
// OKSASDR_UPDATE_URL for GitHub's address (a stand-in answer).

#include "MobileEngine.h"
#include "MobileWorkspace.h"
#include "StoreCopy.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSysInfo>
#include <QUrl>
#if defined(Q_OS_ANDROID)
#include <QCoreApplication>
#include <QJniObject>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kUpdateCheckKey = QStringLiteral("MobileUpdateCheck");
const QString kUpdateDismissedKey = QStringLiteral("MobileUpdateDismissed");
const QString kUpdateCheckedKey = QStringLiteral("MobileUpdateCheckedUtc");
// The first read a while after start (the radio's connection first), then
// about once a day: at most a few of GitHub's 60 requests an hour.
constexpr int kFirstCheckMs = 15000;
constexpr qint64 kCheckIntervalSec = 24 * 3600;
// Back in front after a night: read again if the last read is this old.
constexpr qint64 kRecheckOnResumeSec = 12 * 3600;

#if defined(AETHER_MOBILE_UPDATE_CHECK)
// OKSASDR_FROM_PLAY=1 stands in for Play's copy on a desktop.
bool installedFromPlay()
{
#if defined(Q_OS_ANDROID)
    const bool play = QJniObject::callStaticMethod<jboolean>("fi/oh6oksa/oksasdr/Platform", "installedFromPlay",
                                                             "(Landroid/content/Context;)Z",
                                                             QNativeInterface::QAndroidApplication::context().object());
#else
    const bool play = qEnvironmentVariableIntValue("OKSASDR_FROM_PLAY") == 1;
#endif
    if (play) {
        qCInfo(lcMobile) << "updates: installed from Google Play, which updates the app";
    }
    return play;
}

// Windows (roadmap 526): the Microsoft Store updates its own copy.
bool installedFromMicrosoft()
{
    if (storeCopy()) {
        qCInfo(lcMobile) << "updates: installed from the Microsoft Store, which updates the app";
    }
    return storeCopy();
}
#endif

// Where Android's new versions come from; the page knows them by it.
const QString kPlayPage = QStringLiteral("https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr");

bool updatesInPlay()
{
#if defined(Q_OS_ANDROID)
    return true;
#else
    return qEnvironmentVariableIntValue("OKSASDR_UPDATE_STORE") == 1;
#endif
}

QUrl latestReleaseUrl()
{
    const QString dev = qEnvironmentVariable("OKSASDR_UPDATE_URL");
    return QUrl(dev.isEmpty() ? QStringLiteral("https://api.github.com/repos/OH6OKSA/OksaSDR/releases/latest") : dev);
}
} // namespace

QObject* MobileEngine::workspace() const
{
    return m_workspace;
}

bool MobileEngine::updateCheckBuilt() const
{
#if defined(AETHER_MOBILE_UPDATE_CHECK)
    static const bool fromStore = installedFromPlay() || installedFromMicrosoft();
    return !fromStore;
#else
    return qEnvironmentVariableIntValue("OKSASDR_UPDATE_CHECK") == 1;
#endif
}

QString MobileEngine::updateStorePage() const
{
    return storePage();
}

int MobileEngine::ownBeta() const
{
    const int dev = qEnvironmentVariableIntValue("OKSASDR_UPDATE_OWN_BETA");
    if (dev > 0) {
        return dev;
    }
    bool ok = false;
    const int n = QStringLiteral(AETHER_MOBILE_BUILD_NUMBER).toInt(&ok);
    return ok ? n : 0;
}

// This APK's versionCode, the CI run that built it (roadmap 133); 0 where
// unknown (a desktop build, which only checks with OKSASDR_UPDATE_CHECK).
int MobileEngine::ownRun() const
{
    const int dev = qEnvironmentVariableIntValue("OKSASDR_UPDATE_OWN_RUN");
    if (dev > 0) {
        return dev;
    }
#if defined(AETHER_MOBILE_ANDROID_RUN)
    return AETHER_MOBILE_ANDROID_RUN;
#else
    return 0;
#endif
}

bool MobileEngine::updateCheck() const
{
    return AppSettings::instance().value(kUpdateCheckKey, QStringLiteral("True")).toString() == QLatin1String("True");
}

void MobileEngine::setUpdateCheck(bool on)
{
    if (on == updateCheck()) {
        return;
    }
    AppSettings::instance().setValue(kUpdateCheckKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    if (on) {
        checkForUpdate();
    } else {
        m_updateTimer.stop();
        m_updateStatus.clear();
    }
    emit updateChanged();
}

bool MobileEngine::updateOffered() const
{
    return m_updateBeta > 0
        && m_updateBeta > AppSettings::instance().value(kUpdateDismissedKey, QStringLiteral("0")).toString().toInt();
}

void MobileEngine::dismissUpdate()
{
    if (m_updateBeta <= 0) {
        return;
    }
    // Asked once per beta: the next one is offered again.
    AppSettings::instance().setValue(kUpdateDismissedKey, QString::number(m_updateBeta));
    AppSettings::instance().save();
    emit updateChanged();
}

void MobileEngine::setupUpdateCheck()
{
    if (!updateCheckBuilt()) {
        return;
    }
    m_updateTimer.setSingleShot(true);
    connect(&m_updateTimer, &QTimer::timeout, this, &MobileEngine::checkForUpdate);
    if (updateCheck()) {
        m_updateTimer.start(kFirstCheckMs);
    }
    // A phone keeps the app asleep for days: back in front, read again when
    // the last read is old.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive || !updateCheck() || m_updateTimer.isActive()) {
            return;
        }
        const qint64 last = AppSettings::instance().value(kUpdateCheckedKey, QStringLiteral("0")).toString().toLongLong();
        if (QDateTime::currentSecsSinceEpoch() - last > kRecheckOnResumeSec) {
            m_updateTimer.start(5000);
        }
    });
}

void MobileEngine::checkForUpdate()
{
    if (!updateCheckBuilt() || !updateCheck() || !m_onlineLogNet) {
        return;
    }
    requestLatestRelease(false);
}

void MobileEngine::checkForUpdateNow()
{
    if (!updateCheckBuilt() || !m_onlineLogNet || m_updateChecking) {
        return;
    }
    qCInfo(lcMobile) << "update check: asked now";
    m_updateChecking = true;
    m_updateStatus = tr("Checking for a new version…");
    emit updateChanged();
    requestLatestRelease(true);
}

void MobileEngine::requestLatestRelease(bool asked)
{
    QNetworkRequest req(latestReleaseUrl());
    // A plain name, nothing about the user (GitHub wants a User-Agent).
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OksaSDR"));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(20000);
    QNetworkReply* reply = m_onlineLogNet->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, asked] {
        reply->deleteLater();
        m_updateChecking = false;
        // The next read in a day, whatever this one gave (with the daily
        // check On; one asked by hand does not start it).
        if (!asked || updateCheck()) {
            m_updateTimer.start(static_cast<int>(kCheckIntervalSec * 1000));
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            const QString why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : reply->errorString();
            qCInfo(lcMobile).noquote() << "update check: not read -" << why;
            m_updateStatus = asked ? tr("Not read (%1).").arg(why) : tr("Not read (%1); tried again later.").arg(why);
            emit updateChanged();
            return;
        }
        readLatestRelease(reply->readAll());
    });
}

void MobileEngine::readLatestRelease(const QByteArray& body)
{
    AppSettings::instance().setValue(kUpdateCheckedKey, QString::number(QDateTime::currentSecsSinceEpoch()));
    AppSettings::instance().save();
    const QJsonObject release = QJsonDocument::fromJson(body).object();
    // Roadmap 525: N is the one build number of every platform (TestFlight's)
    // from build 271 on. The tag keeps its old form: the apps already
    // installed (up to beta 154) look for it, and 271 is newer than 154.
    static const QRegularExpression tagRe(QStringLiteral("^android-beta-(\\d+)$"));
    const QRegularExpressionMatch m = tagRe.match(release.value(QStringLiteral("tag_name")).toString());
    const QString checked = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
    if (!m.hasMatch()) {
        // Not an Android beta (a release of another kind on top): nothing to
        // offer, nothing wrong.
        qCInfo(lcMobile).noquote() << "update check: the latest release is not an Android beta -"
                                   << release.value(QStringLiteral("tag_name")).toString();
        m_updateStatus = tr("Build %1; checked %2.").arg(ownBeta()).arg(checked);
        emit updateChanged();
        return;
    }
    const int latest = m.captured(1).toInt();
    // This device's file: the AppImage for this processor on Linux (roadmap
    // 280: OksaSDR-linux-…-x86_64.AppImage), the zip for this build's
    // processor on Windows (roadmap 401: OksaSDR-windows-…-x64.zip; the x64
    // build on an ARM PC too). Android has none: its page in Google Play.
#if defined(Q_OS_WIN)
    const QString fileEnd = QSysInfo::buildCpuArchitecture() == QLatin1String("arm64") ? QStringLiteral("-arm64.zip")
                                                                                       : QStringLiteral("-x64.zip");
#else
    const QString fileEnd = QStringLiteral("-%1.AppImage").arg(QSysInfo::currentCpuArchitecture());
#endif
    QString apk = updatesInPlay() ? kPlayPage : QString();
    for (const QJsonValue& v : release.value(QStringLiteral("assets")).toArray()) {
        const QString url = v.toObject().value(QStringLiteral("browser_download_url")).toString();
        if (apk.isEmpty() && url.endsWith(fileEnd)) {
            apk = url;
            break;
        }
    }
    const QString page = release.value(QStringLiteral("html_url")).toString();
    const int own = ownBeta();
    // The release's build: the CI writes "android_run: N" (an HTML comment,
    // unseen on the page) into its notes from beta 113 on (roadmap 133). A
    // preview's APK has the beta number of the release that follows it, so
    // only the run tells the released build is newer.
    static const QRegularExpression runRe(QStringLiteral("android_run:\\s*(\\d+)"));
    const QRegularExpressionMatch rm = runRe.match(release.value(QStringLiteral("body")).toString());
    const int latestRun = rm.hasMatch() ? rm.captured(1).toInt() : 0;
    const int myRun = ownRun();
    qCInfo(lcMobile).noquote() << "update check: latest Android beta" << latest << ", this is beta" << own
                               << QStringLiteral("(run %1, this run %2)").arg(latestRun).arg(myRun)
                               << (apk.isEmpty() ? QStringLiteral("(no *%1 listed)").arg(fileEnd) : QString());
    const bool newerBeta = latest > own && own > 0;
    const bool newerBuild = latest == own && own > 0 && latestRun > 0 && myRun > 0 && latestRun > myRun;
    if ((newerBeta || newerBuild) && !apk.isEmpty()) {
        m_updateBeta = latest;
        m_updateSameBeta = newerBuild;
        m_updateApkUrl = apk;
        m_updateNotesUrl = page;
        m_updateStatus = newerBuild
                             ? tr("The released build %1 is out (this one is its preview); checked %2.").arg(latest).arg(checked)
                             : tr("Build %1 is out (this is build %2); checked %3.").arg(latest).arg(own).arg(checked);
    } else {
        m_updateBeta = 0;
        m_updateSameBeta = false;
        m_updateApkUrl.clear();
        m_updateNotesUrl.clear();
        m_updateStatus = tr("Build %1 is the newest; checked %2.").arg(own).arg(checked);
    }
    qCInfo(lcMobile).noquote() << "update check:"
                               << (m_updateBeta == 0 ? "nothing to offer" : m_updateSameBeta ? "offered, a newer build of this beta" : "offered, a newer beta");
    emit updateChanged();
}

} // namespace AetherSDR::mobile
