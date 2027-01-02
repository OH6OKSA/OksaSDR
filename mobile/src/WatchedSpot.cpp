#include "WatchedSpot.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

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

QString parkInComment(const QString& comment)
{
    static const QRegularExpression wwff(QStringLiteral("\\b([A-Z0-9]{1,3}FF)-?([0-9]{4})\\b"), QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = wwff.match(comment);
    if (!m.hasMatch() && comment.contains(QLatin1String("POTA"), Qt::CaseInsensitive)) {
        static const QRegularExpression pota(QStringLiteral("\\b([A-Z]{2})-([0-9]{4,5})\\b"), QRegularExpression::CaseInsensitiveOption);
        m = pota.match(comment);
    }
    return m.hasMatch() ? (m.captured(1) + QLatin1Char('-') + m.captured(2)).toUpper() : QString();
}

QString placeName(const QString& park, const QString& summit)
{
    QStringList list;
    if (!park.isEmpty()) {
        const bool wwff = park.section(QLatin1Char('-'), 0, 0).endsWith(QLatin1String("FF"));
        list << (wwff ? QStringLiteral("WWFF ") : QStringLiteral("POTA ")) + park;
    }
    if (!summit.isEmpty()) {
        list << QStringLiteral("SOTA ") + summit;
    }
    return list.join(QLatin1String(", "));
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

QString knownModeGroup(const QString& mode)
{
    static const QSet<QString> cw = {QStringLiteral("CW"), QStringLiteral("CWU"), QStringLiteral("CWL")};
    // FreeDV is speech: the log has it under DIGITALVOICE.
    static const QSet<QString> phone = {
        QStringLiteral("SSB"), QStringLiteral("USB"), QStringLiteral("LSB"), QStringLiteral("AM"), QStringLiteral("SAM"),
        QStringLiteral("FM"), QStringLiteral("NFM"), QStringLiteral("DFM"), QStringLiteral("PHONE"),
        QStringLiteral("DIGITALVOICE"), QStringLiteral("FREEDV"), QStringLiteral("FDV"), QStringLiteral("FDVU"),
        QStringLiteral("FDVL"), QStringLiteral("C4FM"), QStringLiteral("DSTAR"), QStringLiteral("DMR")};
    // With what follows the name: PSK31, BPSK63, OLIVIA 8/250, JT65B, FST4W.
    static const QRegularExpression data(QStringLiteral(
        "^(DATA|DIGITAL|DIGU|DIGL|RTTY|FT[248]|FST4|JS8|JT[0-9]|JT[MA]|MFSK|MSK144|FSK|Q65|QRA64|[BQ8]?PSK|OLIVIA|CONTESTI"
        "|DOMINO(EX|F)?|ASCI|HELL|F(M|SK)HELL|MT63|THOR|THRB|ROS|WSPR|OPERA|ISCAT|T10|VARA|ARDOP|DYNAMIC|PKT|PACKET|PAC(TOR)?|PAX|TOR|AMTOR"
        "|CHIP|V4|SSTV|ATV|FAX|IMAGE)([^A-Z].*|[A-Z])?$"));
    const QString m = mode.trimmed().toUpper();
    if (cw.contains(m)) {
        return QStringLiteral("CW");
    }
    if (phone.contains(m)) {
        return QStringLiteral("PHONE");
    }
    return data.match(m).hasMatch() ? QStringLiteral("DATA") : QString();
}

} // namespace AetherSDR::mobile
