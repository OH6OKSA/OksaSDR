// The LoTW mark on the spots (issue 50): with By my log, a corner on the spot
// of a needed DXCC when the station has not uploaded to LoTW lately, so that
// of two stations of the same DXCC the one likely to confirm is called first.
// Off unless chosen (OH6OKSA, 2026-12-30, who also wanted it on needed DXCC
// only: on more than half of the spots it would not tell where to look).
//
// It needs ARRL's list of calls with their last upload, which ARRL offers to
// programs (lotw.arrl.org/lotw-help/developer-query-lotw-users/): fetched
// whole from ARRL by each device, only while By my log and the mark are on,
// about once a week. No callsign and nothing of the log is sent. LotwUsers
// knows what is in the list and when it is asked for.

#include "LotwUsers.h"
#include "MobileEngine.h"
#include "RenewedNet.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// This device's own (MobileEngineSetups.cpp): {outcome, failures, last, next}.
const QString kTryKey = QStringLiteral("MobileLotwUsers");
constexpr qint64 kMostBytes = 30LL * 1024 * 1024;
// Less than this is an error page, more is a list of another form.
constexpr qsizetype kPageBytes = 1024 * 1024;
constexpr qint64 kPauseMs = 60 * 1000;

QUrl listUrl()
{
    // A test can point it at a stand-in, as LoTW's report (MobileEngineLotw.cpp).
    const QString test = qEnvironmentVariable("OKSASDR_TEST_LOTW_USERS_URL");
    return QUrl(test.isEmpty() ? QStringLiteral("https://lotw.arrl.org/lotw-user-activity.csv") : test);
}

// In the cache: it can be fetched again, and does not belong in a backup.
QString listPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).filePath(QStringLiteral("lotw-user-activity.csv"));
}

bool writeList(const LotwUsers& list)
{
    const QString path = listPath();
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    const QByteArray content = list.fileContent();
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() && file.commit();
}

LotwListTry savedTry()
{
    const QJsonObject o = QJsonDocument::fromJson(AppSettings::instance().value(kTryKey).toString().toUtf8()).object();
    LotwListTry t;
    const int outcome = o.value(QStringLiteral("outcome")).toInt();
    if (outcome > LotwListTry::Never && outcome <= LotwListTry::Interrupted) {
        t.outcome = LotwListTry::Outcome(outcome);
        t.failures = o.value(QStringLiteral("failures")).toInt();
        t.lastMs = o.value(QStringLiteral("last")).toInteger();
        t.nextMs = o.value(QStringLiteral("next")).toInteger();
    }
    return t;
}

void saveTry(const LotwListTry& t)
{
    const QJsonObject o{{QStringLiteral("outcome"), int(t.outcome)}, {QStringLiteral("failures"), t.failures},
                        {QStringLiteral("last"), t.lastMs}, {QStringLiteral("next"), t.nextMs}};
    AppSettings::instance().setValue(kTryKey, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}

QString day(qint64 ms)
{
    return QDateTime::fromMSecsSinceEpoch(ms).date().toString(Qt::ISODate);
}
} // namespace

void MobileEngine::setupLotwUsers()
{
    connect(&m_lotwUsersTimer, &QTimer::timeout, this, [this] { updateLotwUsers(); });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            updateLotwUsers();
        }
    });
    // The file is read at once, so that the spots have their corners; ARRL is
    // asked, when it is time, once the start is over.
    m_lotwUsersMayAsk = false;
    updateLotwUsers();
    QTimer::singleShot(8000, this, [this] {
        m_lotwUsersMayAsk = true;
        updateLotwUsers();
    });
}

