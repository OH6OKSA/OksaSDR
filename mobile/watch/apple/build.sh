#!/usr/bin/env bash
# The Apple Watch app on a Mac with Xcode (roadmap 531).
#
#   build.sh device OUT_DIR       OksaWatch.app for a watch, unsigned (the iPhone
#                                 app's export signs it)
#   build.sh simulator OUT_DIR    the same for the simulator
#
# From the environment: BUNDLE_ID (the iPhone app's), BUILD_NUMBER.
set -euo pipefail

where=${1:?device or simulator}
out=${2:?out dir}
here=$(cd "$(dirname "$0")" && pwd)
case "$where" in
    device) sdk=watchos ;;
    simulator) sdk=watchsimulator ;;
    *) echo "device or simulator"; exit 2 ;;
esac
mkdir -p "$out"
rm -rf "$out/xcode-$sdk"      # a second try may be with another Xcode
cmake -S "$here" -B "$out/xcode-$sdk" -G Xcode \
    -DCMAKE_SYSTEM_NAME=watchOS \
    -DCMAKE_OSX_SYSROOT="$sdk" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="${WATCHOS_DEPLOYMENT_TARGET:-11.0}" \
    -DAETHER_MOBILE_BUNDLE_ID="${BUNDLE_ID:-com.aethersdr.mobile}" \
    -DAETHER_MOBILE_BUILD_NUMBER="${BUILD_NUMBER:-1}"
xcodebuild -project "$out/xcode-$sdk/OksaWatch.xcodeproj" -target OksaWatch -configuration Release -sdk "$sdk" \
    CODE_SIGNING_ALLOWED=NO DEBUG_INFORMATION_FORMAT=dwarf-with-dsym build > "$out/$sdk.log" 2>&1 ||
    { grep -E "error:|BUILD" "$out/$sdk.log" | sort -u | head -80; exit 1; }
grep -E "warning: " "$out/$sdk.log" | grep "$here" | sort -u | head -40 || true
app=$(find "$out/xcode-$sdk" -maxdepth 3 -name 'OksaWatch.app' -type d | head -1)
test -n "$app" || { echo "ERROR: no OksaWatch.app"; exit 1; }
rm -rf "$out/OksaWatch.app"
ditto "$app" "$out/OksaWatch.app"
lipo -info "$out/OksaWatch.app/OksaWatch"
plutil -p "$out/OksaWatch.app/Info.plist"
