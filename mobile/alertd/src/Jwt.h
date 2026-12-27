// The signed tokens Apple and Google ask of a program that sends pushes:
// ES256 for Apple's key (.p8), RS256 for Google's service account.
#pragma once

#include <QByteArray>
#include <QJsonObject>

namespace AetherSDR::alertd {

enum class JwtKind { Es256, Rs256 };

// "" when the key does not fit; why says what was wrong, never the key.
QByteArray signedJwt(JwtKind kind, const QByteArray& pemKey, const QJsonObject& header, const QJsonObject& claims,
                     QByteArray* why = nullptr);

} // namespace AetherSDR::alertd
