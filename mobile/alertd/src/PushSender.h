// Hands an alert to Apple's or Google's push service. Neither key leaves
// this object, and no push address is written to the log.
#pragma once

#include "AlertDesk.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>

namespace AetherSDR::alertd {

class PushSender : public QObject {
    Q_OBJECT

public:
    struct Keys {
        QByteArray appleKey;      // the .p8 file's text
        QString appleKeyId;
        QString appleTeamId;
        QString appleTopic;       // the app's bundle id
        QByteArray googleAccount; // the service account's JSON
        // Development: other addresses.
        QString appleHost{QStringLiteral("https://api.push.apple.com")};
        QString googleHost{QStringLiteral("https://fcm.googleapis.com")};
        QString googleTokenUrl{QStringLiteral("https://oauth2.googleapis.com/token")};
    };

    explicit PushSender(const Keys& keys, QObject* parent = nullptr);

    bool appleReady() const { return !m_keys.appleKey.isEmpty(); }
    bool googleReady() const { return !m_account.isEmpty(); }

    void send(const Device& device, const AlertNote& note);
    // Pushes whose answer has not come yet.
    int underWay() const { return m_underWay; }

signals:
    // Accepted by the service, and how long after the spot was heard.
    void accepted(const QString& platform, qint64 afterMs);
    void refused(const QString& platform, int status, const QString& reason);
    // The app is gone from the device, or the address was never right.
    void gone(const QString& deviceId);

private:
    struct Waiting {
        QString deviceId;
        QString token;
        AlertNote note;
        int tries{0};
    };

    void sendApple(const Waiting& w);
    void sendGoogle(const Waiting& w);
    void finished(QNetworkReply* reply, const QString& platform, Waiting w);
    QByteArray appleToken();
    void askGoogleToken();

    Keys m_keys;
    QJsonObject m_account;
    QNetworkAccessManager* m_net;
    QByteArray m_appleToken;
    qint64 m_appleTokenMs{0};
    QByteArray m_googleToken;
    qint64 m_googleTokenEndsMs{0};
    bool m_askingGoogle{false};
    int m_underWay{0};
    QList<Waiting> m_waitingForGoogle;
};

} // namespace AetherSDR::alertd