// What should be going on now, whatever changed: the choices in Setup, a
// setup applied, the hour or the app back in view. byUser: the user turned it
// on just now, and does not wait for a list that has never come.
void MobileEngine::updateLotwUsers(bool byUser)
{
    if (m_first) {   // one list for both radios (413 a)
        m_first->updateLotwUsers(byUser);
        return;
    }
    if (!spotLotwOn()) {
        m_lotwUsersTimer.stop();
        m_lotwUsersAsk = false;
        const bool had = m_lotwUsers || m_lotwUsersBusy;
        ++m_lotwUsersGeneration;   // what a worker or a reply still brings is dropped
        if (m_lotwUsersReply) {
            m_lotwUsersReply->abort();
        }
        m_lotwUsersBusy = false;
        m_lotwUsersRead = false;
        m_lotwUsers.reset();
        if (had) {
            announceLotwUsers();
        }
        return;
    }
    if (!m_lotwUsersTimer.isActive()) {
        m_lotwUsersTimer.start(60 * 60 * 1000);
    }
    m_lotwUsersAsk = m_lotwUsersAsk || byUser;
    // It became too old while the app runs, or the day changed.
    const bool usable = lotwUsersUsable();
    if (usable != m_lotwUsersShown) {
        announceLotwUsers();
    }
    if (m_lotwUsersBusy) {
        return;
    }
    if (!m_lotwUsersRead) {
        readLotwUsersFile();
        return;
    }
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    const bool inView = state == Qt::ApplicationActive || state == Qt::ApplicationInactive;
    const bool wanted = (m_lotwUsersAsk && !m_lotwUsers)
        || savedTry().due(QDateTime::currentMSecsSinceEpoch(), m_lotwUsers != nullptr);
    if (wanted && m_lotwUsersMayAsk && inView) {
        fetchLotwUsers();
    } else if (m_lotwUsers) {
        m_lotwUsersAsk = false;
    }
}

void MobileEngine::readLotwUsersFile()
{
    m_lotwUsersBusy = true;
    const int generation = m_lotwUsersGeneration;
    QThread* reader = QThread::create([this, generation] {
        QFile file(listPath());
        QString problem;
        const bool there = file.exists();
        std::shared_ptr<const LotwUsers> list;
        if (there && file.open(QIODevice::ReadOnly)) {
            list = LotwUsers::readFile(file.readAll(), &problem);
        }
        QMetaObject::invokeMethod(this, [this, generation, there, problem, list = std::move(list)] {
            if (generation != m_lotwUsersGeneration) {
                return;
            }
            m_lotwUsersBusy = false;
            m_lotwUsersRead = true;
            m_lotwUsers = list;
            if (list) {
                qCInfo(lcMobile).noquote() << "LoTW mark: the list of" << list->made().toString(Qt::ISODate) << "read," << list->rows() << "calls";
            } else if (there) {
                qCInfo(lcMobile).noquote() << "LoTW mark: the list kept here cannot be used:" << problem;
            }
            announceLotwUsers();
            updateLotwUsers();
        }, Qt::QueuedConnection);
    });
    connect(reader, &QThread::finished, reader, &QObject::deleteLater);
    reader->start();
    emit spotLotwChanged();
}

