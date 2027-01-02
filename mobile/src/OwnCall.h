#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <algorithm>

namespace AetherSDR::mobile {

// The parts of a call that are whole calls themselves: K1ABC of K1ABC/P, both
// of VP2V/K1ABC. QRP of K1A/QRP is none.
inline QStringList callParts(const QString& call)
{
    static const QRegularExpression isCall(
        QStringLiteral("^(?:[A-Z]{1,2}|[A-Z][0-9]|[0-9][A-Z]{1,2})[0-9][A-Z0-9]*[A-Z]$"));
    return call.split(QLatin1Char('/')).filter(isCall);
}

// Whether a spot's call is this station's (mine), also when either has a
// prefix or an ending: with K1ABC/P on the radio, K1ABC and K1ABC/M are mine
// too. Both in upper case, without an SSID.
inline bool isOwnCall(const QString& call, const QString& mine)
{
    if (mine.isEmpty()) {
        return false;
    }
    const QStringList parts = call.split(QLatin1Char('/'));
    if (call == mine || parts.contains(mine)) {
        return true;
    }
    const QStringList own = callParts(mine);
    if (own.size() == 1) {
        return parts.contains(own.constFirst());
    }
    // VP2V/K1A: which of the two is the prefix is not known, and VP2V/W1AAA is
    // another station. So the longest such part of the spot's call, most
    // likely the call itself, must be one of them.
    const QStringList theirs = callParts(call);
    qsizetype longest = 0;
    for (const QString& p : theirs) {
        longest = std::max(longest, p.size());
    }
    return !theirs.isEmpty() && std::all_of(theirs.cbegin(), theirs.cend(), [&own, longest](const QString& p) {
        return p.size() < longest || own.contains(p);
    });
}

} // namespace AetherSDR::mobile
