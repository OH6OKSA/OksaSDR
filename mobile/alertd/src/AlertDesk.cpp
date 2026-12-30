#include "AlertDesk.h"

#include "QsoLog.h"

namespace AetherSDR::alertd {

namespace {
constexpr qint64 kAgainMs = 30LL * 60 * 1000;        // as in the app
constexpr qint64 kRecentMs = 24LL * 60 * 60 * 1000;
constexpr int kRecentMax = 100;
constexpr qint64 kHourMs = 60LL * 60 * 1000;
constexpr int kPerHour = 40;   // a rule for everything must not ring all day

// A skimmer's "-#" and an SSID's "-2" dropped.
QString bareCall(const QString& call)
{
    const qsizetype dash = call.indexOf(QLatin1Char('-'));
    return dash > 0 ? call.left(dash) : call;
}
} // namespace

AlertDesk::AlertDesk(const QHash<QString, Device>& devices, const CtyDatParser& cty)
    : m_devices(devices)
    , m_cty(cty)
{
}

void AlertDesk::judge(const mobile::WatchedSpot& spot, const QDateTime& nowUtc, const Send& send)
{
    // What was in a list when the reading began is not news.
    if (spot.old || spot.call.isEmpty()) {
        return;
    }
    mobile::SpotFacts facts;
    facts.call = spot.call;
    facts.band = mobile::QsoLog::bandOf(spot.mhz);
    facts.mode = spot.mode;
    const DxccEntity* e = m_cty.entityForCallsign(spot.call);
    const DxccEntity* by = m_cty.entityForCallsign(bareCall(spot.spotter));
    facts.country = e ? e->primaryPrefix : QString();
    facts.spotterCountry = by ? by->primaryPrefix : QString();
    facts.spotterContinent = by ? by->continent : QString();
    for (const QString& place : {spot.park, spot.summit}) {
        if (!place.isEmpty()) {
            facts.places << place;
        }
    }
    const quint32 park = spot.park.isEmpty() ? 0 : mobile::parkMark(spot.park);
    const QString place = mobile::placeName(spot.park, spot.summit);
    const qint64 now = nowUtc.toMSecsSinceEpoch();
    const QString key = spot.call + QLatin1Char('|') + facts.band;

    for (const Device& d : m_devices) {
        // Not marked as seen: a station still there alerts when the mute ends.
        if (now < d.mutedUntilMs) {
            continue;
        }
        facts.needed = d.needed(facts.country, facts.band);
        facts.newPark = !spot.park.isEmpty() && !d.parks.contains(park);
        facts.ownCountry = d.ownCountry;
        facts.ownContinent = d.ownContinent;
        const int hit = mobile::firstSpotRule(d.rules, facts);
        if (hit < 0) {
            continue;
        }
        Memory& m = m_memory[d.id];
        const auto seen = m.seen.constFind(key);
        if (seen != m.seen.constEnd() && now - *seen < kAgainMs) {
            continue;
        }
        m.seen.insert(key, now);

        AlertNote note;
        note.call = spot.call;
        note.mhz = spot.mhz;
        note.mode = spot.mode;
        note.band = facts.band;
        note.place = place;
        note.atMs = now;
        const QString country = e ? e->name : QString();
        switch (d.rules.at(hit).what) {
        case mobile::SpotRule::What::Calls:
            note.why = country.isEmpty() ? QStringLiteral("On your list") : QStringLiteral("On your list, %1").arg(country);
            break;
        case mobile::SpotRule::What::Needed:
            note.why = facts.needed == 2 ? QStringLiteral("A new DXCC: %1").arg(country)
                                         : QStringLiteral("New on %1: %2").arg(facts.band, country);
            break;
        case mobile::SpotRule::What::Countries:
            note.why = country;
            break;
        case mobile::SpotRule::What::NewPark:
            note.why = country.isEmpty() ? QStringLiteral("A new park") : QStringLiteral("A new park, %1").arg(country);
            break;
        case mobile::SpotRule::What::Places:
            note.why = country;
            break;
        }
        // Four decimals at most, two at least: 14.0235, 7.074, 28.01.
        QString mhz = QString::number(spot.mhz, 'f', 4);
        while (mhz.endsWith(QLatin1Char('0')) && mhz.size() - mhz.indexOf(QLatin1Char('.')) > 3) {
            mhz.chop(1);
        }
        note.title = (spot.call + QLatin1Char(' ') + mhz + QLatin1Char(' ') + spot.mode).trimmed();
        // The park or the summit first, whatever rule found the station (Ian
        // Gilchrist VK1HF, mail 2026-12-30): several alerts at once are cut to
        // a line each. Who spotted it is left out. The apps up to 1.1 (282)
        // read the reason between the first two ". ": the form stays.
        note.body = place.isEmpty() ? facts.band : place;
        if (!note.why.isEmpty()) {
            note.body += (note.body.isEmpty() ? QString() : QStringLiteral(". ")) + note.why;
        }

        m.recent.prepend(note);
        while (m.recent.size() > kRecentMax) {
            m.recent.removeLast();
        }
        if (now < m.snoozedMs || d.quiet.covers(nowUtc.toTimeZone(d.zone).time())) {
            continue;   // in the list only
        }
        if (now - m.hourStart >= kHourMs) {
            m.hourStart = now;
            m.inHour = 0;
        }
        if (++m.inHour > kPerHour) {
            continue;
        }
        if (m.inHour == kPerHour) {
            note.body += QStringLiteral(". That is %1 alerts in an hour: the next ones go to the list only.").arg(kPerHour);
        }
        send(d, note);
    }
}

QJsonArray AlertDesk::recent(const QString& id, qint64 nowMs) const
{
    QJsonArray list;
    const auto it = m_memory.constFind(id);
    if (it == m_memory.constEnd()) {
        return list;
    }
    for (const AlertNote& n : it->recent) {
        if (nowMs - n.atMs < kRecentMs) {
            list.append(QJsonObject{{QStringLiteral("call"), n.call},
                                    {QStringLiteral("mhz"), n.mhz},
                                    {QStringLiteral("mode"), n.mode},
                                    {QStringLiteral("band"), n.band},
                                    {QStringLiteral("place"), n.place},
                                    {QStringLiteral("why"), n.why},
                                    {QStringLiteral("at"), double(n.atMs)}});
        }
    }
    return list;
}

void AlertDesk::forget(const QString& id)
{
    m_memory.remove(id);
}

void AlertDesk::snooze(const QString& id, qint64 untilMs)
{
    m_memory[id].snoozedMs = untilMs;
}

void AlertDesk::tidy(qint64 nowMs)
{
    for (auto it = m_memory.begin(); it != m_memory.end();) {
        it->seen.removeIf([nowMs](const auto& s) { return nowMs - s.value() >= kAgainMs; });
        it->recent.removeIf([nowMs](const AlertNote& n) { return nowMs - n.atMs >= kRecentMs; });
        if (it->seen.isEmpty() && it->recent.isEmpty() && nowMs >= it->snoozedMs) {
            it = m_memory.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace AetherSDR::alertd
