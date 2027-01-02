#include "Rotator.h"

#include "models/GreenHeronModel.h"

#include <QHostAddress>
#include <QHostInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QTimer>
#include <QUdpSocket>
#include <QUrl>

#include <cmath>

Q_LOGGING_CATEGORY(lcRotator, "aether.mobile.rotator")

namespace AetherSDR::mobile {

namespace {
// A yes or no from a controller: true / false, 1 / 0 or their words. Qt's own
// toBool() takes only a real true, so a controller that answers 1 (LU7YS's)
// was read as one that refuses every turn.
bool yes(const QJsonValue& v, bool unknown = false)
{
    if (v.isBool()) {
        return v.toBool();
    }
    if (v.isDouble()) {
        return v.toDouble() != 0.0;
    }
    if (v.isString()) {
        const QString t = v.toString().trimmed().toLower();
        if (t == QLatin1String("1") || t == QLatin1String("true") || t == QLatin1String("on") || t == QLatin1String("yes")) {
            return true;
        }
        if (t == QLatin1String("0") || t == QLatin1String("false") || t == QLatin1String("off") || t == QLatin1String("no")) {
            return false;
        }
    }
    return unknown;
}

constexpr int kPollStillMs = 2000;
constexpr int kPollMovingMs = 500;
// A controller that keeps the turn alive by our renewals (LU7YS: a command
// lives 650 ms and is renewed every 200 ms).
constexpr int kRenewMs = 200;
constexpr int kLifeMs = 650;
// No answer in this long: the link is lost and the heading no longer known.
constexpr int kLostMs = 7000;
// Accepted, but the antenna has not moved in this long.
constexpr int kNoMovementMs = 8000;
// Degrees: there, and a movement worth the name.
constexpr double kThere = 3.0;
constexpr double kMoved = 0.8;
constexpr int kMaxAnswer = 16384;

double normal(double degrees)
{
    const double d = std::fmod(degrees, 360.0);
    return d < 0 ? d + 360.0 : d;
}
double apart(double a, double b)
{
    const double d = std::fabs(normal(a) - normal(b));
    return d > 180.0 ? 360.0 - d : d;
}
QUrl webUrl(const QString& host, quint16 port, const QString& path)
{
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(host);
    url.setPort(port);
    url.setPath(path);
    return url;
}
QString shown(double degrees)
{
    return QString::number(int(std::lround(normal(degrees))) % 360) + QChar(0x00B0);
}
} // namespace

Rotator::Rotator(QObject* parent)
    : QObject(parent), m_poll(new QTimer(this)), m_renew(new QTimer(this))
{
    connect(m_poll, &QTimer::timeout, this, &Rotator::poll);
    m_renew->setInterval(kRenewMs);
    connect(m_renew, &QTimer::timeout, this, &Rotator::renewWeb);
}

Rotator::~Rotator() = default;

bool Rotator::splitAddress(const QString& address, quint16 defaultPort, QString* host, quint16* port)
{
    QString text = address.trimmed();
    text.remove(QStringLiteral("http://"), Qt::CaseInsensitive);
    while (text.endsWith(QLatin1Char('/'))) {
        text.chop(1);
    }
    const QUrl url(QStringLiteral("//") + text);
    if (text.isEmpty() || !url.isValid() || url.host().isEmpty() || !url.path().isEmpty()) {
        return false;
    }
    *host = url.host();
    *port = quint16(url.port(defaultPort));
    return true;
}

void Rotator::setSetup(const Setup& setup)
{
    close();
    m_setup = setup;
    m_note.clear();
    m_noteBad = false;
    open();
    tell();
}

void Rotator::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    if (!active) {
        close();
    }
    m_active = active;
    if (active) {
        open();
    }
    tell();
}

