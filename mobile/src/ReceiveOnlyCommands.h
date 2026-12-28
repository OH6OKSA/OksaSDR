#pragma once

#include <QString>
#include <QStringList>

namespace AetherSDR::mobile {

// The whole list of what FlexReceiver (roadmap 413 d) ever says to a radio.
// Not here: xmit, transmit, cw, cwx, atu, amplifier, interlock, tx=1, a stream
// of type remote_audio_tx or dax_tx, netcw.
inline bool receiveOnlyCommand(const QString& command)
{
    if (command.contains(QLatin1Char('\n')) || command.contains(QLatin1Char('\r')) || command.contains(QLatin1String("tx=1"))) {
        return false;
    }
    static const QStringList whole{
        QStringLiteral("client gui"),       QStringLiteral("client ip"),     QStringLiteral("client program OksaSDR"),
        QStringLiteral("keepalive enable"), QStringLiteral("sub slice all"), QStringLiteral("sub pan all"),
        QStringLiteral("sub meter all"),    QStringLiteral("ping"),
    };
    if (whole.contains(command)) {
        return true;
    }
    static const QStringList starts{
        QStringLiteral("client udpport "),     QStringLiteral("client set enforce_network_mtu="),
        QStringLiteral("display panafall create "), QStringLiteral("display panafall set "),
        QStringLiteral("display pan set "),
        QStringLiteral("display pan remove "), QStringLiteral("slice create pan="),
        QStringLiteral("slice remove "),       QStringLiteral("slice tune "),
        QStringLiteral("filt "),               QStringLiteral("stream create type=remote_audio_rx "),
    };
    for (const QString& s : starts) {
        if (command.startsWith(s)) {
            return true;
        }
    }
    // The slice: its mode, and the transmit taken off it. Nothing else.
    const QStringList w = command.split(QLatin1Char(' '));
    return w.size() == 4 && w.at(0) == QLatin1String("slice") && w.at(1) == QLatin1String("set")
        && (w.at(3) == QLatin1String("tx=0") || w.at(3).startsWith(QLatin1String("mode=")));
}

} // namespace AetherSDR::mobile
