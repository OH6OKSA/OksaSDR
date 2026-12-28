#include "PushSender.h"

#include "Jwt.h"
#include "RenewedNet.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

Q_DECLARE_LOGGING_CATEGORY(lcAlertd)

namespace AetherSDR::alertd {

namespace {
// Apple: not older than an hour, and not renewed more often than every 20 min.
constexpr qint64 kAppleTokenMs = 40LL * 60 * 1000;
constexpr qint64 kLateMs = 30LL * 60 * 1000;   // a spot older than this is no news
constexpr int kTriesMax = 3;
constexpr int kWaitingMax = 5000;

qint64 nowMs()
{
    return QDateTime::currentMSecsSinceEpoch();
}

QNetworkRequest jsonRequest(const QString& url, const QByteArray& bearer)
{
    QNetworkRequest r{QUrl(url)};
    r.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    r.setRawHeader("authorization", "Bearer " + bearer);
    r.setTransferTimeout(20000);
    r.setAttribute(QNetworkRequest::Http2AllowedAttribute, true);
    return r;
}

// What the app reads when the alert is tapped.
QJsonObject tapped(const AlertNote& n)
{
    return {{QStringLiteral("call"), n.call},
            {QStringLiteral("mhz"), QString::number(n.mhz, 'f', 6)},
            {QStringLiteral("mode"), n.mode},
            {QStringLiteral("at"), QString::number(n.atMs)}};
}
} // namespace

PushSender::PushSender(const Keys& keys, QObject* parent)
    : QObject(parent)
    , m_keys(keys)
    , m_account(QJsonDocument::fromJson(keys.googleAccount).object())
    , m_net(new QNetworkAccessManager(this))
{
    m_keys.googleAccount.clear();
    if (!m_keys.appleKey.isEmpty() && appleToken().isEmpty()) {
        m_keys.appleKey.clear();   // appleToken() said why
    }
}

void PushSender::send(const Device& device, const AlertNote& note)
{
    const Waiting w{device.id, device.token, note, 0};
    if (device.platform == QLatin1String("apple")) {
        sendApple(w);
    } else {
        sendGoogle(w);
    }
}

QByteArray PushSender::appleToken()
{
    if (!m_appleToken.isEmpty() && nowMs() - m_appleTokenMs < kAppleTokenMs) {
        return m_appleToken;
    }
    QByteArray why;
    m_appleTokenMs = nowMs();
    m_appleToken = signedJwt(JwtKind::Es256, m_keys.appleKey, {{QStringLiteral("kid"), m_keys.appleKeyId}},
                             {{QStringLiteral("iss"), m_keys.appleTeamId}, {QStringLiteral("iat"), m_appleTokenMs / 1000}}, &why);
    if (m_appleToken.isEmpty()) {
        qCWarning(lcAlertd).noquote() << "Apple's push key:" << why;
    }
    return m_appleToken;
}

void PushSender::sendApple(const Waiting& w)
{
    if (!appleReady()) {
        emit refused(QStringLiteral("apple"), 0, QStringLiteral("no key"));
        return;
    }
    QNetworkRequest r = jsonRequest(m_keys.appleHost + QStringLiteral("/3/device/") + w.token, appleToken());
    r.setRawHeader("apns-topic", m_keys.appleTopic.toLatin1());
    r.setRawHeader("apns-push-type", "alert");
    r.setRawHeader("apns-priority", "10");
    r.setRawHeader("apns-expiration", QByteArray::number((w.note.atMs + kLateMs) / 1000));
    // A second push for the same call and band takes the first one's place.
    r.setRawHeader("apns-collapse-id", (w.note.call + QLatin1Char(' ') + w.note.band).toUtf8().left(64));
    const QJsonObject body{{QStringLiteral("aps"),
                            QJsonObject{{QStringLiteral("alert"), QJsonObject{{QStringLiteral("title"), w.note.title},
                                                                              {QStringLiteral("body"), w.note.body}}},
                                        {QStringLiteral("sound"), QStringLiteral("default")},
                                        {QStringLiteral("category"), QStringLiteral("spotalert")},
                                        {QStringLiteral("thread-id"), QStringLiteral("spotalert")}}},
                           {QStringLiteral("spot"), tapped(w.note)}};
    ++m_underWay;
    QNetworkReply* reply = m_net->post(r, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, w] { finished(reply, QStringLiteral("apple"), w); });
}