void Rotator::open()
{
    if (!m_active || m_setup.kind.isEmpty()) {
        return;
    }
    const quint16 usual = m_setup.kind == QLatin1String("pst") ? 12000
                        : m_setup.kind == QLatin1String("hamlib") ? 4533
                        : m_setup.kind == QLatin1String("greenheron") ? 10000 : 80;
    if (!splitAddress(m_setup.address, usual, &m_host, &m_port)) {
        m_fault = tr("The rotator's address is not right.");
        return;
    }
    m_link = QStringLiteral("connecting");
    m_heardClock.start();
    if (m_setup.kind == QLatin1String("web")) {
        m_net = new QNetworkAccessManager(this);
        m_net->setTransferTimeout(3000);
        m_sid = QRandomGenerator::global()->bounded(1u, 0x7fffffffu);
        m_seq = 0;
        m_pid = 0;
    } else if (m_setup.kind == QLatin1String("pst")) {
        m_udp = new QUdpSocket(this);
        // PstRotator answers to the port after its own.
        if (!m_udp->bind(QHostAddress::AnyIPv4, quint16(m_port + 1), QAbstractSocket::ShareAddress | QAbstractSocket::ReuseAddressHint)) {
            m_fault = tr("The port %1 is in use on this device.").arg(m_port + 1);
        }
        connect(m_udp, &QUdpSocket::readyRead, this, [this] {
            while (m_udp && m_udp->hasPendingDatagrams()) {
                QByteArray data(int(qMin<qint64>(m_udp->pendingDatagramSize(), kMaxAnswer)), '\0');
                m_udp->readDatagram(data.data(), data.size());
                readPst(data);
            }
        });
    } else if (m_setup.kind == QLatin1String("hamlib")) {
        m_tcp = new QTcpSocket(this);
        connect(m_tcp, &QTcpSocket::connected, this, [this] { m_hamlibAsked.clear(); m_hamlibLine = 0; m_tcpIn.clear(); poll(); });
        connect(m_tcp, &QTcpSocket::readyRead, this, [this] {
            m_tcpIn += m_tcp->readAll();
            if (m_tcpIn.size() > kMaxAnswer) {
                m_tcpIn.clear();
                m_tcp->abort();
                return;
            }
            for (int end = m_tcpIn.indexOf('\n'); end >= 0; end = m_tcpIn.indexOf('\n')) {
                const QByteArray line = m_tcpIn.left(end).trimmed();
                m_tcpIn.remove(0, end + 1);
                readHamlib(line);
            }
        });
        m_tcp->connectToHost(m_host, m_port);
    } else if (m_setup.kind == QLatin1String("greenheron")) {
        m_green = new AetherSDR::GreenHeronModel(this);
        m_green->connectToHost(m_host, m_port);
    }
    m_poll->start(kPollStillMs);
    QTimer::singleShot(0, this, &Rotator::poll);
}

void Rotator::close()
{
    // Leaving with the antenna turning on our renewals: said, not left to
    // the command's own end. (Another controller finishes its turn.)
    if (m_target >= 0 && m_net && !m_autonomous) {
        sendWeb(QStringLiteral("stop"), 0);
    }
    m_poll->stop();
    m_renew->stop();
    if (m_net) {
        // The stop above goes out first.
        QTimer::singleShot(3500, m_net, &QObject::deleteLater);
        m_net = nullptr;
    }
    delete m_udp;
    m_udp = nullptr;
    if (m_tcp) {
        m_tcp->disconnect(this);
        m_tcp->abort();
        m_tcp->deleteLater();
        m_tcp = nullptr;
    }
    if (m_green) {
        m_green->disconnectFromHost();
        m_green->deleteLater();
        m_green = nullptr;
    }
    m_link = QStringLiteral("off");
    m_known = false;
    m_moving = false;
    m_target = -1.0;
    m_fault.clear();
    m_blocked.clear();
    m_from = m_to = 0.0;
    m_webBusy = false;
    m_missed = 0;
}

