#pragma once

#include <QByteArray>

namespace AetherSDR::mobile {

// The entitlements (an XML plist) in a Mach-O file's code signature: thin
// or universal, the arm64 slice first. Empty when the data is not Mach-O,
// carries no signature, or its signature has no entitlements.
QByteArray signedEntitlements(const QByteArray& machO);

// The running app's own, read from its executable (iOS: what the App Store
// signing gave the build, roadmap 165).
QByteArray ownSignedEntitlements();

// Whether the plist turns a boolean entitlement on (<key>KEY</key><true/>).
bool entitlementOn(const QByteArray& plist, const QByteArray& key);

} // namespace AetherSDR::mobile
