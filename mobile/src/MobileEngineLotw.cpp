// Roadmap 5 (Ranjith Unnikrishnan VU2OY, GitHub #23): the QSOs LoTW has
// confirmed, so New DXCC can mean a DXCC not confirmed yet (the way DXCC
// counts) rather than one not worked. Confirmations come from two places:
// the logbooks the app reads already (Wavelog / Cloudlog, QRZ.com, the
// shared ADIF file: their LOTW_QSL_RCVD / QSL_RCVD, QsoEntry::confirmed),
// and LoTW itself with the account's user name and password, through ARRL's
// documented report query (lotw-help/developer-query-qsos-qsls):
// lotwreport.adi?login=&password=&qso_query=1&qso_qsl=yes&qso_qsldetail=yes
// &qso_qslsince=, which answers the confirmed QSOs as ADIF, its header's
// APP_LoTW_LASTQSL the date for the next read. The password stays in the
// platform's secure store and goes only to lotw.arrl.org over HTTPS.

#include "MobileEngine.h"

#include "QsoLog.h"
#include "SecureStore.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <algorithm>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QThread>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kLotwPasswordSecret = QStringLiteral("lotw_password");
const QString kLotwUserKey = QStringLiteral("MobileLotwUser");
const QString kLotwSinceKey = QStringLiteral("MobileLotwSince");
const QString kLotwReadKey = QStringLiteral("MobileLotwRead");     // the last read, yyyy-MM-dd
const QString kNeededConfirmedKey = QStringLiteral("MobileNewDxccConfirmed");

QString lotwBase()
{
    // A test can point it at a stand-in (the render tool's mock server).
    const QString test = qEnvironmentVariable("OKSASDR_TEST_LOTW_URL");
    return test.isEmpty() ? QStringLiteral("https://lotw.arrl.org/lotwuser/lotwreport.adi") : test;
}
} // namespace

void MobileEngine::setupLotw()
{
    m_lotwNet = new QNetworkAccessManager(this);
    // The confirmations read before, from the file (in a worker: a long log
    // has thousands).
    m_logReads.insert(QStringLiteral("lotw"));
    QThread* reader = QThread::create([this] {
        QList<QsoEntry> known = KnownLog::read(KnownLog::lotwPath());
        QMetaObject::invokeMethod(this, [this, known = std::move(known)]() mutable {
            m_lotwKnown = std::move(known);
            m_wkDirty = true;
            logReadDone(QStringLiteral("lotw"));
            if (!m_lotwKnown.isEmpty()) {
                qCInfo(lcMobile) << "LoTW:" << m_lotwKnown.size() << "confirmed QSOs read before";
            }
            emit qsoLogChanged();
            emit lotwChanged();
            // Once a day at most, a few seconds after the start: what LoTW
            // confirmed since the last read. Roadmap 320: confirmations
            // read before the app kept LoTW's own DXCC entity are read
            // whole once more, for the entity of each.
            const bool noEntity = !m_lotwKnown.isEmpty()
                && std::none_of(m_lotwKnown.cbegin(), m_lotwKnown.cend(), [](const QsoEntry& e) { return e.dxcc > 0; });
            const QString user = AppSettings::instance().value(kLotwUserKey).toString();
            const QString last = AppSettings::instance().value(kLotwReadKey).toString();
            if (!user.isEmpty() && (noEntity || last != QDate::currentDate().toString(Qt::ISODate))) {
                if (noEntity) {
                    qCInfo(lcMobile) << "LoTW: the confirmations read before have no DXCC entity of LoTW's: read whole once more";
                }
                QTimer::singleShot(8000, this, [this, noEntity] { lotwFetch(noEntity); });
            }
        }, Qt::QueuedConnection);
    });
    connect(reader, &QThread::finished, reader, &QObject::deleteLater);
    reader->start();
}

