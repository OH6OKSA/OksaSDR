#pragma once

#include <QString>

namespace AetherSDR::mobile {

// The Windows program installed from the Microsoft Store (roadmap 526): the
// same files as in the zip, inside a package (mobile/windows/store). The
// Store updates it, and Windows keeps what a package writes to the registry
// to the package itself, so what the zip's program registers there the
// package's manifest says instead: the oksasdr:// links and the alert
// watch's start at the sign-in.

// This program runs from such a package. OKSASDR_FROM_STORE=1 stands in for
// it elsewhere.
bool storeCopy();

// OksaSDR's page in the Microsoft Store, where that copy gets its updates;
// empty in every other.
QString storePage();

// The manifest's start at the sign-in turned on or off (the package's
// OksaSDRAlert task). Off until the operator asks for it; what the operator
// turned off in Windows' own settings only the operator can turn on again.
void storeStartAtSignIn(bool on);

} // namespace AetherSDR::mobile
