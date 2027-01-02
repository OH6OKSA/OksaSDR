// OksaSDR Alert's rules (roadmap 563), without a window, a radio or a log.
// Run: mobile/tests/run.sh
#include "../src/SpotRules.h"
#include "../src/WatchedSpot.h"

#include <QJsonDocument>
#include <QStringList>

#include <algorithm>
#include <cstdio>

using namespace AetherSDR::mobile;

namespace {
int failed = 0;
int run = 0;

void check(bool ok, const char* what)
{
    ++run;
    if (!ok) {
        ++failed;
        std::printf("FAIL %s\n", what);
    }
}

SpotFacts spot(const char* call, const char* band = "20m", const char* mode = "CW")
{
    SpotFacts s;
    s.call = QString::fromLatin1(call);
    s.band = QString::fromLatin1(band);
    s.mode = QString::fromLatin1(mode);
    s.ownCountry = QStringLiteral("OH");
    s.ownContinent = QStringLiteral("EU");
    s.spotterCountry = QStringLiteral("SM");
    s.spotterContinent = QStringLiteral("EU");
    return s;
}

SpotRule calls(const char* typed)
{
    SpotRule r;
    r.id = QStringLiteral("a");
    r.calls = spotRuleCalls(QString::fromLatin1(typed));
    return r;
}
} // namespace