QVariantMap MobileEngine::lotw() const
{
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    const QString user = AppSettings::instance().value(kLotwUserKey).toString();
    return {{QStringLiteral("user"), user},
            {QStringLiteral("passwordSaved"), !user.isEmpty() && !loadSecret(kLotwPasswordSecret).isEmpty()},
            {QStringLiteral("reading"), m_lotwReading},
            {QStringLiteral("status"), m_lotwStatus},
            {QStringLiteral("statusKind"), m_lotwStatusKind},
            {QStringLiteral("count"), int(m_lotwKnown.size())},
            {QStringLiteral("read"), AppSettings::instance().value(kLotwReadKey).toString()},
            {QStringLiteral("dxcc"), confirmedDxccCount()}};
}

bool MobileEngine::newDxccConfirmed() const
{
    return AppSettings::instance().value(kNeededConfirmedKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setNewDxccConfirmed(bool on)
{
    if (on == newDxccConfirmed()) {
        return;
    }
    AppSettings::instance().setValue(kNeededConfirmedKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "New DXCC means" << (on ? "not confirmed" : "not worked");
    m_wkDirty = true;
    emit lotwChanged();
    emit qsoLogChanged();
}

void MobileEngine::setLotw(const QString& user, const QString& password)
{
    const QString u = user.trimmed();
    AppSettings::instance().setValue(kLotwUserKey, u);
    if (!password.isEmpty()) {
        saveSecret(kLotwPasswordSecret, password);
    }
    AppSettings::instance().save();
    qCInfo(lcMobile) << "LoTW: account saved" << (password.isEmpty() ? "(password kept)" : "(new password)");
    emit lotwChanged();
    if (!u.isEmpty() && !loadSecret(kLotwPasswordSecret).isEmpty()) {
        lotwFetch(m_lotwKnown.isEmpty());
    }
}

void MobileEngine::clearLotw()
{
    AppSettings::instance().remove(kLotwUserKey);
    AppSettings::instance().remove(kLotwSinceKey);
    AppSettings::instance().remove(kLotwReadKey);
    AppSettings::instance().save();
    removeSecret(kLotwPasswordSecret);
    KnownLog::remove(KnownLog::lotwPath());
    m_lotwKnown.clear();
    m_lotwStatus.clear();
    m_lotwStatusKind.clear();
    m_wkDirty = true;
    qCInfo(lcMobile) << "LoTW: account and confirmations forgotten";
    emit lotwChanged();
    emit qsoLogChanged();
}

void MobileEngine::lotwReadNow()
{
    lotwFetch(false);
}

void MobileEngine::lotwFetch(bool full)
{
    const QString user = AppSettings::instance().value(kLotwUserKey).toString();
    const QString password = loadSecret(kLotwPasswordSecret);
    if (m_lotwReading || user.isEmpty() || password.isEmpty()) {
        return;
    }
    const QString since = full || m_lotwKnown.isEmpty() ? QStringLiteral("1900-01-01")
                                                         : AppSettings::instance().value(kLotwSinceKey, QStringLiteral("1900-01-01")).toString();
    QUrl url(lotwBase());
    // Every value percent-encoded by hand: QUrlQuery leaves '+' and '&'
    // as they are, and a password with them would reach LoTW changed.
    const auto enc = [](const QString& v) { return QString::fromLatin1(QUrl::toPercentEncoding(v)); };
    url.setQuery(QStringLiteral("login=%1&password=%2&qso_query=1&qso_qsl=yes&qso_qsldetail=yes&qso_qslsince=%3")
                     .arg(enc(user), enc(password), enc(since)),
                 QUrl::StrictMode);
    QNetworkRequest req(url);
    req.setTransferTimeout(120000);
    m_lotwReading = true;
    m_lotwStatus = tr("Reading LoTW…");
    m_lotwStatusKind = QString();
    emit lotwChanged();
    // The query carries the password: only the date is logged.
    qCInfo(lcMobile).noquote() << "LoTW: reading confirmations since" << since;
    const bool incremental = since != QLatin1String("1900-01-01");
    QNetworkReply* reply = m_lotwNet->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, incremental] {
        reply->deleteLater();
        m_lotwReading = false;
        const QString body = QString::fromUtf8(reply->readAll());
        const int eoh = body.indexOf(QLatin1String("<eoh>"), 0, Qt::CaseInsensitive);
        if (reply->error() != QNetworkReply::NoError) {
            m_lotwStatusKind = QStringLiteral("failed");
            m_lotwStatus = tr("LoTW not reached (%1).").arg(reply->errorString());
            qCInfo(lcMobile).noquote() << "LoTW:" << reply->errorString();
            emit lotwChanged();
            return;
        }
        if (eoh < 0) {
            // LoTW answers a refused login with a page, not ADIF.
            m_lotwStatusKind = QStringLiteral("failed");
            m_lotwStatus = body.contains(QLatin1String("password"), Qt::CaseInsensitive)
                               ? tr("LoTW refused the user name or password.")
                               : tr("LoTW gave no confirmations list (it may be busy: try again later).");
            qCInfo(lcMobile).noquote() << "LoTW: no ADIF in the answer," << body.size() << "characters";
            emit lotwChanged();
            return;
        }
        // The date of the newest confirmation, for the next read.
        static const QRegularExpression lastQsl(QStringLiteral("<APP_LoTW_LASTQSL:\\d+>(\\d{4}-\\d{2}-\\d{2})"),
                                                QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch last = lastQsl.match(body.left(eoh));
        QList<QsoEntry> got;
        for (const QVariantMap& r : QsoLog::parseAdif(body)) {
            QVariantMap rec = r;
            rec.insert(QStringLiteral("CFM"), QStringLiteral("1"));   // qso_qsl=yes: confirmed only
            const QsoEntry e = QsoLog::entryOf(rec);
            if (!e.call.isEmpty()) {
                got.append(e);
            }
        }
        bool saved = false;
        if (incremental) {
            // Already held ones (re-sent at the edge of the date) once.
            QList<QsoEntry> fresh;
            for (const QsoEntry& e : got) {
                bool held = false;
                for (const QsoEntry& k : m_lotwKnown) {
                    if (k.call == e.call && k.band == e.band && k.date == e.date && k.time == e.time) {
                        held = true;
                        break;
                    }
                }
                if (!held) {
                    fresh.append(e);
                }
            }
            saved = fresh.isEmpty() || KnownLog::append(KnownLog::lotwPath(), fresh);
            m_lotwKnown.append(fresh);
            got = fresh;
        } else {
            saved = KnownLog::write(KnownLog::lotwPath(), got);
            m_lotwKnown = got;
        }
        if (last.hasMatch()) {
            AppSettings::instance().setValue(kLotwSinceKey, last.captured(1));
        }
        AppSettings::instance().setValue(kLotwReadKey, QDate::currentDate().toString(Qt::ISODate));
        AppSettings::instance().save();
        m_wkDirty = true;
        rebuildWorked();
        m_lotwStatusKind = saved ? QStringLiteral("ok") : QStringLiteral("failed");
        int notCurrent = 0;
        const int dxcc = confirmedDxccCount(&notCurrent);
        m_lotwStatus = tr("LoTW: %1 confirmed QSOs (%2 new). Confirmed DXCC: %3.")
                           .arg(QLocale().toString(qlonglong(m_lotwKnown.size())))
                           .arg(got.size())
                           .arg(dxcc);
        const qsizetype withEntity = std::count_if(m_lotwKnown.cbegin(), m_lotwKnown.cend(), [](const QsoEntry& e) { return e.dxcc > 0; });
        qCInfo(lcMobile).noquote() << "LoTW:" << m_lotwKnown.size() << "confirmed QSOs," << got.size() << "new; confirmed DXCC"
                                   << dxcc << "current and" << notCurrent << "deleted;" << withEntity
                                   << "with LoTW's own entity" << (incremental ? "(since the last read)" : "(all)");
        emit lotwChanged();
        emit qsoLogChanged();
    });
}

} // namespace AetherSDR::mobile
