#!/bin/bash
# live_translation_test.sh DIR SPANISH.wav CACHE [all]: the live translation's tests (roadmap 585),
# see live_translation_test.cpp. DIR is emptied: give it one of its own.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
MOC="$(pkg-config --variable=libexecdir Qt6Core)/moc"
for h in LiveTranslation SpeechPacks MobileTranslation; do
    "$MOC" "$ROOT/mobile/src/$h.h" -o "$out/moc_$h.cpp"
done
${CXX:-g++} -std=c++20 -O1 -g -Wall -Wextra -Wno-sfinae-incomplete -fPIC -DOKSASDR_SPEECH_ADDRESS='""' ${EXTRA_CXXFLAGS:-} $(pkg-config --cflags Qt6Core Qt6Network zlib) \
    -I"$ROOT/src" -I"$ROOT/mobile/src" -I"$ROOT/third_party/speech/include" -isystem "$ROOT/third_party/r8brain" \
    "$ROOT/mobile/tests/live_translation_test.cpp" "$ROOT/mobile/src/LiveTranslation.cpp" "$ROOT/mobile/src/SpeechPacks.cpp" "$ROOT/mobile/src/MobileTranslation.cpp" \
    "$out/moc_LiveTranslation.cpp" "$out/moc_SpeechPacks.cpp" "$out/moc_MobileTranslation.cpp" "$ROOT/src/core/Resampler.cpp" \
    "$ROOT/third_party/speech/lib/linux/liboksaspeech.a" -o "$out/test" $(pkg-config --libs Qt6Core Qt6Network zlib) -lpthread -ldl -lm
r=0
"$out/test" "$1" "$2" "$3" || r=1
"$out/test" "$1" "$2" || r=1   # the feature as the app has it
# A disk of 260 MB of its own, where the system lets one be made.
mkdir -p "$out/disk"
unshare -rm sh -c 'mount -t tmpfs -o size=260m tmpfs "$1/disk" && "$1/test" "$1/disk/languages" noroom' sh "$out" || r=1
if [ "${4:-}" = all ]; then "$out/test" "$1" all || r=1; fi
exit $r
