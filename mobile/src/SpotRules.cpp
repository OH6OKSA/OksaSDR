#include "SpotRules.h"

#include <QCryptographicHash>
#include <QJsonObject>
#include <QRegularExpression>

namespace AetherSDR::mobile {

namespace {
struct WhatName { SpotRule::What what; const char* name; };
constexpr WhatName kWhat[] = {{SpotRule::What::Calls, "calls"},
                              {SpotRule::What::Needed, "needed"},
                              {SpotRule::What::Countries, "countries"},
                              {SpotRule::What::NewPark, "newPark"},
                              {SpotRule::What::Places, "places"}};

// The whole call: 3Y0* is 3Y0J and 3Y0J/P, not K3Y0X. By hand and not a
// regular expression: the sender judges every spot by every device's rules,
// and building an expression for each took most of the time (0.23 s a spot
// with a thousand devices).
bool callMatches(QStringView entry, QStringView call)
{
    qsizetype e = 0;
    qsizetype c = 0;
    qsizetype star = -1;    // the last * met, and where the call was then
    qsizetype starCall = 0;
    while (c < call.size()) {
        if (e < entry.size() && entry[e] == QLatin1Char('*')) {
            star = e++;
            starCall = c;
        } else if (e < entry.size()
                   && (entry[e] == QLatin1Char('?') || entry[e] == call[c] || entry[e].toUpper() == call[c].toUpper())) {
            ++e;
            ++c;
        } else if (star >= 0) {
            e = star + 1;
            c = ++starCall;
        } else {
            return false;
        }
    }
    while (e < entry.size() && entry[e] == QLatin1Char('*')) {
        ++e;
    }
    return e == entry.size();
}

// A park or a summit against one entry: AU is AU-1234 and not AUFF-0001,
// VK1 is VK1/AC-040.
bool placeMatches(QStringView entry, QStringView place)
{
    if (entry.isEmpty() || place.isEmpty()) {
        return false;
    }
    if (entry.contains(QLatin1Char('*')) || entry.contains(QLatin1Char('?'))) {
        return callMatches(entry, place);
    }
    if (!place.startsWith(entry, Qt::CaseInsensitive)) {
        return false;
    }
    if (place.size() == entry.size() || entry.endsWith(QLatin1Char('-')) || entry.endsWith(QLatin1Char('/'))) {
        return true;
    }
    const QChar next = place[entry.size()];
    return next == QLatin1Char('-') || next == QLatin1Char('/');
}

QStringList strings(const QJsonValue& value)
{
    QStringList list;
    for (const QJsonValue& v : value.toArray()) {
        const QString s = v.toString().trimmed();
        if (!s.isEmpty() && !list.contains(s)) {
            list << s;
        }
    }
    return list;
}
} // namespace

bool QuietHours::covers(const QTime& now) const
{
    if (!on || !now.isValid() || fromMinute == toMinute) {
        return false;
    }
    const int minute = now.hour() * 60 + now.minute();
    return fromMinute < toMinute ? minute >= fromMinute && minute < toMinute
                                 : minute >= fromMinute || minute < toMinute;
}

QString spotModeKind(const QString& mode)
{
    const QString m = mode.trimmed().toUpper();
    if (m.isEmpty()) {
        return {};
    }
    if (m == QLatin1String("CW") || m == QLatin1String("CWR") || m == QLatin1String("CWL") || m == QLatin1String("CWU")) {
        return QStringLiteral("CW");
    }
    static const QStringList phone{QStringLiteral("SSB"),  QStringLiteral("USB"), QStringLiteral("LSB"),
                                   QStringLiteral("AM"),   QStringLiteral("SAM"), QStringLiteral("FM"),
                                   QStringLiteral("NFM"),  QStringLiteral("DFM"), QStringLiteral("PHONE"),
                                   QStringLiteral("VOICE"), QStringLiteral("FREEDV"), QStringLiteral("RADE")};
    return phone.contains(m) ? QStringLiteral("PHONE") : QStringLiteral("DIGITAL");
}

QString spotDigitalMode(const QString& mode)
{
    const QString m = mode.trimmed().toUpper();
    if (spotModeKind(m) != QLatin1String("DIGITAL") || m.startsWith(QLatin1String("DIG")) || m == QLatin1String("DATA")) {
        return {};
    }
    // The family's name for its speeds: PSK31, BPSK63, QPSK31, MFSK16.
    static const QRegularExpression psk(QStringLiteral("^[BQ]?PSK"));
    if (psk.match(m).hasMatch()) {
        return QStringLiteral("PSK");
    }
    for (const QLatin1String family : {QLatin1String("RTTY"), QLatin1String("MFSK"), QLatin1String("OLIVIA"), QLatin1String("JS8"), QLatin1String("JT65"), QLatin1String("JT9")}) {
        if (m.startsWith(family)) {
            return family;
        }
    }
    return m == QLatin1String("RY") ? QStringLiteral("RTTY") : m;
}

namespace {
// A mode that is not known is let through, and so is one that says no more
// than digital: a missed DX is worse than an alert too many.
bool modeMatches(const QStringList& modes, const QString& mode)
{
    const QString kind = spotModeKind(mode);
    if (modes.isEmpty() || kind.isEmpty() || modes.contains(kind)) {
        return true;
    }
    if (kind != QLatin1String("DIGITAL")) {
        return false;
    }
    const QString one = spotDigitalMode(mode);
    for (const QString& m : modes) {
        if (m != QLatin1String("CW") && m != QLatin1String("PHONE") && (one.isEmpty() || one == m)) {
            return true;
        }
    }
    return false;
}
} // namespace

bool spotRuleComplete(const SpotRule& r)
{
    return !(r.what == SpotRule::What::Calls && r.calls.isEmpty())
        && !(r.what == SpotRule::What::Countries && r.countries.isEmpty())
        && !(r.what == SpotRule::What::Places && r.places.isEmpty());
}

bool spotRuleMatches(const SpotRule& rule, const SpotFacts& spot)
{
    if (spot.call.isEmpty()) {
        return false;
    }
    switch (rule.what) {
    case SpotRule::What::Calls: {
        bool hit = false;
        for (const QString& entry : rule.calls) {
            if (callMatches(entry, spot.call)) {
                hit = true;
                break;
            }
        }
        if (!hit) {
            return false;
        }
        break;
    }
    case SpotRule::What::Needed:
        if (spot.needed < (rule.neededOnBand ? 1 : 2)) {
            return false;
        }
        break;
    case SpotRule::What::Countries:
        if (spot.country.isEmpty() || !rule.countries.contains(spot.country, Qt::CaseInsensitive)) {
            return false;
        }
        break;
    case SpotRule::What::NewPark:
        if (!spot.newPark) {
            return false;
        }
        break;
    case SpotRule::What::Places: {
        bool hit = false;
        for (const QString& place : spot.places) {
            for (const QString& entry : rule.places) {
                hit = hit || placeMatches(entry, place);
            }
        }
        if (!hit) {
            return false;
        }
        break;
    }
    }
    if (rule.bands.isEmpty() ? !spot.reached : !rule.bands.contains(spot.band, Qt::CaseInsensitive)) {
        return false;
    }
    if (!modeMatches(rule.modes, spot.mode)) {
        return false;
    }
    // A place that is not known is let through too, as on the Spots tab's From.
    if (rule.from == QLatin1String("country")) {
        return spot.ownCountry.isEmpty() || spot.spotterCountry.isEmpty() || spot.ownCountry == spot.spotterCountry;
    }
    if (rule.from == QLatin1String("continent")) {
        return spot.ownContinent.isEmpty() || spot.spotterContinent.isEmpty()
            || spot.ownContinent == spot.spotterContinent;
    }
    return true;
}

int firstSpotRule(const QList<SpotRule>& rules, const SpotFacts& spot)
{
    for (qsizetype i = 0; i < rules.size(); ++i) {
        if (rules.at(i).on && spotRuleMatches(rules.at(i), spot)) {
            return int(i);
        }
    }
    return -1;
}

QStringList spotRuleCalls(const QString& typed)
{
    static const QRegularExpression gap(QStringLiteral("[,;\\s]+"));
    QStringList calls = typed.toUpper().split(gap, Qt::SkipEmptyParts);
    calls.removeDuplicates();
    return calls;
}

QStringList spotRulePlaces(const QString& typed)
{
    return spotRuleCalls(typed);   // the same gaps, upper case, each once
}

QStringList spotRuleAllBands(const QStringList& above)
{
    static const QStringList kUpTo6m{
        QStringLiteral("2190m"), QStringLiteral("630m"), QStringLiteral("160m"), QStringLiteral("80m"), QStringLiteral("60m"),
        QStringLiteral("40m"), QStringLiteral("30m"), QStringLiteral("20m"), QStringLiteral("17m"), QStringLiteral("15m"),
        QStringLiteral("12m"), QStringLiteral("10m"), QStringLiteral("8m"), QStringLiteral("6m")};
    return kUpTo6m + above;
}

QJsonArray spotRulesToJson(const QList<SpotRule>& rules)
{
    QJsonArray json;
    for (const SpotRule& r : rules) {
        QJsonObject o{{QStringLiteral("id"), r.id}, {QStringLiteral("on"), r.on}};
        for (const WhatName& w : kWhat) {
            if (w.what == r.what) {
                o.insert(QStringLiteral("what"), QLatin1String(w.name));
            }
        }
        if (r.what == SpotRule::What::Calls) {
            o.insert(QStringLiteral("calls"), QJsonArray::fromStringList(r.calls));
        } else if (r.what == SpotRule::What::Needed) {
            o.insert(QStringLiteral("neededOnBand"), r.neededOnBand);
        } else if (r.what == SpotRule::What::Countries) {
            o.insert(QStringLiteral("countries"), QJsonArray::fromStringList(r.countries));
        } else if (r.what == SpotRule::What::Places) {
            o.insert(QStringLiteral("places"), QJsonArray::fromStringList(r.places));
        }
        if (!r.bands.isEmpty()) {
            o.insert(QStringLiteral("bands"), QJsonArray::fromStringList(r.bands));
        }
        if (!r.modes.isEmpty()) {
            o.insert(QStringLiteral("modes"), QJsonArray::fromStringList(r.modes));
        }
        if (!r.from.isEmpty()) {
            o.insert(QStringLiteral("from"), r.from);
        }
        json.append(o);
    }
    return json;
}

QList<SpotRule> spotRulesFromJson(const QJsonArray& json)
{
    QList<SpotRule> rules;
    for (const QJsonValue& v : json) {
        const QJsonObject o = v.toObject();
        const QString what = o.value(QStringLiteral("what")).toString();
        SpotRule r;
        bool known = false;
        for (const WhatName& w : kWhat) {
            if (what == QLatin1String(w.name)) {
                r.what = w.what;
                known = true;
            }
        }
        r.id = o.value(QStringLiteral("id")).toString();
        r.on = o.value(QStringLiteral("on")).toBool(true);
        r.calls = spotRuleCalls(strings(o.value(QStringLiteral("calls"))).join(QLatin1Char(' ')));
        r.neededOnBand = o.value(QStringLiteral("neededOnBand")).toBool(true);
        r.countries = strings(o.value(QStringLiteral("countries")));
        r.places = spotRulePlaces(strings(o.value(QStringLiteral("places"))).join(QLatin1Char(' ')));
        r.bands = strings(o.value(QStringLiteral("bands")));
        r.modes = strings(o.value(QStringLiteral("modes")));
        r.from = o.value(QStringLiteral("from")).toString();
        if (!known || r.id.isEmpty() || (r.what == SpotRule::What::Calls && r.calls.isEmpty())
            || (r.what == SpotRule::What::Countries && r.countries.isEmpty())
            || (r.what == SpotRule::What::Places && r.places.isEmpty())) {
            continue;
        }
        rules << r;
    }
    return rules;
}

quint32 parkMark(const QString& reference)
{
    const QByteArray hash = QCryptographicHash::hash(reference.trimmed().toUpper().toUtf8(), QCryptographicHash::Sha256);
    return quint32(quint8(hash[0])) << 24 | quint32(quint8(hash[1])) << 16 | quint32(quint8(hash[2])) << 8 | quint8(hash[3]);
}

} // namespace AetherSDR::mobile
