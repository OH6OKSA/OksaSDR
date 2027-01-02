#include "SpotWatch.h"

#include "RenewedNet.h"
#include "core/DxClusterClient.h"
#include "core/DxSpot.h"
#include "core/SpotModeResolver.h"

#include <QDateTime>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// Once a minute, as the app does with a radio: volunteers keep the lists.
constexpr int kParkPollMs = 60 * 1000;
constexpr int kAfterLoginMs = 1500;
} // namespace

SpotWatch::SpotWatch(QObject* parent)
    : QObject(parent)
{
    m_parkUrls = {{QStringLiteral("POTA"), QStringLiteral("https://api.pota.app/spot/activator")},
                  {QStringLiteral("WWFF"), QStringLiteral("https://spots.wwff.co/static/spots.json")}};
    m_parkTimer.setInterval(kParkPollMs);
    connect(&m_parkTimer, &QTimer::timeout, this, &SpotWatch::readParks);
}

SpotWatch::~SpotWatch() = default;

void SpotWatch::setFeeds(const Feeds& feeds)
{
    if (feeds == m_feeds) {
        return;
    }
    const Feeds before = m_feeds;
    m_feeds = feeds;

    const bool wantCluster = !feeds.host.isEmpty() && !feeds.login.isEmpty();
    const bool sameCluster = before.host == feeds.host && before.port == feeds.port && before.login == feeds.login
        && before.afterLogin == feeds.afterLogin;
    if (m_cluster && (!wantCluster || !sameCluster)) {
        m_cluster->disconnect();
        m_clusterOn = false;
    }
    if (wantCluster && !(m_cluster && sameCluster)) {
        if (!m_cluster) {
            m_cluster = new DxClusterClient(this);
            // The app's own cluster page keeps its log and its commands.
            m_cluster->setLogFileName(QStringLiteral("alertwatch.log"));
            m_cluster->setStartupCommandsKey(QStringLiteral("MobileAlertStartupCommands"));
            m_cluster->initialize();
            connect(m_cluster, &DxClusterClient::spotReceived, this, &SpotWatch::onClusterSpot);
            connect(m_cluster, &DxClusterClient::connected, this, [this] {
                m_clusterOn = true;
                qCInfo(lcMobile).noquote() << "alert watch: cluster" << m_feeds.host << "connected";
                QTimer::singleShot(kAfterLoginMs, this, [this] {
                    if (m_clusterOn) {
                        for (const QString& command : std::as_const(m_feeds.afterLogin)) {
                            m_cluster->sendCommand(command);
                        }
                    }
                });
                emit stateChanged();
            });
            connect(m_cluster, &DxClusterClient::disconnected, this, [this] {
                if (m_clusterOn) {
                    m_clusterOn = false;
                    qCInfo(lcMobile) << "alert watch: cluster gone, it is tried again";
                    emit stateChanged();
                }
            });
        }
        m_cluster->connectToCluster(feeds.host, feeds.port, feeds.login);
    }

    for (const auto& [program, on] : {std::pair{QStringLiteral("POTA"), feeds.pota}, std::pair{QStringLiteral("WWFF"), feeds.wwff}}) {
        if (!on) {
            m_parkKnown.remove(program);
            m_parkRead.remove(program);
        }
    }
    if (feeds.pota || feeds.wwff) {
        m_parkTimer.start();
        readParks();
    } else {
        m_parkTimer.stop();
    }
    qCInfo(lcMobile).noquote() << "alert watch:" << (wantCluster ? QStringLiteral("cluster") : QStringLiteral("no cluster"))
                               << (feeds.pota ? "POTA" : "") << (feeds.wwff ? "WWFF" : "");
    emit stateChanged();
}

QStringList SpotWatch::hearing() const
{
    QStringList list;
    if (m_clusterOn) {
        list << QStringLiteral("Cluster");
        if (!m_feeds.afterLogin.isEmpty()) {
            list << QStringLiteral("RBN");
        }
    }
    for (const QString& program : {QStringLiteral("POTA"), QStringLiteral("WWFF")}) {
        if (m_parkRead.contains(program)) {
            list << program;
        }
    }
    return list;
}

void SpotWatch::onClusterSpot(const DxSpot& s)
{
    WatchedSpot w;
    w.call = s.dxCall.trimmed().toUpper();
    w.mhz = s.freqMhz;
    w.spotter = s.spotterCall.trimmed().toUpper();
    w.source = w.spotter.endsWith(QLatin1String("-#")) ? QStringLiteral("RBN") : QStringLiteral("Cluster");
    w.summit = summitInComment(s.comment);
    w.park = parkInComment(s.comment);
    w.mode = SpotModeResolver::extractSpotModeFromComment(s.comment).toUpper();
    if (w.mode.isEmpty()) {
        w.mode = modeByDigitalFrequency(s.freqMhz);
    }
    if (w.mode.isEmpty()) {
        w.mode = SpotModeResolver::inferSpotModeFromBand(s.freqMhz).toUpper();
    }
    if (w.call.isEmpty() || w.mhz <= 0.0) {
        return;
    }
    ++m_seen;
    emit spot(w);
}

void SpotWatch::readParks()
{
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
    }
    for (const auto& [program, on] : {std::pair{QStringLiteral("POTA"), m_feeds.pota}, std::pair{QStringLiteral("WWFF"), m_feeds.wwff}}) {
        if (!on) {
            continue;
        }
        QNetworkRequest request{QUrl(m_parkUrls.value(program))};
        request.setHeader(QNetworkRequest::UserAgentHeader, m_agent);
        request.setTransferTimeout(15000);
        QNetworkReply* reply = m_net->get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, program = program] {
            reply->deleteLater();
            renewAfterTimeout(reply, m_net);
            if (!(program == QLatin1String("POTA") ? m_feeds.pota : m_feeds.wwff)) {
                return;   // turned off meanwhile
            }
            const bool was = m_parkRead.contains(program);
            const ParkList list = reply->error() == QNetworkReply::NoError
                ? readParkList(program, reply->readAll(), QDateTime::currentMSecsSinceEpoch())
                : ParkList{};
            if (list.listed < 0) {
                if (was) {
                    m_parkRead.remove(program);
                    qCInfo(lcMobile).noquote() << "alert watch:" << program << "not read:" << reply->errorString();
                    emit stateChanged();
                }
                return;
            }
            // What the last list had is not news; ids gone from it are let go.
            QSet<QString> ids;
            const QSet<QString> known = m_parkKnown.value(program);
            for (const auto& [id, s] : list.spots) {
                ids.insert(id);
                if (!known.contains(id)) {
                    ++m_seen;
                    WatchedSpot w = s;
                    w.old = !m_parkKnown.contains(program);   // the first list
                    emit spot(w);
                }
            }
            m_parkKnown.insert(program, ids);
            if (!was) {
                m_parkRead.insert(program);
                qCInfo(lcMobile).noquote() << "alert watch:" << program << "read," << list.listed << "activations";
                emit stateChanged();
            }
        });
    }
}

} // namespace AetherSDR::mobile
