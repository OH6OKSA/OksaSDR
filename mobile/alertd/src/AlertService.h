// The parts put together: the public spots in, the devices' own rules, the
// pushes out, and figures of how it all goes.
#pragma once

#include "AlertDesk.h"
#include "DeviceBook.h"
#include "HttpDoor.h"
#include "PushSender.h"
#include "SpotWatch.h"
#include "core/CtyDatParser.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>

namespace AetherSDR::alertd {

class AlertService : public QObject {
    Q_OBJECT

public:
    struct Settings {
        QString dataFolder;
        QList<QPair<QString, quint16>> clusters;   // tried in turn
        QString login;
        QStringList afterLogin;
        bool pota{true};
        bool wwff{true};
        QHostAddress address;
        quint16 port{8080};
        PushSender::Keys keys;
        int statsEveryS{600};
        int silentMaxS{180};       // no cluster spot for so long: the next cluster
        QString potaUrl;           // development
        QString wwffUrl;
    };

    explicit AlertService(const Settings& settings, QObject* parent = nullptr);

    bool start();
    quint16 port() const { return m_door.port(); }

    HttpReply handle(const HttpRequest& request);
    void onSpot(const mobile::WatchedSpot& spot);
    void writeFigures();
    int pushesUnderWay() const { return m_push.underWay(); }

private:
    struct Figures {
        QHash<QString, int> spots;   // by source
        int alerts{0};
        QHash<QString, int> accepted;
        QHash<QString, int> refused; // "apple 410 Unregistered"
        int gone{0};
        QList<qint64> delaysMs;
        qint64 judgeUsMax{0};
        qint64 judgeUsAll{0};
        qint64 silentMsMax{0};
        int clusterTurns{0};
        int requests{0};
    };

    void useCluster(int index);
    void lookAfterCluster();
    bool tooMany(const QByteArray& from, bool newDevice);
    HttpReply putDevice(const QString& id, const HttpRequest& request);

    Settings m_settings;
    CtyDatParser m_cty;
    DeviceBook m_book;
    AlertDesk m_desk;
    PushSender m_push;
    mobile::SpotWatch m_watch;
    HttpDoor m_door;
    QTimer m_lookTimer;
    QTimer m_statsTimer;
    int m_cluster{0};
    qint64 m_lastClusterMs{0};
    qint64 m_lastSpotMs{0};
    qint64 m_startMs{0};
    qint64 m_cpuMsBefore{0};
    Figures m_figures;

    struct Caller {
        qint64 minuteMs{0};
        int inMinute{0};
        qint64 hourMs{0};
        int newInHour{0};
    };
    QHash<QByteArray, Caller> m_callers;   // in memory only, never written
    QHash<QString, qint64> m_testMs;
};

} // namespace AetherSDR::alertd
