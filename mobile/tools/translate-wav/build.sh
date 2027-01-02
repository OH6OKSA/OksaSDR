#!/bin/bash
# build.sh [OUTDIR]: builds translate-wav (the live translation on a sound
# file, roadmap 585) on Linux with the system's Qt and zlib.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
ROOT="$(cd ../../.. && pwd)"
OUT="${1:-${TMPDIR:-/tmp}/translate-wav}"
mkdir -p "$OUT"
LIB="$ROOT/third_party/speech/lib/linux/liboksaspeech.a"
[ -f "$LIB" ] || "$ROOT/mobile/tools/build-speech.sh" linux
MOC="$(pkg-config --variable=libexecdir Qt6Core)/moc"
for h in LiveTranslation SpeechPacks; do
    "$MOC" "$ROOT/mobile/src/$h.h" -o "$OUT/moc_$h.cpp"
done
${CXX:-g++} -std=c++20 -O2 -g -Wall -Wextra -Wno-sfinae-incomplete -fPIC -DOKSASDR_SPEECH_ADDRESS='""' ${EXTRA_CXXFLAGS:-} $(pkg-config --cflags Qt6Core Qt6Network zlib) \
    -I"$ROOT/src" -I"$ROOT/mobile/src" -I"$ROOT/third_party/speech/include" -isystem "$ROOT/third_party/r8brain" \
    main.cpp "$ROOT/mobile/src/LiveTranslation.cpp" "$ROOT/mobile/src/SpeechPacks.cpp" \
    "$OUT/moc_LiveTranslation.cpp" "$OUT/moc_SpeechPacks.cpp" \
    "$ROOT/src/core/Resampler.cpp" \
    "$LIB" -o "$OUT/translate-wav" $(pkg-config --libs Qt6Core Qt6Network zlib) -lpthread -ldl -lm
echo "$OUT/translate-wav"
