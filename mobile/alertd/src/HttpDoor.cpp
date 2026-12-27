#include "HttpDoor.h"

#include <QHostAddress>
#include <QTcpSocket>
#include <QTimer>

namespace AetherSDR::alertd {

namespace {
constexpr qsizetype kHeadMax = 16 * 1024;
constexpr qsizetype kBodyMax = 512 * 1024;
constexpr int kVisitorsMax = 200;
constexpr int kPatienceMs = 15000;
constexpr int kLingerMs = 1000;

QByteArray phrase(int status)
{
    switch (status) {
    case 200: return "OK";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 411: return "Length Required";
    case 413: return "Content Too Large";
    case 429: return "Too Many Requests";
    case 431: return "Request Header Fields Too Large";
    case 503: return "Service Unavailable";
    default: return "Error";
    }
}
} // namespace

HttpDoor::HttpDoor(Handler handler, QObject* parent)
    : QObject(parent)
    , m_handler(std::move(handler))
{
    connect(&m_server, &QTcpServer::newConnection, this, &HttpDoor::onConnection);
}

bool HttpDoor::listen(const QHostAddress& address, quint16 port)
{
    return m_server.listen(address, port);
}

void HttpDoor::onConnection()
{
    while (QTcpSocket* socket = m_server.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            m_visitors.remove(socket);
            socket->deleteLater();
        });
        if (m_visitors.size() >= kVisitorsMax) {
            answer(socket, {503, "{\"error\":\"busy\"}"});
            continue;
        }
        m_visitors.insert(socket, {});
        socket->setReadBufferSize(kHeadMax + kBodyMax);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onData(socket); });
        // Slow or silent: shown out.
        QTimer::singleShot(kPatienceMs, socket, [socket] { socket->abort(); });
    }
}

int HttpDoor::readHead(Visitor& v)
{
    const qsizetype end = v.buffer.indexOf("\r\n\r\n");
    if (end < 0) {
        return v.buffer.size() > kHeadMax ? 431 : 0;
    }
    if (end > kHeadMax) {
        return 431;
    }
    const QList<QByteArray> lines = v.buffer.left(end).split('\n');
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    if (first.size() != 3 || !first[2].startsWith("HTTP/1.")) {
        return 400;
    }
    v.request.method = first[0];
    v.request.path = first[1].left(first[1].indexOf('?') < 0 ? first[1].size() : first[1].indexOf('?'));
    for (qsizetype i = 1; i < lines.size(); ++i) {
        const qsizetype colon = lines[i].indexOf(':');
        if (colon <= 0) {
            return 400;
        }
        const QByteArray name = lines[i].left(colon).toLower();
        // Two lengths, two readings of one message: refused.
        if (name == "content-length" && v.request.headers.contains(name)) {
            return 400;
        }
        v.request.headers.insert(name, lines[i].mid(colon + 1).trimmed());
    }
    if (v.request.headers.contains("transfer-encoding")) {
        return 411;
    }
    if (const QByteArray length = v.request.headers.value("content-length"); !length.isEmpty()) {
        bool ok = false;
        const qulonglong n = length.toULongLong(&ok);
        if (!ok || length.startsWith('+')) {
            return 400;
        }
        if (n > qulonglong(kBodyMax)) {
            return 413;
        }
        v.length = qsizetype(n);
    }
    v.bodyAt = end + 4;
    return 0;
}

void HttpDoor::onData(QTcpSocket* socket)
{
    const auto it = m_visitors.find(socket);
    if (it == m_visitors.end()) {
        socket->readAll();
        return;
    }
    it->buffer += socket->readAll();
    if (it->bodyAt < 0) {
        if (const int refused = readHead(*it); refused != 0) {
            answer(socket, {refused, "{}"}, true);
            return;
        }
        if (it->bodyAt < 0) {
            return;
        }
    }
    if (it->buffer.size() < it->bodyAt + it->length) {
        return;
    }
    HttpRequest request = std::move(it->request);
    request.body = it->buffer.mid(it->bodyAt, it->length);
    // The tunnel is the only one to reach this door, so its word is taken.
    request.from = request.headers.value("cf-connecting-ip", socket->peerAddress().toString().toLatin1());
    answer(socket, m_handler(request));
}

void HttpDoor::answer(QTcpSocket* socket, const HttpReply& reply, bool stillSending)
{
    m_visitors.remove(socket);
    const QByteArray body = reply.status == 204 ? QByteArray() : reply.json;
    QByteArray out = "HTTP/1.1 " + QByteArray::number(reply.status) + ' ' + phrase(reply.status) + "\r\n";
    out += "Content-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\n";
    if (reply.status != 204) {
        out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    }
    socket->write(out + "\r\n" + body);
    if (stillSending) {
        // Closed with data unread, the connection is reset and the answer is
        // lost on the way: what still comes is thrown away for a moment.
        QTimer::singleShot(kLingerMs, socket, [socket] { socket->disconnectFromHost(); });
    } else {
        socket->disconnectFromHost();
    }
}

} // namespace AetherSDR::alertd
