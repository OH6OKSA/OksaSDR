#include "AlertPush.h"

#include "RenewedNet.h"
#include "core/AppSettings.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <array>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kSender = QStringLiteral("https://alert.oksa.fi");
const QString kDeviceKey = QStringLiteral("MobileAlertPushDevice");
const QString kSecretKey = QStringLiteral("MobileAlertPushSecret");
const QString kSentKey = QStringLiteral("MobileAlertPushSent");       // hash of what the sender has
const QString kSentAtKey = QStringLiteral("MobileAlertPushSentAt");   // ms since the epoch
constexpr qint64 kFreshMs = 24LL * 60 * 60 * 1000;
constexpr int kSettleMs = 3000;   // a rule being typed is sent once
constexpr std::array<int, 5> kRetryMs = {15 * 1000, 60 * 1000, 5 * 60 * 1000, 15 * 60 * 1000, 60 * 60 * 1000};

AppSettings& settings()
{
    return AppSettings::instance();
}
} // namespace

AlertPush::AlertPush(QObject* parent)
    : QObject(parent)
    , m_url(kSender)
{
    // Development: a sender on this machine, and a made-up push address.
    if (const QString other = qEnvironmentVariable("OKSASDR_ALERT_SENDER"); !other.isEmpty()) {
        m_url = other;
        m_platform = QStringLiteral("google");
        m_token = qEnvironmentVariable("OKSASDR_ALERT_TOKEN");
    }
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &AlertPush::work);
    m_addressTimer.setSingleShot(true);
    connect(&m_addressTimer, &QTimer::timeout, this, &AlertPush::askAddress);
}

AlertPush::~AlertPush() = default;

bool AlertPush::possible()
{
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    return true;
#else
    return qEnvironmentVariableIsSet("OKSASDR_ALERT_SENDER");
#endif
}

void AlertPush::setState(State s)
{
    if (s != m_state) {
        m_state = s;
        emit stateChanged();
    }
}

QString AlertPush::secret()
{
    QString s = settings().value(kSecretKey).toString();
    if (s.size() < 32) {
        std::array<quint32, 8> words{};
        QRandomGenerator::system()->fillRange(words.data(), qsizetype(words.size()));
        s = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(words.data()), sizeof words).toHex());
        settings().setValue(kSecretKey, s);
        settings().save();
    }
    return s;
}

QNetworkReply* AlertPush::request(const QByteArray& verb, const QString& path, const QByteArray& body)
{
    QString id = settings().value(kDeviceKey).toString();
    if (QUuid::fromString(id).isNull()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        settings().setValue(kDeviceKey, id);
        settings().save();
    }
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
    }
    QNetworkRequest r{QUrl(m_url + QStringLiteral("/v1/device/") + id + path)};
    r.setRawHeader("Authorization", "Bearer " + secret().toLatin1());
    r.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    r.setHeader(QNetworkRequest::UserAgentHeader, "OksaSDR/" + QCoreApplication::applicationVersion().toLatin1());
    // The secret goes to the sender alone, never where it might point.
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    r.setTransferTimeout(20000);
    QNetworkReply* reply = m_net->sendCustomRequest(r, verb, body);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { renewAfterTimeout(reply, m_net); });
    return reply;
}

