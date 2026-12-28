// Station buttons (roadmap 413 b and c, Ian Gilchrist VK1HF): a remote
// station often needs something done before it can be used, a server that
// lets this device's address in, the radio's power, and that was done in a
// web browser. Each radio on the start page can have buttons of its own: a
// name and a web address that is asked for once when the button is pressed.
// What the address does is the station's own business.
//
// A chain presses other buttons one after another with a pause between them
// and can then wait until the radio is seen: "Send access enable, wait
// 3 secs, send radio on", and a word when the radio is there or does not
// come.
//
// The rules:
//  - Nothing is ever sent without a press.
//  - The address holds a key, so it lives in the device's secure store only:
//    not in the settings, an app setup, a layout file, the log or a report.
//    The settings hold the buttons' names and the address's host name.
//  - https; http only when every address of the host is on a private network.
//  - A redirect is followed on the same host only, never from https to http.
//  - 10 seconds for an answer; no cookies, no cache.

#include "MobileEngine.h"

#include "PushNotes.h"
#include "SecureStore.h"

#include "core/AppSettings.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>

#include <algorithm>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

const QString kButtonsKey = QStringLiteral("MobileStationButtons");
constexpr int kMaxButtons = 8;
constexpr int kMaxName = 24;
constexpr int kMaxAddress = 1000;  // Windows keeps a secret of 2560 bytes at most
constexpr int kAnswerMs = 10000;
constexpr int kProbeMs = 2500;
constexpr int kProbeEveryMs = 3000;
constexpr int kWaitS = 300;
constexpr int kRadioPort = 4992;
constexpr qsizetype kMaxAnswer = 256 * 1024;

QString secretFor(const QString& id)
{
    return QStringLiteral("station_") + id;
}

bool privateAddress(const QHostAddress& a)
{
    // Tailscale's own range (100.64.0.0/10) is reached through its tunnel.
    return a.isLoopback() || a.isPrivateUse() || a.isLinkLocal()
        || a.isInSubnet(QHostAddress(QStringLiteral("100.64.0.0")), 10);
}

QString clock()
{
    return QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
}

// The reason a request failed, in words that never hold the address (Qt's
// own error text quotes it whole).
QString failure(QNetworkReply::NetworkError error, int status, bool badCertificate)
{
    if (status == 401 || status == 403) {
        return MobileEngine::tr("the station refused it (%1)").arg(status);
    }
    if (status == 404) {
        return MobileEngine::tr("no such page at the station (404)");
    }
    if (status >= 300) {
        return MobileEngine::tr("the station answered with error %1").arg(status);
    }
    switch (error) {
    case QNetworkReply::HostNotFoundError:
        return MobileEngine::tr("the address's name was not found");
    case QNetworkReply::ConnectionRefusedError:
        return MobileEngine::tr("the station refused the connection");
    case QNetworkReply::SslHandshakeFailedError:
        // A server that speaks only http fails here too, without a
        // certificate of any kind.
        return badCertificate ? MobileEngine::tr("the station's certificate is not trusted")
                              : MobileEngine::tr("the station does not answer with https");
    case QNetworkReply::TimeoutError:
    case QNetworkReply::OperationCanceledError:
        return MobileEngine::tr("no answer in 10 seconds");
    default:
        return MobileEngine::tr("no connection to the station");
    }
}

} // namespace

QString MobileEngine::savedStationKey(const QString& address)
{
    return QStringLiteral("address:") + address.trimmed().toLower();
}

QJsonObject MobileEngine::loadStationButtons() const
{
    return QJsonDocument::fromJson(AppSettings::instance().value(kButtonsKey).toString().toUtf8()).object();
}