int main()
{
    // Calls: whole ones, and * and ? for any.
    check(spotRuleMatches(calls("VK9XY"), spot("VK9XY")), "a whole call");
    check(!spotRuleMatches(calls("VK9XY"), spot("VK9XYZ")), "a longer call is another one");
    check(!spotRuleMatches(calls("VK9XY"), spot("VK9XY/P")), "a call with /P is another one");
    check(spotRuleMatches(calls("3Y0*"), spot("3Y0J")), "3Y0* takes 3Y0J");
    check(spotRuleMatches(calls("3Y0*"), spot("3Y0J/P")), "3Y0* takes 3Y0J/P");
    check(!spotRuleMatches(calls("3Y0*"), spot("K3Y0X")), "3Y0* does not take K3Y0X");
    check(spotRuleMatches(calls("*/P"), spot("OH6OKSA/P")), "*/P");
    check(spotRuleMatches(calls("OH?AB"), spot("OH2AB")) && !spotRuleMatches(calls("OH?AB"), spot("OH22AB")), "? is one letter");
    check(!spotRuleMatches(calls("A.C"), spot("ABC")), "a dot is a dot");
    check(spotRuleMatches(calls("vk9xy; 3y0*"), spot("3Y0J")), "typed small, with a semicolon");
    check(spotRuleCalls(QStringLiteral(" a1a, A1A\nb2b ")) == QStringList({QStringLiteral("A1A"), QStringLiteral("B2B")}), "each call once");
    check(!spotRuleMatches(calls(""), spot("VK9XY")), "no calls, no alert");
    check(!spotRuleMatches(calls("*"), spot("")), "no call in the spot");

    // Needed countries.
    SpotRule needed;
    needed.what = SpotRule::What::Needed;
    SpotFacts s = spot("3Y0J");
    check(!spotRuleMatches(needed, s), "worked on the band");
    s.needed = 1;
    check(spotRuleMatches(needed, s), "new on the band");
    needed.neededOnBand = false;
    check(!spotRuleMatches(needed, s), "new on the band is not altogether new");
    s.needed = 2;
    check(spotRuleMatches(needed, s), "altogether new");
    needed.neededOnBand = true;
    check(spotRuleMatches(needed, s), "altogether new is new on the band too");

    // Chosen countries, a new park.
    SpotRule countries;
    countries.what = SpotRule::What::Countries;
    countries.countries = {QStringLiteral("JA"), QStringLiteral("ZL")};
    s = spot("JA1ABC");
    check(!spotRuleMatches(countries, s), "a country not known");
    s.country = QStringLiteral("JA");
    check(spotRuleMatches(countries, s), "a chosen country");
    s.country = QStringLiteral("SM");
    check(!spotRuleMatches(countries, s), "another country");
    SpotRule park;
    park.what = SpotRule::What::NewPark;
    check(!spotRuleMatches(park, s), "no park");
    s.newPark = true;
    check(spotRuleMatches(park, s), "a new park");

    // Every condition of one rule has to hold.
    SpotRule both = calls("VK9XY");
    both.bands = {QStringLiteral("20m"), QStringLiteral("15m")};
    both.modes = {QStringLiteral("CW")};
    check(spotRuleMatches(both, spot("VK9XY", "20m", "CW")), "band and mode right");
    check(!spotRuleMatches(both, spot("VK9XY", "40m", "CW")), "the wrong band");
    check(!spotRuleMatches(both, spot("VK9XY", "20m", "FT8")), "the wrong mode");
    check(spotRuleMatches(both, spot("VK9XY", "20m", "")), "a mode not known passes");

    // All bands: only those the radio reaches; a band chosen by name always.
    SpotRule every = calls("VK*");
    SpotFacts two = spot("VK3ABC", "2m", "CW");
    check(spotRuleMatches(every, two), "All takes 2 m of a radio that reaches it");
    two.reached = false;
    check(!spotRuleMatches(every, two), "All leaves out a band the radio does not reach");
    every.bands = {QStringLiteral("2m")};
    check(spotRuleMatches(every, two), "2 m chosen by name alerts anyway");
    const QStringList named = spotRuleAllBands({QStringLiteral("2m")});
    check(named.contains(QStringLiteral("6m")) && named.contains(QStringLiteral("2m")) && !named.contains(QStringLiteral("70cm")),
          "All by name for the alert server");
    check(spotModeKind(QStringLiteral("usb")) == QLatin1String("PHONE"), "USB is phone");
    check(spotModeKind(QStringLiteral("RTTY")) == QLatin1String("DIGITAL"), "RTTY is digital");

    // One digital mode.
    SpotRule psk = calls("VK*");
    psk.modes = {QStringLiteral("PSK")};
    check(spotRuleMatches(psk, spot("VK3ABC", "20m", "PSK31")) && spotRuleMatches(psk, spot("VK3ABC", "20m", "bpsk63")), "PSK is every PSK");
    check(!spotRuleMatches(psk, spot("VK3ABC", "20m", "FT8")) && !spotRuleMatches(psk, spot("VK3ABC", "20m", "RTTY"))
              && !spotRuleMatches(psk, spot("VK3ABC", "20m", "CW")) && !spotRuleMatches(psk, spot("VK3ABC", "20m", "USB")),
          "and nothing else");
    check(spotRuleMatches(psk, spot("VK3ABC", "20m", "DIGU")) && spotRuleMatches(psk, spot("VK3ABC", "20m", "")), "only digital, or not known, passes");
    psk.modes << QStringLiteral("CW");
    check(spotRuleMatches(psk, spot("VK3ABC", "20m", "CW")) && !spotRuleMatches(psk, spot("VK3ABC", "20m", "FT4")), "PSK and CW");
    // Olivia hunted, never FT8 (Ian Gilchrist VK1HF, 2026-12-28).
    SpotRule olivia = calls("VK*");
    olivia.modes = {QStringLiteral("OLIVIA"), QStringLiteral("JS8")};
    check(spotDigitalMode(QStringLiteral("Olivia 8/250")) == QLatin1String("OLIVIA")
              && spotDigitalMode(QStringLiteral("JS8Call")) == QLatin1String("JS8"), "Olivia's and JS8's names");
    check(spotRuleMatches(olivia, spot("VK3ABC", "20m", "OLIVIA")) && spotRuleMatches(olivia, spot("VK3ABC", "20m", "JS8"))
              && !spotRuleMatches(olivia, spot("VK3ABC", "20m", "FT8")) && !spotRuleMatches(olivia, spot("VK3ABC", "20m", "CW")),
          "Olivia and JS8, no FT8");
    psk.modes = {QStringLiteral("CW")};
    check(!spotRuleMatches(psk, spot("VK3ABC", "20m", "DIGU")), "digital is not CW");
    psk.modes = {QStringLiteral("DIGITAL")};
    check(spotRuleMatches(psk, spot("VK3ABC", "20m", "PSK31")), "PSK is digital");
    check(spotDigitalMode(QStringLiteral("MFSK16")) == QLatin1String("MFSK") && spotDigitalMode(QStringLiteral("SSB")).isEmpty(), "the family's name");

    // Parks and summits by where they are.
    SpotRule places;
    places.what = SpotRule::What::Places;
    places.places = spotRulePlaces(QStringLiteral("au, vkff VK1/"));
    s = spot("VK3ABC/P");
    check(!spotRuleMatches(places, s), "no park, no summit");
    s.places = {QStringLiteral("AU-1234")};
    check(spotRuleMatches(places, s), "AU is AU-1234");
    s.places = {QStringLiteral("VKFF-0001")};
    check(spotRuleMatches(places, s), "VKFF is VKFF-0001");
    s.places = {QStringLiteral("AUFF-0001")};
    check(!spotRuleMatches(places, s), "AU is not AUFF-0001");
    s.places = {QStringLiteral("VK1/AC-040")};
    check(spotRuleMatches(places, s), "VK1/ is VK1/AC-040");
    s.places = {QStringLiteral("VK2/HU-093")};
    check(!spotRuleMatches(places, s), "VK1/ is not VK2");
    places.places = spotRulePlaces(QStringLiteral("VK2"));
    check(spotRuleMatches(places, s), "VK2 is VK2/HU-093");
    places.places = spotRulePlaces(QStringLiteral("VK2/HU"));
    check(spotRuleMatches(places, s), "a region");
    places.places = spotRulePlaces(QStringLiteral("VK2/HU-093"));
    check(spotRuleMatches(places, s), "one summit");
    places.places = spotRulePlaces(QStringLiteral("VK2/HU-09"));
    check(!spotRuleMatches(places, s), "not half a number");
    places.places = spotRulePlaces(QStringLiteral("VK?/*"));
    check(spotRuleMatches(places, s), "with wildcards");
    places.bands = {QStringLiteral("40m")};
    check(!spotRuleMatches(places, s), "the band counts here too");
    check(summitInComment(QStringLiteral("SOTA HA/EM-002")) == QLatin1String("HA/EM-002")
              && summitInComment(QStringLiteral("SSB 59 from SOTAI/PM187")) == QLatin1String("I/PM-187")
              && summitInComment(QStringLiteral("vk1/ac-040 cw tu")) == QLatin1String("VK1/AC-040"),
          "a summit in a comment");
    check(summitInComment(QStringLiteral("POTA US-1234")).isEmpty() && summitInComment(QStringLiteral("F/DL1ABC 599")).isEmpty()
              && summitInComment(QStringLiteral("59/59 tnx")).isEmpty() && summitInComment(QStringLiteral("UARL-35")).isEmpty(),
          "no summit in a comment");
    check(parkInComment(QStringLiteral("VKFF-1945 SSB CQ CQ PARKS")) == QLatin1String("VKFF-1945")
              && parkInComment(QStringLiteral("wwff ohff0123")) == QLatin1String("OHFF-0123")
              && parkInComment(QStringLiteral("POTA US-1234 CW")) == QLatin1String("US-1234"),
          "a park in a comment");
    check(parkInComment(QStringLiteral("IC-7300 100W")).isEmpty() && parkInComment(QStringLiteral("TS-2000 tnx")).isEmpty()
              && parkInComment(QStringLiteral("SOTA HA/EM-002")).isEmpty() && parkInComment(QStringLiteral("CW up 2")).isEmpty(),
          "a radio's name is no park");
    check(placeName(QStringLiteral("VKFF-1945"), {}) == QLatin1String("WWFF VKFF-1945")
              && placeName(QStringLiteral("AU-1234"), QStringLiteral("VK1/AC-040")) == QLatin1String("POTA AU-1234, SOTA VK1/AC-040")
              && placeName({}, {}).isEmpty(),
          "a place as an alert says it");

    // Heard from.
    SpotRule near = calls("VK9XY");
    near.from = QStringLiteral("country");
    check(!spotRuleMatches(near, spot("VK9XY")), "heard in Sweden, not in Finland");
    near.from = QStringLiteral("continent");
    check(spotRuleMatches(near, spot("VK9XY")), "heard in Europe");
    s = spot("VK9XY");
    s.spotterContinent = QStringLiteral("NA");
    check(!spotRuleMatches(near, s), "heard in America");
    s.spotterContinent.clear();
    check(spotRuleMatches(near, s), "a place not known passes");

    // One rule of many, and one that is off.
    QList<SpotRule> rules{calls("OH0X"), both, calls("VK*")};
    check(firstSpotRule(rules, spot("VK9XY")) == 1, "the first that holds");
    rules[1].on = false;
    check(firstSpotRule(rules, spot("VK9XY")) == 2, "one that is off is passed over");
    check(firstSpotRule(rules, spot("DL1ABC")) == -1, "none");

    // Quiet hours.
    QuietHours q;
    check(!q.covers(QTime(3, 0)), "off");
    q.on = true;
    check(q.covers(QTime(22, 0)) && q.covers(QTime(23, 59)) && q.covers(QTime(0, 0)) && q.covers(QTime(6, 59)), "over midnight");
    check(!q.covers(QTime(7, 0)) && !q.covers(QTime(21, 59)) && !q.covers(QTime(12, 0)), "the day");
    q.fromMinute = 13 * 60;
    q.toMinute = 14 * 60 + 30;
    check(q.covers(QTime(13, 0)) && q.covers(QTime(14, 29)) && !q.covers(QTime(14, 30)) && !q.covers(QTime(2, 0)), "in the day");
    q.toMinute = q.fromMinute;
    check(!q.covers(QTime(13, 0)), "the same time twice");

    // Kept and read back; what is not understood is left out.
    countries.id = QStringLiteral("c");
    needed.id = QStringLiteral("n");
    needed.neededOnBand = false;
    park.id = QStringLiteral("p");
    near.id = QStringLiteral("f");
    places.id = QStringLiteral("s");
    psk.id = QStringLiteral("m");
    const QList<SpotRule> all{both, needed, countries, park, near, rules[1], places, psk};
    check(spotRulesFromJson(spotRulesToJson(all)) == all, "kept and read back");
    const QByteArray odd = R"([{"id":"1","what":"moon"},{"id":"2","what":"calls"},{"id":"3","what":"countries","countries":[]},{"id":"4","what":"places"},
        {"what":"needed"},{"id":"5","what":"calls","calls":["ok1abc"]},7,"x"])";
    const QList<SpotRule> read = spotRulesFromJson(QJsonDocument::fromJson(odd).array());
    check(read.size() == 1 && read.first().calls == QStringList{QStringLiteral("OK1ABC")} && read.first().on, "what is not understood");

    // The park programs' lists.
    const QByteArray pota = R"([{"spotId":1,"activator":"oh6abc/p","frequency":"14044","mode":"CW","reference":"FI-0123","spotter":"DL1XYZ-#"},
        {"spotId":2,"activator":"K1AA","frequency":"7032.5","mode":"","reference":"US-1234","invalid":true},
        {"spotId":3,"activator":"K1BB","frequency":"","mode":"SSB","reference":"US-1234"},
        {"spotId":4,"activator":"K1CC","frequency":"14285","mode":"SSB","reference":"nowhere"}])";
    ParkList parks = readParkList(QStringLiteral("POTA"), pota, 0);
    check(parks.listed == 1 && parks.spots.size() == 1, "POTA: only what can be used");
    const WatchedSpot p = parks.spots.value(0).second;
    check(p.call == QLatin1String("OH6ABC/P") && qAbs(p.mhz - 14.044) < 1e-9 && p.mode == QLatin1String("CW")
              && p.park == QLatin1String("FI-0123") && p.source == QLatin1String("POTA") && parks.spots.at(0).first == QLatin1String("1"),
          "POTA: the spot");
    const QByteArray wwff = R"([{"id":7,"activator":"ON3ABC","frequency_khz":7144,"mode":"SSB","reference":"ONFF-0001","spot_time":1000000},
        {"id":8,"activator":"ON3OLD","frequency_khz":7144,"mode":"SSB","reference":"ONFF-0002","spot_time":990000}])";
    parks = readParkList(QStringLiteral("WWFF"), wwff, 1000060LL * 1000);
    check(parks.listed == 1 && parks.spots.at(0).second.call == QLatin1String("ON3ABC") && qAbs(parks.spots.at(0).second.mhz - 7.144) < 1e-9,
          "WWFF: the old one left out");
    check(readParkList(QStringLiteral("POTA"), "<html>", 0).listed == -1, "no list at all");
    check(readParkList(QStringLiteral("POTA"), "[]", 0).listed == 0, "an empty list is a list");

    // A spot that names no mode.
    check(modeByDigitalFrequency(10.136) == QLatin1String("FT8") && modeByDigitalFrequency(7.0755) == QLatin1String("FT8")
              && modeByDigitalFrequency(14.0739) == QLatin1String("FT8"),
          "FT8 by the frequency");
    check(modeByDigitalFrequency(3.5752) == QLatin1String("FT4") && modeByDigitalFrequency(14.081) == QLatin1String("FT4"),
          "FT4 by the frequency");
    check(modeByDigitalFrequency(10.1201).isEmpty() && modeByDigitalFrequency(7.030).isEmpty()
              && modeByDigitalFrequency(14.195).isEmpty() && modeByDigitalFrequency(14.0705).isEmpty(),
          "no digital mode elsewhere");

    // CW, phone or digital; a name not known is none of them.
    const auto grouped = [](const char* group, const QStringList& modes) {
        return std::all_of(modes.cbegin(), modes.cend(), [group](const QString& m) { return knownModeGroup(m) == QLatin1String(group); });
    };
    check(grouped("CW", {"CW", "cw ", "CWU", "CWL"}), "CW modes");
    check(grouped("PHONE", {"SSB", "USB", "LSB", "AM", "SAM", "FM", "NFM", "DFM", "PHONE", "DIGITALVOICE", "FREEDV", "FDV", "C4FM", "DSTAR", "DMR"}),
          "phone modes");
    check(grouped("DATA", {"DATA", "DIGITAL", "DIGU", "DIGL", "RTTY", "RTTY45", "FT8", "FT4", "FT2", "JS8", "JT65", "JT65B", "JT9", "MFSK", "MFSK16",
                       "PSK", "PSK31", "BPSK63", "QPSK31", "8PSK125", "PSK125", "OLIVIA", "OLIVIA 8/250", "MSK144", "FST4W", "Q65", "SSTV", "FSKHELL", "DOMINOEX"}),
          "digital modes");
    check(grouped("", {"", " ", "SOTA", "UP", "CQ", "FMN", "DATABASE", "FT", "TORONTO"}), "not a mode");

    // Wildcards, one call against one entry.
    const auto hit = [](const char* entry, const char* call) {
        SpotRule r;
        r.on = true;
        r.what = SpotRule::What::Calls;
        r.calls = QStringList{QString::fromLatin1(entry)};
        SpotFacts f;
        f.call = QString::fromLatin1(call);
        return spotRuleMatches(r, f);
    };
    check(hit("*", "K1A") && hit("K?A", "K1A") && hit("*/P", "OH6ABC/P") && hit("3y0*", "3Y0J") && hit("K1A", "k1a"),
          "wildcards that match");
    check(hit("*A*B", "XAABAB") && hit("K1**", "K1") && hit("V*9*Y", "VK9XY") && hit("3Y0*", "3Y0"), "more stars than one");
    check(!hit("K?A", "KA") && !hit("*/P", "OH6ABC/M") && !hit("K1", "K1A") && !hit("?", "K1") && !hit("V*9*Y", "VK9XYZ")
              && !hit("3Y0*", "K3Y0X") && !hit("", "K1A"),
          "wildcards that do not");

    std::printf("%d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
