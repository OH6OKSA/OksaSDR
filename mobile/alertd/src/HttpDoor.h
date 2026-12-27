// The small door the app knocks on: HTTP/1.1, one request a connection,
// strict limits. It is meant to stand behind a tunnel or a proxy that does
// the encryption, never on the open internet by itself.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QTcpServer>

#include <functional>

class QTcpSocket;

namespace AetherSDR::alertd {

struct HttpRequest {
    QByteArray method;
    QByteArray path;
    QHash<QByteArray, QByteArray> headers;   // names in lower case
    QByteArray body;
    QByteArray from;   // the caller's address, as the tunnel tells it
};

struct HttpReply {
    int status{200};
    QByteArray json{"{}"};
};

class HttpDoor : public QObject {
    Q_OBJECT

public:
    using Handler = std::function<HttpReply(const HttpRequest&)>;

    HttpDoor(Handler handler, QObject* parent = nullptr);

    bool listen(const QHostAddress& address, quint16 port);
    quint16 port() const { return m_server.serverPort(); }

private:
    struct Visitor {
        QByteArray buffer;
        qsizetype bodyAt{-1};
        qsizetype length{0};
        HttpRequest request;
    };

    void onConnection();
    void onData(QTcpSocket* socket);
    int readHead(Visitor& v);   // 0, or the HTTP status that refuses it
    void answer(QTcpSocket* socket, const HttpReply& reply, bool stillSending = false);

    Handler m_handler;
    QTcpServer m_server;
    QHash<QTcpSocket*, Visitor> m_visitors;
};

} // namespace AetherSDR::alertd
