#!/bin/bash
# build-dfnr.sh TARGET [WORKDIR] — builds DeepFilterNet3's C library (DFNR,
# roadmap 381) for a phone and puts it where CMake looks for it:
#   android -> third_party/deepfilter/lib/android-arm64/libdeepfilter.a
#   ios     -> third_party/deepfilter/lib/ios-arm64/libdeepfilter.a
# The source is the commit the desktop pins (scripts/setup/setup-deepfilter.sh).
# Needs the Rust toolchain (cargo, rustup) and, for android, ANDROID_NDK_ROOT;
# ios builds only on a Mac (tract's ARM kernels go through Apple's clang).
# CI caches the result by commit and target, so this runs once per change.
set -euo pipefail

TARGET="${1:?usage: build-dfnr.sh android|ios [WORKDIR]}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="${2:-${RUNNER_TEMP:-${TMPDIR:-/tmp}}/dfnr-build}"
COMMIT="$(sed -n 's/^DFNR_COMMIT="\([0-9a-f]*\)"$/\1/p' "$ROOT/scripts/setup/setup-deepfilter.sh")"
[ -n "$COMMIT" ] || { echo "build-dfnr: no DFNR_COMMIT in setup-deepfilter.sh" >&2; exit 1; }

case "$TARGET" in
    android)
        TRIPLE=aarch64-linux-android
        OUT="$ROOT/third_party/deepfilter/lib/android-arm64"
        NDK="${ANDROID_NDK_ROOT:-${ANDROID_NDK_HOME:-}}"
        [ -d "$NDK" ] || { echo "build-dfnr: ANDROID_NDK_ROOT not set" >&2; exit 1; }
        HOST_TAG="$(uname -s | tr '[:upper:]' '[:lower:]')-x86_64"
        TC="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin"
        # The app's minimum Android (QT_ANDROID_MIN_SDK_VERSION 28).
        export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$TC/aarch64-linux-android28-clang"
        export CC_aarch64_linux_android="$TC/aarch64-linux-android28-clang"
        export AR_aarch64_linux_android="$TC/llvm-ar"
        ;;
    ios)
        TRIPLE=aarch64-apple-ios
        OUT="$ROOT/third_party/deepfilter/lib/ios-arm64"
        export IPHONEOS_DEPLOYMENT_TARGET="${IOS_DEPLOYMENT_TARGET:-18.0}"
        ;;
    *)
        echo "build-dfnr: unknown target $TARGET (android or ios)" >&2
        exit 1
        ;;
esac

# Roadmap 386: DeepFilterNet's own release-lto profile (fat LTO, panic abort)
# with one codegen unit: the library linked into the app is 10.6 MB instead
# of 12.6 MB (measured 2026-12-14 on aarch64-linux-android). The stamp names
# the profile, so a library built the old way is rebuilt.
PROFILE=release-lto
STAMP="$COMMIT $PROFILE"
if [ -f "$OUT/libdeepfilter.a" ] && [ "$(cat "$OUT/COMMIT" 2>/dev/null)" = "$STAMP" ]; then
    echo "build-dfnr: $OUT already holds $STAMP"
    exit 0
fi

rustup target add "$TRIPLE"
if [ ! -d "$WORK/DeepFilterNet/.git" ]; then
    mkdir -p "$WORK"
    git clone --quiet --depth 50 https://github.com/Rikorose/DeepFilterNet.git "$WORK/DeepFilterNet"
fi
git -C "$WORK/DeepFilterNet" fetch --quiet --depth 50 origin "$COMMIT" 2>/dev/null || true
git -C "$WORK/DeepFilterNet" checkout --quiet "$COMMIT"

# The C API only (capi pulls in tract for the ONNX model, no Python, no wav).
(cd "$WORK/DeepFilterNet" && cargo build --profile "$PROFILE" --config "profile.$PROFILE.codegen-units=1" \
    -p deep_filter --features capi --target "$TRIPLE")

mkdir -p "$OUT"
cp "$WORK/DeepFilterNet/target/$TRIPLE/$PROFILE/libdf.a" "$OUT/libdeepfilter.a"
echo "$STAMP" > "$OUT/COMMIT"
echo "build-dfnr: $OUT/libdeepfilter.a ($(du -h "$OUT/libdeepfilter.a" | cut -f1)) from $STAMP"