void MobileEngine::fetchLotwUsers()
{
    // Not twice within a minute, whoever asks.
    if (lotwUsersPause()) {
        return;
    }
    m_lotwUsersAsk = false;
    m_lotwUsersAsked.start();
    // The minute over: Update now works again, and what the user turned on
    // meanwhile is asked for.
    QTimer::singleShot(kPauseMs + 100, this, [this] {
        emit spotLotwChanged();
        updateLotwUsers();
    });
    m_lotwUsersBusy = true;
    const LotwListTry before = savedTry();
    // Counted as interrupted until it has ended: an app closed in the middle would
    // else download it again at each start.
    saveTry(before.after(LotwListTry::Interrupted, QDateTime::currentMSecsSinceEpoch(), 0, 0));
    if (!m_lotwUsersNet) {
        m_lotwUsersNet = new QNetworkAccessManager(this);
    }
    QNetworkRequest req{listUrl()};
    req.setTransferTimeout(30000);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("OksaSDR/%1 (+https://github.com/OH6OKSA/OksaSDR)").arg(QGuiApplication::applicationVersion()));
    if (m_lotwUsers && m_lotwUsers->lastModified().isValid()) {
        req.setHeader(QNetworkRequest::IfModifiedSinceHeader, m_lotwUsers->lastModified());
    }
    qCInfo(lcMobile).noquote() << "LoTW mark: asking ARRL for the list"
                               << (m_lotwUsers ? QStringLiteral("(newer than %1)").arg(m_lotwUsers->made().toString(Qt::ISODate)) : QString());
    const int generation = m_lotwUsersGeneration;
    QNetworkReply* reply = m_lotwUsersNet->get(req);
    m_lotwUsersReply = reply;
    const auto body = std::make_shared<QByteArray>();
    const auto tooLong = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::readyRead, this, [reply, body, tooLong] {
        body->append(reply->readAll());
        if (body->size() > kMostBytes) {
            *tooLong = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, body, tooLong, before, generation] {
        reply->deleteLater();
        if (generation != m_lotwUsersGeneration) {
            return;   // turned off meanwhile
        }
        renewAfterTimeout(reply, m_lotwUsersNet);
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QDateTime modified = reply->header(QNetworkRequest::LastModifiedHeader).toDateTime();
        if (*tooLong) {
            qCInfo(lcMobile) << "LoTW mark: the answer is too long, not taken";
            lotwUsersAsked(before, LotwListTry::Refused);
            return;
        }
        if (status == 304 && m_lotwUsers) {
            qCInfo(lcMobile) << "LoTW mark: the list has not changed";
            const std::shared_ptr<const LotwUsers> list = m_lotwUsers;
            if (!QFile::exists(listPath())) {   // cleared by the system meanwhile
                QThread* writer = QThread::create([list] { writeList(*list); });
                connect(writer, &QThread::finished, writer, &QObject::deleteLater);
                writer->start();
            }
            lotwUsersAsked(before, LotwListTry::Unchanged);
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            qCInfo(lcMobile).noquote() << "LoTW mark: the list was not read:" << status << reply->errorString();
            lotwUsersAsked(before, status == 0 ? LotwListTry::NoAnswer : LotwListTry::Fault);
            return;
        }
        body->append(reply->readAll());
        const std::shared_ptr<const LotwUsers> held = m_lotwUsers;
        QThread* worker = QThread::create([this, body, modified, held, before, generation] {
            QString problem;
            int skipped = 0;
            std::shared_ptr<const LotwUsers> list = LotwUsers::read(
                *body, modified, LotwUsers::fewestRows(held.get(), QDateTime::currentDateTimeUtc()), &problem, &skipped);
            LotwListTry::Outcome outcome = body->size() < kPageBytes ? LotwListTry::Fault : LotwListTry::Refused;
            if (list && held && list->made() <= held->made()) {
                problem = QStringLiteral("it is no newer than the one held");
                outcome = LotwListTry::NotNewer;
                list = nullptr;
            } else if (list) {
                outcome = writeList(*list) ? LotwListTry::Saved : LotwListTry::Unsaved;
            }
            QMetaObject::invokeMethod(this, [this, list = std::move(list), outcome, problem, skipped, before, generation] {
                if (generation != m_lotwUsersGeneration) {
                    return;
                }
                if (list) {
                    m_lotwUsers = list;
                    qCInfo(lcMobile).noquote() << "LoTW mark: a new list of" << list->made().toString(Qt::ISODate) << "with" << list->rows()
                                               << "calls," << skipped << "rows left out"
                                               << (outcome == LotwListTry::Unsaved ? "(it could not be written to this device)" : "");
                } else {
                    qCInfo(lcMobile).noquote() << "LoTW mark: the new list was not taken:" << problem;
                }
                lotwUsersAsked(before, outcome);
            }, Qt::QueuedConnection);
        });
        connect(worker, &QThread::finished, worker, &QObject::deleteLater);
        worker->start();
    });
    emit spotLotwChanged();
}