void Rotator::poll()
{
    if (m_link == QLatin1String("off")) {
        return;
    }
    if (m_setup.kind == QLatin1String("greenheron") && m_green) {
        const QStringList names = m_green->rotorNames();
        const QString name = m_setup.device.isEmpty() ? names.value(0) : m_setup.device;
        if (!name.isEmpty() && m_green->isRotorLive(name)) {
            heard();
            setHeading(m_green->rotorState(name).heading);
        }
    } else if (m_net && !m_webBusy) {
        QNetworkRequest request(webUrl(m_host, m_port, QStringLiteral("/api/rotor/status")));
        m_webBusy = true;
        QNetworkReply* reply = m_net->get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, net = m_net] {
            reply->deleteLater();
            if (net != m_net) {
                return;   // closed meanwhile
            }
            m_webBusy = false;
            if (reply->error() == QNetworkReply::NoError) {
                readWebStatus(reply->read(kMaxAnswer));
            }
        });
    } else if (m_udp) {
        sendPst("AZ?");
        if (m_target >= 0) {
            sendPst("TGA?");
        }
    } else if (m_tcp) {
        if (m_tcp->state() == QAbstractSocket::UnconnectedState) {
            m_tcp->connectToHost(m_host, m_port);
        } else if (m_tcp->state() == QAbstractSocket::ConnectedState && m_hamlibAsked.size() < 4) {
            sendHamlib("p");
        }
    }
    if (m_link == QLatin1String("on") && m_heardClock.elapsed() > kLostMs) {
        qCInfo(lcRotator) << "no answer: the link is lost";
        m_link = QStringLiteral("lost");
        m_known = false;
        m_moving = false;
        if (m_target >= 0) {
            endTurn(tr("The connection to the rotator was lost while it was turning."), true);
        }
    } else if (m_link == QLatin1String("connecting") && m_heardClock.elapsed() > kLostMs) {
        m_link = QStringLiteral("lost");
    }
    // Judged only by what was heard just now: a lost link is not a stop.
    const bool fresh = m_heardClock.elapsed() < 2200;
    // A movement is seen by the heading where the controller has no word for it.
    if (fresh && m_moving && m_setup.kind != QLatin1String("web") && m_moveClock.isValid() && m_moveClock.elapsed() > 2500) {
        setMoving(false);
    }
    if (fresh && m_target >= 0 && m_known) {
        if (apart(m_heading, m_target) <= kThere && !m_moving) {
            endTurn(tr("There: %1.").arg(shown(m_heading)), false);
        } else if (!m_moving && !m_movedSinceTurn && m_turnClock.elapsed() > kNoMovementMs) {
            endTurn(tr("The controller took the turn, but the antenna has not moved."), true);
        } else if (!m_moving && m_movedSinceTurn && m_moveClock.isValid() && m_moveClock.elapsed() > 4000) {
            endTurn(tr("It stopped at %1.").arg(shown(m_heading)), true);
        }
    }
    const int wanted = m_moving || m_target >= 0 ? kPollMovingMs : kPollStillMs;
    if (m_poll->interval() != wanted) {
        m_poll->setInterval(wanted);
    }
    tell();
}

void Rotator::heard()
{
    m_heardClock.restart();
    if (m_link != QLatin1String("on")) {
        qCInfo(lcRotator) << "the rotator answers:" << m_setup.kind;
        m_link = QStringLiteral("on");
    }
}

void Rotator::setHeading(double degrees)
{
    if (!std::isfinite(degrees) || degrees < -360.0 || degrees > 720.0) {
        m_known = false;
        return;
    }
    const double now = normal(degrees);
    if (!m_known) {
        m_lastMovedHeading = now;
    } else if (apart(now, m_lastMovedHeading) >= kMoved) {
        m_lastMovedHeading = now;
        m_moveClock.start();
        m_movedSinceTurn = true;
        if (m_setup.kind != QLatin1String("web")) {
            setMoving(true);
        }
    }
    m_known = true;
    m_heading = now;
}

void Rotator::setMoving(bool moving)
{
    if (moving) {
        m_moveClock.start();
        m_movedSinceTurn = true;
    }
    m_moving = moving;
}

bool Rotator::turnTo(double azimuth)
{
    if (!std::isfinite(azimuth) || azimuth < 0.0 || azimuth > 360.0) {
        say(tr("A heading is from 0 to 360 degrees."), true);
        return false;
    }
    if (m_link != QLatin1String("on") || !m_known) {
        say(tr("The rotator does not answer, so it cannot be turned."), true);
        return false;
    }
    if (!m_fault.isEmpty() || !m_blocked.isEmpty()) {
        say(m_fault.isEmpty() ? m_blocked : m_fault, true);
        return false;
    }
    const double az = normal(azimuth);
    qCInfo(lcRotator) << "turn asked by the operator: from" << m_heading << "to" << az;
    m_target = az;
    m_movedSinceTurn = false;
    m_stopSent = false;
    m_turnClock.start();
    say(QString(), false);
    if (m_setup.kind == QLatin1String("web")) {
        ++m_pid;
        sendWeb(QStringLiteral("goto"), az);
        if (!m_autonomous) {
            m_renew->start();
        }
    } else if (m_udp) {
        sendPst("<AZIMUTH>" + QByteArray::number(az, 'f', 0) + "</AZIMUTH>");
    } else if (m_tcp) {
        sendHamlib("P " + QByteArray::number(az, 'f', 1) + " 0.0");
    } else if (m_green) {
        const QString name = m_setup.device.isEmpty() ? m_green->rotorNames().value(0) : m_setup.device;
        if (!m_green->turnTo(name, az)) {
            endTurn(tr("The rotator did not take the turn."), true);
            return false;
        }
    }
    m_poll->setInterval(kPollMovingMs);
    tell();
    return true;
}

