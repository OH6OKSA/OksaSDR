#!/usr/bin/env bash
# Pictures of the Apple Watch app with a made-up radio, in the simulator, on a
# 46 mm and an Ultra 49 mm watch: pictures.sh OksaWatch.app OUT_DIR
set -euo pipefail

app=${1:?OksaWatch.app}
out=${2:?out dir}
id=$(plutil -extract CFBundleIdentifier raw "$app/Info.plist")
mkdir -p "$out"
for size in 46mm 49mm; do
    udid=$(xcrun simctl list devices available | grep -E "\($size\)" | grep -oE '[0-9A-F-]{36}' | tail -1 || true)
    if [ -z "$udid" ]; then
        type=$(xcrun simctl list devicetypes | grep -i "$size" | grep -oE 'com\.apple[^)]*' | tail -1)
        runtime=$(xcrun simctl list runtimes | grep watchOS | grep -oE 'com\.apple[^ ]*' | tail -1)
        udid=$(xcrun simctl create "oksa $size" "$type" "$runtime")
    fi
    xcrun simctl bootstatus "$udid" -b
    xcrun simctl install "$udid" "$app"
    for state in main keying onair phoneair refused lost pttoff nophone bands tap taponair tapwarn tapdim; do
        xcrun simctl terminate "$udid" "$id" 2>/dev/null || true
        xcrun simctl launch "$udid" "$id" -demo "$state"
        sleep 5
        xcrun simctl io "$udid" screenshot "$out/apple-$size-$state.png"
    done
    xcrun simctl shutdown "$udid"
done
ls -la "$out"