// ARRL has been asked: what came of it, and when the next time is.
void MobileEngine::lotwUsersAsked(const LotwListTry& before, LotwListTry::Outcome outcome)
{
    m_lotwUsersBusy = false;
    const qint64 spread = QRandomGenerator::global()->bounded(LotwListTry::kSpreadMinMs, LotwListTry::kSpreadMaxMs);
    const LotwListTry now = before.after(outcome, QDateTime::currentMSecsSinceEpoch(),
                                         m_lotwUsers ? m_lotwUsers->made().toMSecsSinceEpoch() : 0, spread);
    saveTry(now);
    qCInfo(lcMobile).noquote() << "LoTW mark: the next check"
                               << QDateTime::fromMSecsSinceEpoch(now.nextMs).toString(Qt::ISODate);
    announceLotwUsers();
}

void MobileEngine::announceLotwUsers()
{
    m_lotwUsersShown = lotwUsersUsable();
    emit spotLotwChanged();
    if (!m_spotsNotifyTimer.isActive()) {
        m_spotsNotifyTimer.start();
    }
}

bool MobileEngine::lotwUsersUsable() const
{
    return m_lotwUsers && m_lotwUsers->fresh(QDateTime::currentDateTimeUtc());
}

bool MobileEngine::lotwUsersPause() const
{
    return m_lotwUsersAsked.isValid() && m_lotwUsersAsked.elapsed() < kPauseMs;
}

// The list for the spots; null while the mark is off, or without a list that
// is new enough.
std::shared_ptr<const LotwUsers> MobileEngine::lotwUsersForSpots() const
{
    const MobileEngine& keeper = m_first ? *m_first : *this;
    return spotLotwOn() && keeper.lotwUsersUsable() ? keeper.m_lotwUsers : nullptr;
}

void MobileEngine::spotLotwUpdateNow()
{
    if (m_first) {
        m_first->spotLotwUpdateNow();
        return;
    }
    if (spotLotwOn() && !m_lotwUsersBusy && m_lotwUsersRead) {
        qCInfo(lcMobile) << "LoTW mark: Update now";
        fetchLotwUsers();
    }
}

QVariantMap MobileEngine::spotLotw() const
{
    if (m_first) {
        return m_first->spotLotw();
    }
    const bool on = spotLotwOn();
    QStringList says;
    if (on) {
        const LotwListTry last = savedTry();
        if (m_lotwUsersBusy) {
            says << (m_lotwUsersReply ? tr("Reading ARRL's list…") : tr("Reading the list…"));
        }
        if (m_lotwUsers) {
            says << tr("ARRL's list of %1: %2 calls, %3 MB on this device.")
                        .arg(m_lotwUsers->made().date().toString(Qt::ISODate), QLocale().toString(qlonglong(m_lotwUsers->rows())),
                             QLocale().toString(double(m_lotwUsers->bytes()) / 1e6, 'f', 1));
        }
        if (!m_lotwUsersBusy) {
            if (!m_lotwUsers) {
                says << tr("No spot gets the mark: there is no list yet.");
            } else if (!lotwUsersUsable()) {
                says << tr("No spot gets the mark: the list is more than 30 days old.");
            }
            switch (last.outcome) {
            case LotwListTry::NoAnswer:
                says << tr("ARRL's server was not reached.");
                break;
            case LotwListTry::Fault:
                says << tr("ARRL's server did not give the list.");
                break;
            case LotwListTry::Refused:
                says << tr("The list ARRL gave last could not be used.");
                break;
            case LotwListTry::NotNewer:
                says << tr("ARRL has no newer list.");
                break;
            case LotwListTry::Interrupted:
                says << tr("The last check did not finish.");
                break;
            case LotwListTry::Unsaved:
                says << tr("The list could not be saved on this device.");
                break;
            default:
                break;
            }
            if (last.outcome != LotwListTry::Never) {
                says << tr("Checked %1, next check about %2.").arg(day(last.lastMs), day(last.dueMs(m_lotwUsers != nullptr)));
            }
        }
    }
    return {{QStringLiteral("on"), on}, {QStringLiteral("days"), spotLotwDays()},
            {QStringLiteral("canUpdate"), on && !m_lotwUsersBusy && !lotwUsersPause()}, {QStringLiteral("status"), says.join(QLatin1Char('\n'))}};
}

} // namespace AetherSDR::mobile