void MobileEngine::storeStationButtons(const QJsonObject& all)
{
    AppSettings::instance().setValue(
        kButtonsKey, all.isEmpty() ? QString() : QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit stationButtonsChanged();
}

// By radio ("address:cabin.example.net", "smartlink:SERIAL"), the chains
// first: the button that does it all comes before the ones it presses.
QVariantMap MobileEngine::stationButtons() const
{
    QVariantMap out;
    const QJsonObject all = loadStationButtons();
    for (auto it = all.begin(); it != all.end(); ++it) {
        QVariantList chains;
        QVariantList plain;
        for (const QJsonValue& v : it.value().toArray()) {
            const QVariantMap b = v.toObject().toVariantMap();
            (b.contains(QStringLiteral("steps")) ? chains : plain).append(b);
        }
        out.insert(it.key(), chains + plain);
    }
    return out;
}

QString MobileEngine::stationAddress(const QString& id) const
{
    return loadSecret(secretFor(id));
}

// "" when saved, else what is wrong with it.
QString MobileEngine::saveStationButton(const QString& radio, const QString& id, const QVariantMap& values)
{
    const QString name = values.value(QStringLiteral("name")).toString().simplified().left(kMaxName);
    if (radio.isEmpty() || name.isEmpty()) {
        return tr("Give the button a name.");
    }
    QJsonObject all = loadStationButtons();
    QJsonArray buttons = all.value(radio).toArray();
    qsizetype at = -1;
    for (qsizetype i = 0; i < buttons.size(); ++i) {
        const QJsonObject b = buttons.at(i).toObject();
        if (b.value(QStringLiteral("id")).toString() == id) {
            at = i;
        } else if (b.value(QStringLiteral("name")).toString().compare(name, Qt::CaseInsensitive) == 0) {
            return tr("This radio already has a button named %1.").arg(name);
        }
    }
    if (at < 0 && buttons.size() >= kMaxButtons) {
        return tr("Up to %1 buttons for a radio.").arg(kMaxButtons);
    }
    const QString useId = at >= 0 ? id : QUuid::createUuid().toString(QUuid::Id128).left(16);
    QJsonObject b{{QStringLiteral("id"), useId}, {QStringLiteral("name"), name}};
    if (values.value(QStringLiteral("ask")).toBool()) {
        b.insert(QStringLiteral("ask"), true);
    }
    if (values.contains(QStringLiteral("steps"))) {
        QJsonArray steps;
        for (const QVariant& s : values.value(QStringLiteral("steps")).toList()) {
            steps.append(s.toString());
        }
        if (steps.isEmpty()) {
            return tr("Choose the buttons it presses.");
        }
        b.insert(QStringLiteral("steps"), steps);
        b.insert(QStringLiteral("pause"), std::clamp(values.value(QStringLiteral("pause"), 3).toInt(), 0, 60));
        b.insert(QStringLiteral("wait"), values.value(QStringLiteral("wait")).toBool());
        removeSecret(secretFor(useId));
    } else {
        QString text = values.value(QStringLiteral("address")).toString().trimmed();
        if (text.isEmpty()) {
            return tr("Give the web address the button opens.");
        }
        if (!text.contains(QLatin1String("://"))) {
            text.prepend(QLatin1String("https://"));
        }
        const QUrl url(text, QUrl::StrictMode);
        const QString scheme = url.scheme().toLower();
        if (!url.isValid() || url.host().isEmpty()
            || (scheme != QLatin1String("https") && scheme != QLatin1String("http"))) {
            return tr("This is not a web address.");
        }
        if (text.size() > kMaxAddress) {
            return tr("The address is too long.");
        }
        if (scheme == QLatin1String("http")) {
            // A name is looked up when the button is pressed.
            const QHostAddress literal(url.host());
            if (!literal.isNull() && !privateAddress(literal)) {
                return tr("http is only for your own network: use https.");
            }
        }
        if (!saveSecret(secretFor(useId), text)) {
            return tr("The device's secure store did not take the address.");
        }
        b.insert(QStringLiteral("host"), url.host());
    }
    if (at >= 0) {
        buttons.replace(at, b);
    } else {
        buttons.append(b);
    }
    all.insert(radio, buttons);
    storeStationButtons(all);
    qCInfo(lcMobile) << "station buttons: one" << (at >= 0 ? "changed," : "added,") << buttons.size() << "for this radio";
    return {};
}

void MobileEngine::removeStationButton(const QString& radio, const QString& id)
{
    QJsonObject all = loadStationButtons();
    QJsonArray kept;
    for (const QJsonValue& v : all.value(radio).toArray()) {
        QJsonObject b = v.toObject();
        if (b.value(QStringLiteral("id")).toString() == id) {
            continue;
        }
        if (b.contains(QStringLiteral("steps"))) {
            // A chain goes on without it; one with nothing left to press goes too.
            QJsonArray steps;
            for (const QJsonValue& s : b.value(QStringLiteral("steps")).toArray()) {
                if (s.toString() != id) {
                    steps.append(s);
                }
            }
            if (steps.isEmpty()) {
                continue;
            }
            b.insert(QStringLiteral("steps"), steps);
        }
        kept.append(b);
    }
    removeSecret(secretFor(id));
    if (kept.isEmpty()) {
        all.remove(radio);
    } else {
        all.insert(radio, kept);
    }
    if (m_station.radio == radio) {
        stopStation();
        setStationStatus({});
    }
    storeStationButtons(all);
}

// A saved radio got another address (`to`), or left the list (`to` empty).
void MobileEngine::moveStationButtons(const QString& from, const QString& to)
{
    QJsonObject all = loadStationButtons();
    if (from == to || !all.contains(from)) {
        return;
    }
    const QJsonArray buttons = all.take(from).toArray();
    if (to.isEmpty()) {
        for (const QJsonValue& v : buttons) {
            removeSecret(secretFor(v.toObject().value(QStringLiteral("id")).toString()));
        }
    } else {
        all.insert(to, buttons);
    }
    if (m_station.radio == from) {
        stopStation();
        setStationStatus({});
    }
    storeStationButtons(all);
}

// A favourite left the list: its buttons go with it, unless it is another
// account's favourite too.
void MobileEngine::dropFavouriteStation(const QString& serial)
{
    const QVariantList favourites = smartLinkFavourites();
    if (std::none_of(favourites.cbegin(), favourites.cend(), [&serial](const QVariant& f) {
            return f.toMap().value(QStringLiteral("serial")).toString() == serial;
        })) {
        moveStationButtons(QStringLiteral("smartlink:") + serial, {});
    }
}

void MobileEngine::setStationStatus(const QVariantMap& status)
{
    if (m_stationStatus != status) {
        m_stationStatus = status;
        emit stationStatusChanged();
    }
}

void MobileEngine::showStation(const QString& state, const QString& text)
{
    setStationStatus({{QStringLiteral("radio"), m_station.radio},
                      {QStringLiteral("button"), m_station.button},
                      {QStringLiteral("state"), state},
                      {QStringLiteral("text"), text}});
}

void MobileEngine::pressStationButton(const QString& radio, const QString& id)
{
    if (m_station.busy) {
        return;
    }
    const QJsonArray buttons = loadStationButtons().value(radio).toArray();
    const auto find = [&buttons](const QString& wanted) {
        for (const QJsonValue& v : buttons) {
            if (v.toObject().value(QStringLiteral("id")).toString() == wanted) {
                return v.toObject();
            }
        }
        return QJsonObject();
    };
    const QJsonObject b = find(id);
    if (b.isEmpty()) {
        return;
    }
    StationRun run;
    run.radio = radio;
    run.button = id;
    run.busy = true;
    if (b.contains(QStringLiteral("steps"))) {
        for (const QJsonValue& s : b.value(QStringLiteral("steps")).toArray()) {
            const QJsonObject step = find(s.toString());
            if (!step.isEmpty() && !step.contains(QStringLiteral("steps"))) {
                run.steps.append({s.toString(), step.value(QStringLiteral("name")).toString()});
            }
        }
        run.pauseS = b.value(QStringLiteral("pause")).toInt(3);
        run.wait = b.value(QStringLiteral("wait")).toBool();
    } else {
        run.steps.append({id, b.value(QStringLiteral("name")).toString()});
    }
    if (run.steps.isEmpty()) {
        return;
    }
    run.number = ++m_stationRuns;
    m_station = run;
    sendStationStep();
}

void MobileEngine::stopStation()
{
    if (!m_station.busy) {
        return;
    }
    m_station.busy = false;
    ++m_stationRuns;  // whatever is still on its way is not listened to
    if (m_stationReply) {
        m_stationReply->abort();
    }
    if (m_stationTimer) {
        m_stationTimer->stop();
    }
    const QString name = m_station.steps.value(std::min<qsizetype>(m_station.at, m_station.steps.size() - 1)).second;
    qCInfo(lcMobile) << "station: stopped by the user";
    showStation(QStringLiteral("off"), tr("Stopped at %1, %2").arg(name, clock()));
}

void MobileEngine::finishStation(bool ok, const QString& text)
{
    m_station.busy = false;
    if (m_stationTimer) {
        m_stationTimer->stop();
    }
    showStation(ok ? QStringLiteral("ok") : QStringLiteral("fail"), text);
}

void MobileEngine::sendStationStep()
{
    const auto step = m_station.steps.at(m_station.at);
    const QString name = step.second;
    const int run = m_station.number;
    const QUrl url(stationAddress(step.first), QUrl::StrictMode);
    showStation(QStringLiteral("busy"), tr("%1: sending…").arg(name));
    if (!url.isValid() || url.host().isEmpty()) {
        finishStation(false, tr("%1: its address is not on this device, enter it again").arg(name));
        return;
    }
    if (url.scheme().toLower() == QLatin1String("https")) {
        requestStation(url);
        return;
    }
    // Not encrypted: only to an address on a private network.
    QHostInfo::lookupHost(url.host(), this, [this, run, name, url](const QHostInfo& info) {
        if (run != m_station.number || !m_station.busy) {
            return;
        }
        const QList<QHostAddress> found = info.addresses();
        if (found.isEmpty()) {
            finishStation(false, tr("%1: %2").arg(name, failure(QNetworkReply::HostNotFoundError, 0, false)));
            return;
        }
        if (!std::all_of(found.cbegin(), found.cend(), privateAddress)) {
            qCInfo(lcMobile) << "station: http to an address on the internet, not sent";
            finishStation(false, tr("%1: not sent, http is only for your own network, use https").arg(name));
            return;
        }
        requestStation(url);
    });
}

void MobileEngine::requestStation(const QUrl& url)
{
    if (!m_stationNet) {
        m_stationNet = new QNetworkAccessManager(this);
    }
    const auto step = m_station.steps.at(m_station.at);
    const QString name = step.second;
    const int run = m_station.number;
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OksaSDR"));
    request.setRawHeader("Accept", "text/plain, */*;q=0.5");
    // One request, one connection: a kept one that has gone stale would make
    // Qt send the request again. (It still does so when the station closes a
    // fresh connection without a word: the manual tells to make on and off
    // buttons of their own.)
    request.setRawHeader("Connection", "close");
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    QNetworkReply* reply = m_stationNet->get(request);
    m_stationReply = reply;
    auto away = std::make_shared<bool>(false);
    auto body = std::make_shared<QByteArray>();
    auto read = std::make_shared<qsizetype>(0);
    const auto started = QDateTime::currentMSecsSinceEpoch();
    QTimer::singleShot(kAnswerMs, reply, [reply] { reply->abort(); });
    auto badCertificate = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::sslErrors, reply, [badCertificate] { *badCertificate = true; });
    connect(reply, &QNetworkReply::redirected, reply, [reply, url, away](const QUrl& to) {
        const bool sameHost = to.host().compare(url.host(), Qt::CaseInsensitive) == 0;
        const bool weaker = url.scheme() == QLatin1String("https") && to.scheme() != QLatin1String("https");
        if (sameHost && !weaker) {
            emit reply->redirectAllowed();
        } else {
            *away = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::readyRead, reply, [reply, body, read] {
        const QByteArray more = reply->readAll();
        *read += more.size();
        if (body->size() < 512) {
            *body += more.left(512 - body->size());
        }
        if (*read > kMaxAnswer) {
            reply->abort();  // the state line has already told how it went
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, run, name, away, badCertificate, body, read, started] {
        reply->deleteLater();
        if (run != m_station.number || !m_station.busy) {
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = !*away && status >= 200 && status < 300
                     && (reply->error() == QNetworkReply::NoError || *read > kMaxAnswer);
        qCInfo(lcMobile).noquote() << QStringLiteral("station: step %1 of %2 %3 (%4) in %5 ms")
                                          .arg(m_station.at + 1).arg(m_station.steps.size())
                                          .arg(ok ? QStringLiteral("answered") : QStringLiteral("failed"))
                                          .arg(status > 0 ? status : int(reply->error()))
                                          .arg(QDateTime::currentMSecsSinceEpoch() - started);
        if (*away) {
            finishStation(false, tr("%1: the station points to another address, not followed").arg(name));
            return;
        }
        if (!ok) {
            finishStation(false, tr("%1: %2").arg(name, failure(reply->error(), status, *badCertificate)));
            return;
        }
        // One short line of plain text is the station's own word for it.
        QString said;
        const QString type = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        const QString line = QString::fromUtf8(*body).trimmed();
        if (type.startsWith(QLatin1String("text/plain")) && line.size() <= 60 && !line.contains(QLatin1Char('\n'))
            && line.compare(QLatin1String("OK"), Qt::CaseInsensitive) != 0) {
            said = line;
        }
        stationStepDone(said);
    });
}

void MobileEngine::stationStepDone(const QString& said)
{
    const QString name = m_station.steps.at(m_station.at).second;
    const int run = m_station.number;
    ++m_station.at;
    if (m_station.at < m_station.steps.size()) {
        const QString next = m_station.steps.at(m_station.at).second;
        showStation(QStringLiteral("busy"), tr("%1: OK · %2 in %3 s").arg(name, next).arg(m_station.pauseS));
        QTimer::singleShot(m_station.pauseS * 1000, this, [this, run] {
            if (run == m_station.number && m_station.busy) {
                sendStationStep();
            }
        });
        return;
    }
    if (!m_station.wait) {
        finishStation(true, tr("%1: %2, %3").arg(name, said.isEmpty() ? tr("OK") : said, clock()));
        return;
    }
    m_station.waitFrom = QDateTime::currentMSecsSinceEpoch();
    m_station.tickAt = m_station.waitFrom;
    m_station.awakeMs = 0;
    m_station.probeAt = 0;
    if (!m_stationTimer) {
        m_stationTimer = new QTimer(this);
        m_stationTimer->setInterval(500);
        connect(m_stationTimer, &QTimer::timeout, this, &MobileEngine::stationTick);
    }
    m_stationTimer->start();
    stationTick();
}

// Waiting for the radio: the clock on the page, and a look every 3 s.
void MobileEngine::stationTick()
{
    if (!m_station.busy) {
        m_stationTimer->stop();
        return;
    }
    const QString name = m_station.steps.constLast().second;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const int waited = int((now - m_station.waitFrom) / 1000);
    // A phone stops the app in the background: that time is no waiting, so
    // the radio is looked for again after it before it is given up.
    m_station.awakeMs += std::clamp<qint64>(now - m_station.tickAt, 0, 1000);
    m_station.tickAt = now;
    if (stationListed() || m_connected) {
        stationSeen();
        return;
    }
    if (m_station.radio.startsWith(QLatin1String("smartlink:"))) {
        // Seen on the account's list, which only the account in use brings.
        const QString serial = m_station.radio.mid(10);
        if (m_smartLinkState != QLatin1String("signedIn") || !smartLinkFavouriteSerials().contains(serial)) {
            finishStation(true, tr("%1: OK, %2. The radio shows once its SmartLink account is in use.").arg(name, clock()));
            return;
        }
    } else if (!m_station.probing && now - m_station.probeAt >= kProbeEveryMs) {
        probeStation();
    }
    if (m_station.awakeMs >= kWaitS * 1000) {
        qCInfo(lcMobile) << "station: the radio did not come in" << waited << "s";
        const QString text = tr("%1: the radio is not there after %2 minutes").arg(name).arg(kWaitS / 60);
        finishStation(false, text);
        tellStation(text);
        return;
    }
    showStation(QStringLiteral("wait"), tr("%1 sent · waiting for the radio, %2:%3")
                                            .arg(name)
                                            .arg(waited / 60)
                                            .arg(waited % 60, 2, 10, QLatin1Char('0')));
}

// On a list the app keeps anyway: found on this network, or online on the
// SmartLink account in use.
bool MobileEngine::stationListed() const
{
    const bool wan = m_station.radio.startsWith(QLatin1String("smartlink:"));
    const QString what = wan ? m_station.radio.mid(10) : m_station.radio.mid(8);
    for (int i = 0; i < m_radios.rowCount(); ++i) {
        const DiscoveredRadio* r = m_radios.radioAt(i);
        if (r && r->transport != QLatin1String("sim")
            && (wan ? r->serial == what : r->address.compare(what, Qt::CaseInsensitive) == 0)) {
            return true;
        }
    }
    return wan && std::any_of(m_wanRadios.cbegin(), m_wanRadios.cend(), [&what](const WanRadioInfo& r) {
        return r.serial == what && r.publicTlsPort > 0 && !r.publicIp.isEmpty();
    });
}

// Whether the radio's own port answers; nothing is said to it.
void MobileEngine::probeStation()
{
    m_station.probing = true;
    m_station.probeAt = QDateTime::currentMSecsSinceEpoch();
    const int run = m_station.number;
    auto* socket = new QTcpSocket(this);
    auto over = std::make_shared<bool>(false);
    const auto done = [this, socket, run, over](bool there) {
        if (*over) {
            return;
        }
        *over = true;
        socket->abort();
        socket->deleteLater();
        if (run != m_station.number || !m_station.busy) {
            return;
        }
        m_station.probing = false;
        if (there) {
            stationSeen();
        }
    };
    connect(socket, &QTcpSocket::connected, this, [done] { done(true); });
    connect(socket, &QTcpSocket::errorOccurred, this, [done](QAbstractSocket::SocketError) { done(false); });
    QTimer::singleShot(kProbeMs, socket, [done] { done(false); });
    socket->connectToHost(m_station.radio.mid(8), kRadioPort);
}

void MobileEngine::stationSeen()
{
    const QString name = m_station.steps.constLast().second;
    qCInfo(lcMobile) << "station: the radio is there after"
                     << (QDateTime::currentMSecsSinceEpoch() - m_station.waitFrom) / 1000 << "s";
    const QString text = tr("%1: the radio is here").arg(name);
    finishStation(true, text);
    tellStation(text);
}

// The user may have gone to another app meanwhile: a notification, where the
// system lets the app show one.
void MobileEngine::tellStation(const QString& text)
{
    if (QGuiApplication::applicationState() != Qt::ApplicationActive) {
        postNotification(tr("Station"), text, QUrl());
    }
}

} // namespace AetherSDR::mobile