QByteArray AlertPush::fullBody() const
{
    QJsonObject o = m_body;
    o.insert(QStringLiteral("platform"), m_platform);
    o.insert(QStringLiteral("token"), m_token);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// The push service answers late, with an error of the moment or not at all
// (Ian Gilchrist VK1HF's phone, 2026-12-28, never got to the sender): it is
// asked again until it gives an address, less and less often.
void AlertPush::askAddress()
{
    if (!m_wanted || !m_token.isEmpty()) {
        return;
    }
    if (m_addressAsked > 0) {
        qCInfo(lcMobile) << "alert push: no address yet, asked again," << m_addressAsked + 1;
        setState(State::NoAddress);
    }
    m_addressTimer.start(kRetryMs[std::min(m_addressAsked++, int(kRetryMs.size()) - 1)]);
    emit addressWanted();
}

void AlertPush::setWanted(bool on)
{
    if (on == m_wanted) {
        // Wanted all along, and the app comes to the front: a phone that had
        // no network then has one now.
        if (on && m_token.isEmpty() && m_addressTimer.remainingTime() > kRetryMs[0]) {
            m_addressTimer.start(0);
        }
        return;
    }
    m_wanted = on;
    m_failures = 0;
    m_addressAsked = 0;
    if (on) {
        setState(State::Asking);
        if (m_token.isEmpty()) {
            askAddress();
        } else {
            soon(kSettleMs);
        }
    } else {
        m_addressTimer.stop();
        setState(State::Off);
        soon(0);
    }
}

void AlertPush::setBody(const QJsonObject& body)
{
    if (body != m_body) {
        m_body = body;
        if (m_wanted && !m_token.isEmpty()) {
            m_failures = 0;
            soon(kSettleMs);
        }
    }
}

void AlertPush::setAddress(const QString& platform, const QString& token, const QString& why)
{
    if (token.isEmpty()) {
        qCWarning(lcMobile).noquote() << "alert push: no address:" << why;
        // An address had earlier stays good for the sender.
        if (m_token.isEmpty() && m_wanted) {
            const bool news = why != m_addressError && m_state == State::NoAddress;
            m_addressError = why;
            setState(State::NoAddress);
            if (news) {
                emit stateChanged();
            }
        }
        return;
    }
    qCInfo(lcMobile).noquote() << "alert push: an address from" << platform;
    m_addressTimer.stop();
    m_platform = platform;
    m_token = token;
    if (m_wanted) {
        soon(m_body.isEmpty() ? kSettleMs : 0);
    }
}

void AlertPush::work()
{
    if (m_busy) {
        m_again = true;
        return;
    }
    if (!m_wanted) {
        remove();
    } else if (!m_token.isEmpty() && !m_body.isEmpty()) {
        put();
    }
}

void AlertPush::put()
{
    const QByteArray body = fullBody();
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(m_url.toUtf8() + body, QCryptographicHash::Sha256).toHex());
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - settings().value(kSentAtKey).toLongLong();
    if (hash == settings().value(kSentKey).toString() && age >= 0 && age < kFreshMs) {
        setState(State::On);
        return;
    }
    m_busy = true;
    QNetworkReply* reply = request("PUT", {}, body);
    connect(reply, &QNetworkReply::finished, this, [this, reply, hash, size = body.size()] {
        m_busy = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200 || status == 201 || status == 204) {
            m_failures = 0;
            settings().setValue(kSentKey, hash);
            settings().setValue(kSentAtKey, QString::number(QDateTime::currentMSecsSinceEpoch()));
            settings().save();
            qCInfo(lcMobile) << "alert push: the sender has the rules," << size << "bytes";
            if (m_wanted) {
                setState(State::On);
            }
        } else {
            const bool refused = status >= 400 && status < 500 && status != 408 && status != 429;
            qCWarning(lcMobile).noquote() << "alert push: the sender" << (status ? QString::number(status) : reply->errorString());
            if (m_wanted) {
                setState(refused ? State::Refused : State::NoSender);
            }
            if (status == 401) {
                // Another secret than the sender knows (a device's settings
                // copied, the sender's book lost): a new device next time.
                settings().remove(kDeviceKey);
                settings().remove(kSecretKey);
                settings().save();
            }
            soon(kRetryMs[std::min(m_failures++, int(kRetryMs.size()) - 1)]);
        }
        if (m_again) {
            m_again = false;
            soon(0);
        }
    });
}

void AlertPush::remove()
{
    if (settings().value(kSentKey).toString().isEmpty()) {
        return;   // the sender never had this device
    }
    m_busy = true;
    QNetworkReply* reply = request("DELETE", {});
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        m_busy = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200 || status == 204 || status == 401 || status == 404) {
            for (const QString& key : {kSentKey, kSentAtKey, kDeviceKey, kSecretKey}) {
                settings().remove(key);
            }
            settings().save();
            qCInfo(lcMobile) << "alert push: this device is off the sender";
        } else {
            qCWarning(lcMobile) << "alert push: not taken off yet, status" << status;
            soon(kRetryMs[std::min(m_failures++, int(kRetryMs.size()) - 1)]);
        }
        if (m_again) {
            m_again = false;
            soon(0);
        }
    });
}

void AlertPush::test(std::function<void(bool)> done)
{
    QNetworkReply* reply = request("POST", QStringLiteral("/test"), "{}");
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qCInfo(lcMobile) << "alert push: test, status" << status;
        if (status == 404) {
            // The push service had said this address is gone.
            settings().remove(kSentKey);
            soon(0);
        }
        done(status >= 200 && status < 300);
    });
}

void AlertPush::snooze(int minutes)
{
    QNetworkReply* reply = request("POST", QStringLiteral("/snooze"),
                                   QJsonDocument(QJsonObject{{QStringLiteral("minutes"), minutes}}).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [reply, minutes] {
        qCInfo(lcMobile) << "alert push: quiet for" << minutes << "min, status"
                         << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    });
}

void AlertPush::ask(std::function<void(bool)> done)
{
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
    }
    QNetworkRequest r{QUrl(m_url + QStringLiteral("/v1/health"))};
    r.setTransferTimeout(8000);
    QNetworkReply* reply = m_net->get(r);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        renewAfterTimeout(reply, m_net);
        done(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200);
    });
}

} // namespace AetherSDR::mobile
