// A tap on a spot of one's own call must not transmit (issue 56), and a tap on
// any other station must still answer it.
#include "../src/OwnCall.h"

#include <cstdio>

int main()
{
    using AetherSDR::mobile::isOwnCall;
    struct Case { const char* spot; const char* mine; bool own; };
    const Case cases[] = {
        // No prefix or ending on the radio's call
        {"ZS9QQQ", "ZS9QQQ", true}, {"ZS9QQQ/P", "ZS9QQQ", true}, {"OH0/ZS9QQQ", "ZS9QQQ", true},
        {"OH0/ZS9QQQ/P", "ZS9QQQ", true}, {"ZS9QQ", "ZS9QQQ", false}, {"ZS9QQQQ", "ZS9QQQ", false},
        {"W1AAA", "ZS9QQQ", false}, {"", "ZS9QQQ", false},
        // With one
        {"ZS9QQQ", "ZS9QQQ/P", true}, {"ZS9QQQ/P", "ZS9QQQ/P", true}, {"ZS9QQQ/M", "ZS9QQQ/P", true},
        {"OH0/ZS9QQQ", "ZS9QQQ/P", true}, {"ZS9QQQ", "OH0/ZS9QQQ", true}, {"ZS9QQQ", "OH0/ZS9QQQ/P", true},
        {"ZS9QQQ", "VP2V/ZS9QQQ", true}, {"ZS9QQQ", "ZS9QQQ/7", true},
        // Another station with the same prefix or ending
        {"W1AAA/P", "ZS9QQQ/P", false}, {"OH0/W1AAA", "OH0/ZS9QQQ", false}, {"VP2V/W1AAA", "VP2V/ZS9QQQ", false},
        {"W1AAA/QRP", "K1A/QRP", false}, {"K1A", "K1A/QRP", true}, {"VE3/W1AAA", "K1A/VE3", false}, {"K1A", "K1A/VE3", true},
        // A prefix that looks like a call itself
        {"K1A", "VP2V/K1A", true}, {"K1A/P", "VP2V/K1A", true}, {"VP9/K1A", "VP2V/K1A", true}, {"VP2V/W1AAA", "VP2V/K1A", false},
        {"K5DX", "K5DX/VP2V", true}, {"K5DX/VP2V", "K5DX/VP2V", true}, {"VP2V/W1AAA", "K5DX/VP2V", false},
        {"VP2V/W1AW", "VP2V/K5DX", false}, {"VP2V/ZS9QQQ", "ZS9QQQ/P", true},
        // Not a call, or none set
        {"W1AAA/P", "TEST/P", false}, {"", "", false}, {"W1AAA/", "", false}, {"W1AAA/", "/", false},
    };
    int bad = 0;
    for (const Case& c : cases) {
        if (isOwnCall(QString::fromLatin1(c.spot), QString::fromLatin1(c.mine)) != c.own) {
            std::printf("FAIL spot %s, mine %s: expected %s\n", c.spot, c.mine, c.own ? "own" : "not own");
            ++bad;
        }
    }
    std::printf("own call: %zu cases, %d failures\n", sizeof(cases) / sizeof(*cases), bad);
    return bad ? 1 : 0;
}
