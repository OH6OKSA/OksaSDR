#!/bin/bash
# Signs the archived iOS app ad hoc with the app's entitlements, so the
# export's distribution signing carries them (roadmap 165).
#
# The iOS workflow archives with CODE_SIGNING_ALLOWED=NO (an automatically
# signed archive would need a development profile and registered devices)
# and signs in the export. The export takes the entitlements from the
# archived app's own signature and keeps those the profile allows; an
# unsigned archive has none, so without this step the TestFlight build
# would lack Multicast Networking even with it on the App ID.
#
#   ios-entitlements.sh ARCHIVE ENTITLEMENTS [KEEP_DIR]
#
# KEEP_DIR: a copy of the app as archived (before this signing) goes there,
# for the unsigned .ipa, which sideloading tools re-sign with the
# installer's own Apple ID and which must not ask for an entitlement a free
# account cannot have.
set -euo pipefail

archive="$1"
entitlements="$2"
keep="${3:-}"
app="$archive/Products/Applications/OksaSDR.app"
test -d "$app" || { echo "ERROR: no OksaSDR.app in $archive"; exit 1; }
test -f "$entitlements" || { echo "ERROR: no entitlements file $entitlements"; exit 1; }

if [ -n "$keep" ]; then
    rm -rf "$keep"
    mkdir -p "$keep"
    cp -R "$app" "$keep/"
    # A free Apple ID signs one app, not a watch app beside it.
    rm -rf "$keep/OksaSDR.app/Watch"
fi

# Nested code first: codesign refuses a bundle whose nested code is unsigned.
# None of it gets the app's entitlements.
find "$app" -depth \( -name '*.framework' -o -name '*.dylib' -o -name '*.appex' \) -print0 |
    while IFS= read -r -d '' nested; do
        codesign --force --sign - "$nested"
    done
# The watch app (roadmap 531) is an app of its own inside: signed without
# entitlements; the export gives it its own profile.
if [ -d "$app/Watch/OksaWatch.app" ]; then
    codesign --force --sign - "$app/Watch/OksaWatch.app"
fi
codesign --force --sign - --entitlements "$entitlements" --generate-entitlement-der "$app"

# What the signature now carries, read back: every key of the file must be in it.
signed=$(codesign -d --entitlements - --xml "$app" 2>/dev/null || true)
echo "Signed entitlements of $(basename "$app"):"
printf '%s\n' "$signed" | plutil -p - 2>/dev/null || printf '%s\n' "$signed"
missing=0
for key in $(plutil -convert json -o - "$entitlements" | python3 -c 'import json,sys; print("\n".join(json.load(sys.stdin)))'); do
    if printf '%s' "$signed" | grep -q "<key>$key</key>"; then
        echo "  $key: in the signature"
    else
        echo "ERROR: $key is not in the app's signature"
        missing=1
    fi
done
exit "$missing"
