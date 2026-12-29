#pragma once

// An antenna rotator on the operator's network (roadmap 184: Sergio Landoni
// LU7YS, Mohammed Alkhayarin A71AT, Dave Marcus KM7BVA). One object for the
// ways a rotator is reached:
//   web         a controller with a web interface of its own (LU7YS's:
//               GET /api/rotor/status, POST /api/rotor/command);
//   pst         PstRotator / PstRotatorAz on a PC (UDP 12000, answers on 12001);
//   hamlib      Hamlib's rotctld (TCP 4533);
//   greenheron  Green Heron's Everyware server (TCP 10000).
//
// The antenna turns only on the operator's own press: nothing here starts a
// turn by itself, and none is tried again. What is shown is what the
// controller says: a heading that is not known is not 0, and a turn that was
// accepted is not yet a movement. Read only while the app is on screen.

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVariantMap>

class QNetworkAccessManager;
class QNetworkReply;
class QTcpSocket;
class QTimer;
class QUdpSocket;

namespace AetherSDR {
class GreenHeronModel;
}

namespace AetherSDR::mobile {

class Rotator : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)

public:
    struct Setup {
        QString kind;      // "" = none
        QString name;      // the operator's own ("Tower 1")
        QString address;   // "host" or "host:port"
        QString device;    // greenheron: which of the server's rotators; empty = the first
    };
    explicit Rotator(QObject* parent = nullptr);
    ~Rotator() override;

    void setSetup(const Setup& setup);
    // On screen or not: behind other apps nothing is read. A turn whose
    // controller wants the command renewed ends then by itself.
    void setActive(bool active);

    // set, name, kind, link ("off" / "connecting" / "on" / "lost"), known,
    // heading (degrees), moving, target (-1 = none), fault, blocked (why it
    // cannot be turned now), canStop, note (what became of the last press),
    // noteBad, from / to (the limits; both 0 when not told).
    QVariantMap state() const;
    // On its way to a heading asked for here.
    bool turning() const { return m_target >= 0.0; }

    // The operator's press. False with the reason in note.
    Q_INVOKABLE bool turnTo(double azimuth);
    Q_INVOKABLE void stop();

    static bool splitAddress(const QString& address, quint16 defaultPort, QString* host, quint16* port);
    // The answers' readers, for the tests.
    void readWebStatus(const QByteArray& json);
    void readPst(const QByteArray& line);
    void readHamlib(const QByteArray& line);

signals:
    void changed();

private:
    void open();
    void close();
    void poll();
    void heard();
    void setHeading(double degrees);
    void setMoving(bool moving);
    void sendWeb(const QString& act, double azimuth);
    void renewWeb();
    void sendPst(const QByteArray& inside);
    void sendHamlib(const QByteArray& line);
    void endTurn(const QString& note, bool bad);
    void say(const QString& note, bool bad);
    void tell();

    Setup m_setup;
    bool m_active{true};
    QString m_host;
    quint16 m_port{0};
    QString m_link{QStringLiteral("off")};
    bool m_known{false};
    double m_heading{0.0};
    bool m_moving{false};
    bool m_movedSinceTurn{false};
    double m_target{-1.0};
    QString m_fault;
    QString m_blocked;
    QString m_note;
    bool m_noteBad{false};
    double m_from{0.0};
    double m_to{0.0};
    bool m_autonomous{false};     // web: finishes a turn without renewing
    quint32 m_sid{0};
    quint32 m_seq{0};
    quint32 m_pid{0};
    bool m_webBusy{false};
    bool m_stopSent{false};
    int m_missed{0};
    double m_lastMovedHeading{0.0};
    QElapsedTimer m_turnClock;
    QElapsedTimer m_moveClock;
    QElapsedTimer m_heardClock;
    QTimer* m_poll{nullptr};
    QTimer* m_renew{nullptr};
    QNetworkAccessManager* m_net{nullptr};
    QUdpSocket* m_udp{nullptr};
    QTcpSocket* m_tcp{nullptr};
    QByteArray m_tcpIn;
    QList<char> m_hamlibAsked;    // 'p' or 'c' (a command), in order
    int m_hamlibLine{0};
    AetherSDR::GreenHeronModel* m_green{nullptr};
    QVariantMap m_last;
};

} // namespace AetherSDR::mobile
