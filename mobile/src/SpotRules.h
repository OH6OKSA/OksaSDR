#pragma once

#include <QJsonArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTime>

namespace AetherSDR::mobile {

// OksaSDR Alert's rules (roadmap 563; the user, 2026-12-27: as HamAlert does
// it, and quiet hours). A rule says WHAT is hunted and, if wanted, on which
// bands, in which modes and heard from where: every condition of one rule
// has to hold, and any one rule is enough for an alert. An empty list of
// bands or modes means all of them.
//
// Qt Core only, and no radio, log or settings in here: the app, a watcher
// without a window and a sender for closed iPhones judge a spot by the same
// code. What the log knows (needed, hunted) comes in with the spot.
struct SpotRule {
    enum class What { Calls, Needed, Countries, NewPark, Places };

    QString id;                 // stays with the rule through edits
    bool on{true};
    What what{What::Calls};
    QStringList calls;          // Calls: whole calls, * and ? for any
    bool neededOnBand{true};    // Needed: false = only a country new on every band
    QStringList countries;      // Countries: cty.dat's primary prefixes
    QStringList places;         // Places: parks and summits, see spotRulePlaces()
    QStringList bands;          // "20m" ...; none: every band the radio reaches
    QStringList modes;          // "CW", "PHONE", "DIGITAL", or one digital mode: "PSK", "FT8" ...
    QString from;               // heard from: "" anywhere, "continent", "country"

    bool operator==(const SpotRule&) const = default;
};

// One spot, with what this station knows about it.
struct SpotFacts {
    QString call;
    QString band;
    bool reached{true};         // the radio goes there, its transverters counted (583)
    QString mode;               // as spotted: CW, SSB, FT8 ...; "" not known
    QString country;            // primary prefix, "" not known
    int needed{0};              // 0 worked on the band, 1 new on it, 2 new altogether
    bool newPark{false};
    QStringList places;         // the park and the summit it is on: "AU-1234", "VK1/AC-040"
    QString spotterCountry;
    QString spotterContinent;
    QString ownCountry;
    QString ownContinent;
};

// Quiet hours, by this device's own clock. From 22.00 to 7.00 goes over
// midnight; the same time twice is no quiet hours at all.
struct QuietHours {
    bool on{false};
    int fromMinute{22 * 60};
    int toMinute{7 * 60};

    bool covers(const QTime& now) const;
};

// A spot's mode as a rule's kind of mode, "" when it is not known.
QString spotModeKind(const QString& mode);
// One digital mode by the name a rule knows it by: PSK for PSK31 and BPSK63.
// "" for one that only says digital (DIGU), and for CW and phone.
QString spotDigitalMode(const QString& mode);

// Whether the rule says what it hunts: an empty list of calls hunts nothing.
bool spotRuleComplete(const SpotRule& rule);
bool spotRuleMatches(const SpotRule& rule, const SpotFacts& spot);
// The first rule that is on and holds; -1 for none.
int firstSpotRule(const QList<SpotRule>& rules, const SpotFacts& spot);

// Typed calls into a clean list: upper case, each once.
QStringList spotRuleCalls(const QString& typed);
// Typed parks and summits the same way. An entry is a whole reference
// (AU-0001, VK1/AC-040), the part before its dash or slash (AU and VKFF for
// the parks of a programme's country, VK1 for a SOTA association, VK1/AC for
// its region), or has * and ? in it.
QStringList spotRulePlaces(const QString& typed);

// What *All* is for a watcher that does not know the radio (the alert server,
// the desktop's own watch): the bands up to 6 m, and ABOVE.
QStringList spotRuleAllBands(const QStringList& above);

QJsonArray spotRulesToJson(const QList<SpotRule>& rules);
// A rule that would alert on nothing sensible (no calls, no countries) or is
// not understood is left out.
QList<SpotRule> spotRulesFromJson(const QJsonArray& json);

// A hunted park as the alert sender keeps it: four bytes of its reference's
// SHA-256, enough to know it again and nothing to read a log from.
quint32 parkMark(const QString& reference);

} // namespace AetherSDR::mobile