void Rotator::stop()
{
    qCInfo(lcRotator) << "stop asked by the operator";
    m_renew->stop();
    m_stopSent = true;
    if (m_green) {
        say(tr("Green Heron's server has no stop: stop it at the controller."), true);
        return;
    }
    // Always sent, whatever the state shown.
    if (m_net) {
        sendWeb(QStringLiteral("stop"), 0);
    } else if (m_udp) {
        // UDP may lose one; a stop too many does no harm.
        for (int i = 0; i < 3; ++i) {
            QTimer::singleShot(i * 120, this, [this] { sendPst("<STOP>1</STOP>"); });
        }
    } else if (m_tcp) {
        sendHamlib("S");
    }
    m_target = -1.0;
    say(m_link == QLatin1String("on") ? tr("Stop sent.") : tr("Stop sent, but the rotator does not answer."), m_link != QLatin1String("on"));
}

void Rotator::endTurn(const QString& note, bool bad)
{
    m_renew->stop();
    m_target = -1.0;
    say(note, bad);
}

void Rotator::say(const QString& note, bool bad)
{
    if (!note.isEmpty()) {
        qCInfo(lcRotator).noquote() << note;
    }
    m_note = note;
    m_noteBad = bad;
    tell();
}

// ---- The web controller (LU7YS) ------------------------------------------

void Rotator::sendWeb(const QString& act, double azimuth)
{
    if (!m_net) {
        return;
    }
    QJsonObject command{{QStringLiteral("sid"), double(m_sid)},
                        {QStringLiteral("seq"), double(++m_seq)},
                        {QStringLiteral("pid"), act == QLatin1String("stop") ? 0.0 : double(m_pid)},
                        {QStringLiteral("act"), act}};
    if (act == QLatin1String("goto")) {
        command.insert(QStringLiteral("az"), azimuth);
        command.insert(QStringLiteral("ttl"), kLifeMs);
    }
    QNetworkRequest request(webUrl(m_host, m_port, QStringLiteral("/api/rotor/command")));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = m_net->post(request, QJsonDocument(command).toJson(QJsonDocument::Compact));
    const quint32 pid = m_pid;
    connect(reply, &QNetworkReply::finished, this, [this, reply, act, pid, net = m_net] {
        reply->deleteLater();
        if (net != m_net) {
            return;
        }
        const QByteArray body = reply->read(kMaxAnswer);
        const QJsonObject answer = QJsonDocument::fromJson(body).object();
        if (act == QLatin1String("stop")) {
            if (answer.isEmpty() || !yes(answer.value(QStringLiteral("accepted")), true)) {
                say(tr("The stop was not confirmed. Stop it at the controller."), true);
            }
            return;
        }
        if (pid != m_pid || m_target < 0) {
            return;   // an older press
        }
        if (answer.isEmpty()) {
            // One renewal may be lost; the next one goes in a moment.
            if (++m_missed >= 5) {
                endTurn(tr("The rotator does not answer, so the turn ended."), true);
            }
            return;
        }
        m_missed = 0;
        if (!yes(answer.value(QStringLiteral("accepted")))) {
            const QString why = answer.value(QStringLiteral("message")).toString(answer.value(QStringLiteral("reason")).toString()).left(160);
            endTurn(why.isEmpty() ? tr("The controller refused the turn.") : tr("The controller refused: %1").arg(why), true);
        }
    });
}

void Rotator::renewWeb()
{
    if (m_target < 0 || m_stopSent) {
        m_renew->stop();
        return;
    }
    sendWeb(QStringLiteral("goto"), m_target);
}

void Rotator::readWebStatus(const QByteArray& json)
{
    const QJsonObject all = QJsonDocument::fromJson(json).object();
    const QJsonObject pos = all.value(QStringLiteral("pos")).toObject();
    if (pos.isEmpty()) {
        return;
    }
    heard();
    const QJsonObject adc = all.value(QStringLiteral("adc")).toObject();
    const QJsonObject mode = all.value(QStringLiteral("mode")).toObject();
    const QJsonObject state = all.value(QStringLiteral("state")).toObject();
    const QJsonObject mains = all.value(QStringLiteral("main")).toObject();
    const QJsonObject go = all.value(QStringLiteral("goto")).toObject();
    const QJsonValue az = pos.value(QStringLiteral("az"));
    if (az.isDouble() && yes(adc.value(QStringLiteral("valid")), true)) {
        setHeading(az.toDouble());
    } else {
        m_known = false;
    }
    setMoving(yes(adc.value(QStringLiteral("moving"))));
    m_from = pos.value(QStringLiteral("lim_ccw_az")).toDouble();
    m_to = pos.value(QStringLiteral("lim_cw_az")).toDouble();
    m_autonomous = yes(mode.value(QStringLiteral("goto_autonomous")));
    // The firmware's words are Spanish; "ninguna" is none.
    const QString fault = state.value(QStringLiteral("fault")).toString().trimmed().left(120);
    m_fault = fault.compare(QLatin1String("ninguna"), Qt::CaseInsensitive) == 0 ? QString() : fault;
    m_blocked.clear();
    if (!mains.isEmpty() && !yes(mains.value(QStringLiteral("on")), true)) {
        m_blocked = tr("The rotator's power is off.");
    } else if (mode.contains(QStringLiteral("goto_allowed")) && !yes(mode.value(QStringLiteral("goto_allowed")))
               && m_target < 0 && !m_moving) {
        const QString why = mode.value(QStringLiteral("goto_block")).toString().trimmed().left(120);
        m_blocked = why.isEmpty() ? tr("The controller does not take a turn now.") : tr("The controller does not take a turn now: %1").arg(why);
    }
    if (m_target >= 0 && yes(go.value(QStringLiteral("done"))) && m_turnClock.elapsed() > 1000 && !m_moving) {
        endTurn(tr("There: %1.").arg(shown(m_heading)), false);
    }
    tell();
}

