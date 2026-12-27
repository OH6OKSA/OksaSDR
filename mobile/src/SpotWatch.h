#pragma once

#include "WatchedSpot.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

class QNetworkAccessManager;

namespace AetherSDR {
class DxClusterClient;
struct DxSpot;
}

namespace AetherSDR::mobile {

// The public spot sources read by this program itself, with no radio
// (roadmap 563): what OksaSDR Alert listens to while no radio is connected,
// in the background without a window, and in the sender for closed iPhones.
// It judges nothing: SpotRules does.
class SpotWatch : public QObject {
    Q_OBJECT

public:
    struct Feeds {
        QString host;             // "" no cluster
        quint16 port{7300};
        QString login;            // with an SSID of its own: a cluster lets a call on once
        QStringList afterLogin;   // skimmer spots and the like
        bool pota{false};
        bool wwff{false};

        bool operator==(const Feeds&) const = default;
        bool any() const { return (!host.isEmpty() && !login.isEmpty()) || pota || wwff; }
    };

    explicit SpotWatch(QObject* parent = nullptr);
    ~SpotWatch() override;

    // Starts, changes or (nothing wanted) stops.
    void setFeeds(const Feeds& feeds);
    const Feeds& feeds() const { return m_feeds; }
    bool running() const { return m_feeds.any(); }

    // The sources heard from now, for a line on the screen.
    QStringList hearing() const;
    int spotsSeen() const { return m_seen; }

    void setAgent(const QByteArray& agent) { m_agent = agent; }
    // Development: other addresses for the lists.
    void setParkUrl(const QString& program, const QString& url) { m_parkUrls.insert(program, url); }

signals:
    void spot(const AetherSDR::mobile::WatchedSpot& spot);
    void stateChanged();

private:
    void onClusterSpot(const DxSpot& s);
    void readParks();

    Feeds m_feeds;
    DxClusterClient* m_cluster{nullptr};
    bool m_clusterOn{false};
    QNetworkAccessManager* m_net{nullptr};
    QTimer m_parkTimer;
    QHash<QString, QString> m_parkUrls;
    QHash<QString, QSet<QString>> m_parkKnown;   // the ids of a program's last list
    QSet<QString> m_parkRead;                     // programs whose last read went well
    QByteArray m_agent{"OksaSDR"};
    int m_seen{0};
};

} // namespace AetherSDR::mobile
