// The country of a call signed with a slash (roadmap 588), by the app's own
// cty.dat. Run: mobile/tests/run.sh
#include "../../src/core/CtyDatParser.h"

#include <cstdio>

using namespace AetherSDR;

int main()
{
    CtyDatParser cty;
    if (!cty.loadFromFile(QStringLiteral("../../resources/cty.dat"))) {
        std::printf("FAIL cty.dat was not read\n");
        return 1;
    }
    struct Case { const char* call; const char* country; };
    const Case cases[] = {
        // A call area and a state: the station's own country.
        {"W1AW/8MI", "United States"}, {"W1AW/7MT", "United States"}, {"W1AW/5NM", "United States"},
        {"W1AW/9AL", "United States"}, {"K1ABC/2ID", "United States"}, {"W1AW/4", "United States"},
        {"W1AW/0CO", "United States"}, {"VA3SHC/W2", "United States"}, {"K1ABC/P", "United States"},
        // A real prefix after the slash still counts.
        {"G3ABC/VK4", "Australia"}, {"DL1ABC/3DA0", "Kingdom of Eswatini"}, {"DL1ABC/9A2", "Croatia"},
        {"DL1ABC/5B4", "Cyprus"}, {"DL1ABC/4X1", "Israel"}, {"DL1ABC/8P6", "Barbados"},
        {"DL1ABC/EA8", "Canary Islands"}, {"DL1ABC/UA2F", "Kaliningrad"}, {"K1ABC/KH6", "Hawaii"},
        {"JA1ABC/8", "Japan"}, {"JR1WVU/1", "Japan"}, {"OH6OKSA", "Finland"}, {"OH6OKSA/OH0", "Aland Islands"},
    };
    int failed = 0;
    for (const Case& c : cases) {
        const DxccEntity* e = cty.entityForCallsign(QString::fromLatin1(c.call));
        const QString got = e ? e->name : QStringLiteral("none");
        if (got != QLatin1String(c.country)) {
            ++failed;
            std::printf("FAIL %s: %s, not %s\n", c.call, qPrintable(got), c.country);
        }
    }
    std::printf("cty: %d checks, %d failed\n", int(std::size(cases)), failed);
    return failed ? 1 : 0;
}
