#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace AetherSDR::mobile {

// This device with the sender of OksaSDR Alert (mobile/alertd; roadmap 563):
// Apple shows an alert of a closed app only when it comes through its own
// push service, so the sender judges the device's rules and calls it. The
// sender gets the push address and the rules, no name, callsign or address of
// the operator, and forgets all of it when this is turned off.
//
// The device is a random id and a random secret made here. What the sender
// has is sent again only when it changed, or after a day at a start.
class AlertPush : public QObject {
    Q_OBJECT

public:
    enum class State { Off, Asking, On, NoAddress, NoSender, Refused };

    explicit AlertPush(QObject* parent = nullptr);
    ~AlertPush() override;

    // Whether this kind of device can be called when the app is closed.
    static bool possible();

    // Off takes everything of this device off the sender, now or as soon as
    // it answers.
    void setWanted(bool on);
    bool wanted() const { return m_wanted; }

    // The rules and what they need, without the address (that is added here).
    void setBody(const QJsonObject& body);

    State state() const { return m_state; }
    // The push service's own word for giving no address; empty: no answer yet.
    QString addressError() const { return m_addressError; }
    // The sender has this device and answered lately.
    bool on() const { return m_state == State::On; }

    // The push service's address of this app on this device; empty with why.
    void setAddress(const QString& platform, const QString& token, const QString& why);

    // One test alert the whole way round.
    void test(std::function<void(bool)> done);
    // Only to the list for a while.
    void snooze(int minutes);
    // Whether the sender is at work now (asked before a local notification
    // is left to it).
    void ask(std::function<void(bool)> done);

signals:
    void stateChanged();
    // The platform code gets the address and answers with setAddress().
    void addressWanted();

private:
    void setState(State s);
    void soon(int ms) { m_timer.start(ms); }
    void work();
    void put();
    void remove();
    void askAddress();
    QNetworkReply* request(const QByteArray& verb, const QString& path, const QByteArray& body = {});
    QString secret();
    QByteArray fullBody() const;

    QNetworkAccessManager* m_net{nullptr};
    QTimer m_timer;
    QTimer m_addressTimer;   // no address yet: asked again
    int m_addressAsked{0};
    QString m_url;
    QJsonObject m_body;
    QString m_platform;
    QString m_token;
    QString m_addressError;
    State m_state{State::Off};
    bool m_wanted{false};
    bool m_busy{false};
    bool m_again{false};
    int m_failures{0};
};

} // namespace AetherSDR::mobile