void PushSender::askGoogleToken()
{
    if (m_askingGoogle) {
        return;
    }
    const qint64 now = nowMs() / 1000;
    QByteArray why;
    const QByteArray jwt = signedJwt(JwtKind::Rs256, m_account.value(QStringLiteral("private_key")).toString().toUtf8(),
                                     {{QStringLiteral("typ"), QStringLiteral("JWT")}},
                                     {{QStringLiteral("iss"), m_account.value(QStringLiteral("client_email")).toString()},
                                      {QStringLiteral("scope"), QStringLiteral("https://www.googleapis.com/auth/firebase.messaging")},
                                      {QStringLiteral("aud"), m_keys.googleTokenUrl},
                                      {QStringLiteral("iat"), now},
                                      {QStringLiteral("exp"), now + 3600}},
                                     &why);
    if (jwt.isEmpty()) {
        qCWarning(lcAlertd).noquote() << "Google's service account:" << why;
        m_waitingForGoogle.clear();
        m_account = {};
        return;
    }
    m_askingGoogle = true;
    QNetworkRequest r{QUrl(m_keys.googleTokenUrl)};
    r.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/x-www-form-urlencoded"));
    r.setTransferTimeout(20000);
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("urn:ietf:params:oauth:grant-type:jwt-bearer"));
    q.addQueryItem(QStringLiteral("assertion"), QString::fromLatin1(jwt));
    QNetworkReply* reply = m_net->post(r, q.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_askingGoogle = false;
        mobile::renewAfterTimeout(reply, m_net);
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        m_googleToken = o.value(QStringLiteral("access_token")).toString().toLatin1();
        const QList<Waiting> waiting = std::exchange(m_waitingForGoogle, {});
        if (m_googleToken.isEmpty()) {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            qCWarning(lcAlertd).noquote() << "Google gave no access:" << status << o.value(QStringLiteral("error")).toString();
            for (qsizetype i = 0; i < waiting.size(); ++i) {
                emit refused(QStringLiteral("google"), status, QStringLiteral("no access"));
            }
            return;
        }
        m_googleTokenEndsMs = nowMs() + (o.value(QStringLiteral("expires_in")).toInt(3600) - 300) * 1000LL;
        for (const Waiting& w : waiting) {
            sendGoogle(w);
        }
    });
}

void PushSender::sendGoogle(const Waiting& w)
{
    if (!googleReady()) {
        emit refused(QStringLiteral("google"), 0, QStringLiteral("no key"));
        return;
    }
    if (m_googleToken.isEmpty() || nowMs() >= m_googleTokenEndsMs) {
        m_googleToken.clear();
        if (m_waitingForGoogle.size() < kWaitingMax) {
            m_waitingForGoogle.append(w);
        }
        askGoogleToken();
        return;
    }
    // Data only: the app has none of Google's own libraries, which would show
    // a "notification" part by themselves. Its AlertReceiver.java does.
    QJsonObject data = tapped(w.note);
    data.insert(QStringLiteral("title"), w.note.title);
    data.insert(QStringLiteral("body"), w.note.body);
    const QJsonObject message{{QStringLiteral("token"), w.token},
                              {QStringLiteral("data"), data},
                              {QStringLiteral("android"),
                               QJsonObject{{QStringLiteral("priority"), QStringLiteral("HIGH")},
                                           {QStringLiteral("ttl"), QStringLiteral("%1s").arg(kLateMs / 1000)}}}};
    const QString url = m_keys.googleHost + QStringLiteral("/v1/projects/")
        + m_account.value(QStringLiteral("project_id")).toString() + QStringLiteral("/messages:send");
    ++m_underWay;
    QNetworkReply* reply = m_net->post(jsonRequest(url, m_googleToken),
                                      QJsonDocument(QJsonObject{{QStringLiteral("message"), message}}).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, w] { finished(reply, QStringLiteral("google"), w); });
}

void PushSender::finished(QNetworkReply* reply, const QString& platform, Waiting w)
{
    reply->deleteLater();
    --m_underWay;
    mobile::renewAfterTimeout(reply, m_net);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 200) {
        emit accepted(platform, nowMs() - w.note.atMs);
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
    const bool apple = platform == QLatin1String("apple");
    QString reason = o.value(QStringLiteral("reason")).toString();
    if (!apple) {
        const QJsonObject error = o.value(QStringLiteral("error")).toObject();
        reason = error.value(QStringLiteral("status")).toString();
        for (const QJsonValue& d : error.value(QStringLiteral("details")).toArray()) {
            const QString code = d.toObject().value(QStringLiteral("errorCode")).toString();
            if (!code.isEmpty()) {
                reason = code;
            }
        }
    }
    if (reason.isEmpty()) {
        reason = status == 0 ? QStringLiteral("no connection") : QStringLiteral("no reason given");
    }
    emit refused(platform, status, reason);

    const bool wrongAddress = apple
        ? status == 410 || reason == QLatin1String("BadDeviceToken") || reason == QLatin1String("DeviceTokenNotForTopic")
        : reason == QLatin1String("UNREGISTERED") || reason == QLatin1String("SENDER_ID_MISMATCH");
    if (wrongAddress) {
        emit gone(w.deviceId);
        return;
    }
    if (status == 401 && !apple) {
        m_googleToken.clear();   // asked for again by the next try
    }
    // Busy, or the line was down: again, as long as it is news.
    const bool passing = status == 0 || status == 429 || status >= 500 || (status == 401 && !apple);
    if (passing && ++w.tries < kTriesMax && nowMs() - w.note.atMs < kLateMs) {
        QTimer::singleShot(w.tries * 10000, this, [this, apple, w] {
            if (apple) {
                sendApple(w);
            } else {
                sendGoogle(w);
            }
        });
    }
}

} // namespace AetherSDR::alertd
