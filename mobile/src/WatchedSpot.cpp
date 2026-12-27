#include "WatchedSpot.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace AetherSDR::mobile {

namespace {
// A WWFF spot carries its time, not a lifetime.
constexpr qint64 kWwffLifeSec = 30 * 60;

// The dial frequencies of kBandFreqs (MobileEngineDigi.cpp), as WSJT-X's.
constexpr double kFt8Dials[] = {1.840, 3.573, 5.357, 7.074, 10.136, 14.074, 18.100, 21.074, 24.915, 28.074, 50.313, 144.174};
constexpr double kFt4Dials[] = {3.575, 7.0475, 10.140, 14.080, 18.104, 21.140, 24.919, 28.180, 50.318, 144.170};
// The audio window above the dial, and a spot rounded down to 0.1 kHz.
constexpr double kWindowMhz = 0.0030;
constexpr double kRoundingMhz = 0.0001;
} // namespace

ParkList readParkList(const QString& program, const QByteArray& body, qint64 nowMs)
{
    static const QRegularExpression refRe(QStringLiteral("^[A-Z0-9]{1,6}-[0-9]{4,5}$"));
    ParkList list;
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isArray()) {
        return list;
    }
    list.listed = 0;
    const bool pota = program == QLatin1String("POTA");
    for (const QJsonValue& value : doc.array()) {
        const QJsonObject o = value.toObject();
        WatchedSpot s;
        s.source = program;
        s.call = o.value(QStringLiteral("activator")).toString().trimmed().toUpper();
        s.park = o.value(QStringLiteral("reference")).toString().trimmed().toUpper();
        s.mode = o.value(QStringLiteral("mode")).toString().trimmed().toUpper();
        s.spotter = o.value(QStringLiteral("spotter")).toString().trimmed().toUpper();
        QString id;
        if (pota) {
            if (o.value(QStringLiteral("invalid")).toBool()) {
                continue;
            }
            id = QString::number(o.value(QStringLiteral("spotId")).toVariant().toLongLong());
            s.mhz = o.value(QStringLiteral("frequency")).toVariant().toDouble() / 1000.0;
        } else {
            id = QString::number(o.value(QStringLiteral("id")).toVariant().toLongLong());
            s.mhz = o.value(QStringLiteral("frequency_khz")).toVariant().toDouble() / 1000.0;
            const qint64 at = o.value(QStringLiteral("spot_time")).toVariant().toLongLong();
            if (at <= 0 || nowMs / 1000 - at > kWwffLifeSec) {
                continue;
            }
        }
        if (s.call.isEmpty() || s.mhz <= 0.0 || !refRe.match(s.park).hasMatch()) {
            continue;
        }
        ++list.listed;
        list.spots.append({id, s});
    }
    return list;
}

QString summitInComment(const QString& comment)
{
    // An association, a region of two letters and three digits. "SOTAI/PM187"
    // is typed too: no gap after SOTA and no dash.
    static const QRegularExpression re(QStringLiteral("(?:\\bSOTA\\s*|\\b)([A-Z0-9]{1,3}/[A-Z]{2})-?([0-9]{3})\\b"),
                                       QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(comment);
    return m.hasMatch() ? (m.captured(1) + QLatin1Char('-') + m.captured(2)).toUpper() : QString();
}

QString modeByDigitalFrequency(double mhz)
{
    const auto on = [mhz](double dial) { return mhz >= dial - kRoundingMhz && mhz <= dial + kWindowMhz; };
    // FT4 first: on 80 m its window begins inside FT8's.
    for (const double dial : kFt4Dials) {
        if (on(dial)) {
            return QStringLiteral("FT4");
        }
    }
    for (const double dial : kFt8Dials) {
        if (on(dial)) {
            return QStringLiteral("FT8");
        }
    }
    return {};
}

} // namespace AetherSDR::mobile
