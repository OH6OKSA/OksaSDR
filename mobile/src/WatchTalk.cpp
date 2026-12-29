#include "WatchTalk.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace AetherSDR::mobile {

std::optional<WatchAsk> watchAsk(const QByteArray& json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    WatchAsk a;
    if (o.value(QLatin1String("here")).toBool()) {
        return a;
    }
    if (const QJsonValue v = o.value(QLatin1String("hz")); v.isDouble()) {
        a.what = WatchAsk::What::Tune;
        a.hz = v.toDouble();
        // A FLEX goes to 54 MHz, with a transverter to the GHz bands.
        return std::isfinite(a.hz) && a.hz >= 30e3 && a.hz <= 50e9 ? std::optional(a) : std::nullopt;
    }
    if (const QJsonValue v = o.value(QLatin1String("mute")); v.isBool()) {
        a.what = WatchAsk::What::Mute;
        a.on = v.toBool();
        return a;
    }
    for (const auto& [key, what] : {std::pair(QLatin1String("band"), WatchAsk::What::Band), std::pair(QLatin1String("mode"), WatchAsk::What::Mode)}) {
        const QString word = o.value(key).toString();
        if (!word.isEmpty() && word.size() <= 16) {
            a.what = what;
            a.word = word;
            return a;
        }
    }
    return std::nullopt;
}

QByteArray watchTell(const WatchState& s, bool withLists)
{
    QJsonObject o{{QStringLiteral("connected"), s.connected}};
    if (s.connected) {
        o.insert(QStringLiteral("radio"), s.radio);
        o.insert(QStringLiteral("hz"), s.hz);
        o.insert(QStringLiteral("mode"), s.mode);
        o.insert(QStringLiteral("band"), s.band);
        o.insert(QStringLiteral("s"), s.s);
        o.insert(QStringLiteral("dbm"), std::isfinite(s.dbm) ? std::round(s.dbm * 10) / 10 : -127);
        o.insert(QStringLiteral("mute"), s.mute);
        o.insert(QStringLiteral("tx"), s.tx);
        if (withLists) {
            o.insert(QStringLiteral("bands"), QJsonArray::fromStringList(s.bands));
            o.insert(QStringLiteral("modes"), QJsonArray::fromStringList(s.modes));
        }
    }
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace AetherSDR::mobile