// ---- PstRotator -------------------------------------------------------------

void Rotator::sendPst(const QByteArray& inside)
{
    if (m_udp) {
        const QHostAddress address(m_host);
        const QByteArray packet = "<PST>" + inside + "</PST>";
        if (!address.isNull()) {
            m_udp->writeDatagram(packet, address, m_port);
            return;
        }
        QHostInfo::lookupHost(m_host, this, [this, packet](const QHostInfo& info) {
            if (m_udp && !info.addresses().isEmpty()) {
                m_udp->writeDatagram(packet, info.addresses().constFirst(), m_port);
            }
        });
    }
}

void Rotator::readPst(const QByteArray& line)
{
    for (const QByteArray& part : line.split('\r')) {
        const QByteArray text = part.trimmed();
        bool ok = false;
        if (text.startsWith("AZ:")) {
            const double az = text.mid(3).trimmed().toDouble(&ok);
            heard();
            if (ok) {
                setHeading(az);
            } else {
                m_known = false;
            }
        }
    }
    tell();
}

// ---- Hamlib rotctld ----------------------------------------------------------

void Rotator::sendHamlib(const QByteArray& line)
{
    if (m_tcp && m_tcp->state() == QAbstractSocket::ConnectedState) {
        m_hamlibAsked.append(line == "p" ? 'p' : 'c');
        m_tcp->write(line + '\n');
    }
}

void Rotator::readHamlib(const QByteArray& line)
{
    if (m_hamlibAsked.isEmpty()) {
        return;
    }
    heard();
    if (line.startsWith("RPRT")) {
        // Of a command, or of a position that could not be read.
        const char asked = m_hamlibAsked.takeFirst();
        m_hamlibLine = 0;
        const int code = line.mid(4).trimmed().toInt();
        if (asked == 'p') {
            m_known = false;
        } else if (code != 0 && m_target >= 0) {
            endTurn(tr("The rotator refused the turn (Hamlib %1).").arg(code), true);
        } else if (code != 0 && m_stopSent) {
            say(tr("The stop was not confirmed. Stop it at the controller."), true);
        }
    } else if (m_hamlibAsked.constFirst() == 'p') {
        // Two lines: the azimuth and the elevation.
        if (m_hamlibLine == 0) {
            bool ok = false;
            const double az = line.toDouble(&ok);
            if (ok) {
                setHeading(az);
            } else {
                m_known = false;
            }
            m_hamlibLine = 1;
        } else {
            m_hamlibLine = 0;
            m_hamlibAsked.removeFirst();
        }
    }
    tell();
}

QVariantMap Rotator::state() const
{
    return {{QStringLiteral("set"), !m_setup.kind.isEmpty()},
            {QStringLiteral("name"), m_setup.name},
            {QStringLiteral("kind"), m_setup.kind},
            {QStringLiteral("link"), m_link},
            {QStringLiteral("known"), m_known},
            {QStringLiteral("heading"), std::round(m_heading * 10.0) / 10.0},
            {QStringLiteral("moving"), m_moving},
            {QStringLiteral("target"), m_target},
            {QStringLiteral("fault"), m_fault},
            {QStringLiteral("blocked"), m_blocked},
            {QStringLiteral("canStop"), m_setup.kind != QLatin1String("greenheron")},
            {QStringLiteral("note"), m_note},
            {QStringLiteral("noteBad"), m_noteBad},
            {QStringLiteral("from"), m_from},
            {QStringLiteral("to"), m_to}};
}

void Rotator::tell()
{
    const QVariantMap now = state();
    if (now != m_last) {
        m_last = now;
        emit changed();
    }
}

} // namespace AetherSDR::mobile
