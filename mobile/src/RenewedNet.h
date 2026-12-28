#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>

namespace AetherSDR::mobile {

// A connection can die without a word: the router forgot it, the phone
// changed its network. Qt keeps an HTTP/2 connection for the next requests,
// so every one of them ran out of time on the dead one, until the system gave
// it up two hours later (POTA at the alert sender, 2026-12-28, 04.13-06.17
// UTC). After a request that ran out of time the next one gets a manager, and
// so a connection, of its own.
//
// Call it when a reply has finished, with the manager's own pointer. The old
// one is let go when what it still has under way is over.
inline void renewAfterTimeout(const QNetworkReply* reply, QNetworkAccessManager*& net)
{
    const bool ranOut = reply->error() == QNetworkReply::OperationCanceledError || reply->error() == QNetworkReply::TimeoutError;
    if (!ranOut || !net || reply->manager() != net) {
        return;
    }
    QNetworkAccessManager* old = net;
    net = new QNetworkAccessManager(old->parent());
    QTimer::singleShot(3 * 60 * 1000, old, &QObject::deleteLater);
}

} // namespace AetherSDR::mobile
