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
    // Whole numbers that a double holds exactly.
    const auto number = [&o](QLatin1String key) {
        const double v = o.value(key).toDouble(-1);
        return v > 0 && v < 9e15 && v == std::floor(v) ? qint64(v) : qint64(0);
    };
    if (o.value(QLatin1String("here")).toBool()) {
        a.ear = number(QLatin1String("ear"));
        return a;
    }
    if (const QJsonValue v = o.value(QLatin1String("ptt")); v.isBool()) {
        a.what = WatchAsk::What::Ptt;
        a.on = v.toBool();
        a.over = number(QLatin1String("over"));
        a.seen = number(QLatin1String("seen"));
        a.tap = number(QLatin1String("tap"));
        if (o.contains(QLatin1String("tap")) && !a.tap) {
            return std::nullopt;   // a tap that does not say when is not a hold
        }
        return a.over && (a.seen || !a.on) ? std::optional(a) : std::nullopt;
    }
    if (const QJsonValue v = o.value(QLatin1String("voice")); v.isString()) {
        a.what = WatchAsk::What::Voice;
        a.over = number(QLatin1String("over"));
        a.seen = number(QLatin1String("seen"));
        a.voice = QByteArray::fromBase64(v.toString().toLatin1());
        return a.over && !a.voice.isEmpty() ? std::optional(a) : std::nullopt;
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

QByteArray watchSoundTell(qint64 k, const QByteArray& piece)
{
    return "{\"k\":" + QByteArray::number(k) + ",\"sound\":\"" + piece.toBase64() + "\"}";
}

QByteArray watchTell(const WatchState& s, bool withLists)
{
    QJsonObject o{{QStringLiteral("connected"), s.connected}, {QStringLiteral("n"), s.n}};
    if (s.connected) {
        o.insert(QStringLiteral("radio"), s.radio);
        o.insert(QStringLiteral("hz"), s.hz);
        o.insert(QStringLiteral("mode"), s.mode);
        o.insert(QStringLiteral("band"), s.band);
        o.insert(QStringLiteral("s"), s.s);
        o.insert(QStringLiteral("dbm"), std::isfinite(s.dbm) ? std::round(s.dbm * 10) / 10 : -127);
        o.insert(QStringLiteral("mute"), s.mute);
        o.insert(QStringLiteral("tx"), s.tx);
        if (s.ear) {
            o.insert(QStringLiteral("ear"), true);
        }
        if (s.ptt) {
            o.insert(QStringLiteral("over"), s.over);
            o.insert(QStringLiteral("mine"), s.mine);
            o.insert(QStringLiteral("mic"), s.mic);
            if (s.tap) {
                o.insert(QStringLiteral("tap"), true);
            }
            if (s.left >= 0) {
                o.insert(QStringLiteral("left"), s.left);
            }
            if (s.late > 0) {
                o.insert(QStringLiteral("late"), s.late);
            }
            if (s.txHz > 0) {
                o.insert(QStringLiteral("txhz"), s.txHz);
            }
            if (!s.why.isEmpty()) {
                o.insert(QStringLiteral("why"), s.why);
            }
        }
        if (s.tx) {
            o.insert(QStringLiteral("w"), std::isfinite(s.watts) ? std::round(s.watts * 10) / 10 : 0);
            if (std::isfinite(s.swr) && s.swr >= 1) {
                o.insert(QStringLiteral("swr"), std::round(s.swr * 10) / 10);
            }
        }
        if (withLists) {
            o.insert(QStringLiteral("bands"), QJsonArray::fromStringList(s.bands));
            o.insert(QStringLiteral("modes"), QJsonArray::fromStringList(s.modes));
        }
    }
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace AetherSDR::mobile
