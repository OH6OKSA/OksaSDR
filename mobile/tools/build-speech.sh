#!/bin/bash
# build-speech.sh TARGET: builds the live translation's library (roadmap 585,
# third_party/speech) and puts it where CMake looks for it with
# -DOKSASDR_LIVE_TRANSLATION=ON:
#   linux | windows | mac | ios | ios-sim | android
#   -> third_party/speech/lib/TARGET/liboksaspeech.a (windows: oksaspeech.lib)
# Needs the Rust toolchain (cargo, and rustup for another target than this
# machine) and a C++ compiler; android needs ANDROID_NDK_ROOT, mac and ios a Mac.
set -euo pipefail

TARGET="${1:?usage: build-speech.sh linux|windows|mac|ios|ios-sim|android}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/third_party/speech"
export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-${RUNNER_TEMP:-${TMPDIR:-/tmp}}/oksaspeech-build}"
# Without the C++ kernels the translator would be many times slower: fail instead.
export FXTRANSLATE_REQUIRE_SIMD=1
NAME=liboksaspeech.a
case "$TARGET" in
    linux) TRIPLE=x86_64-unknown-linux-gnu ;;
    windows) TRIPLE=x86_64-pc-windows-msvc; NAME=oksaspeech.lib ;;
    mac) TRIPLE=aarch64-apple-darwin; export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-14.0}" ;;
    ios) TRIPLE=aarch64-apple-ios; export IPHONEOS_DEPLOYMENT_TARGET="${IOS_DEPLOYMENT_TARGET:-18.0}" ;;
    ios-sim) TRIPLE=aarch64-apple-ios-sim; export IPHONEOS_DEPLOYMENT_TARGET="${IOS_DEPLOYMENT_TARGET:-18.0}" ;;
    android)
        TRIPLE=aarch64-linux-android
        NDK="${ANDROID_NDK_ROOT:-${ANDROID_NDK_HOME:-}}"
        [ -d "$NDK" ] || { echo "build-speech: ANDROID_NDK_ROOT not set" >&2; exit 1; }
        TC="$NDK/toolchains/llvm/prebuilt/$(uname -s | tr '[:upper:]' '[:lower:]')-x86_64/bin"
        # The app's minimum Android (QT_ANDROID_MIN_SDK_VERSION 28).
        export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$TC/aarch64-linux-android28-clang"
        export CC_aarch64_linux_android="$TC/aarch64-linux-android28-clang"
        export CXX_aarch64_linux_android="$TC/aarch64-linux-android28-clang++"
        export AR_aarch64_linux_android="$TC/llvm-ar"
        ;;
    *) echo "build-speech: unknown target $TARGET" >&2; exit 1 ;;
esac

if [ "$TRIPLE" != "$(rustc -vV | sed -n 's/^host: //p')" ]; then
    rustup target add "$TRIPLE"
fi
cargo build --release --locked --manifest-path "$SRC/Cargo.toml" --target "$TRIPLE"
mkdir -p "$SRC/lib/$TARGET"
cp "$CARGO_TARGET_DIR/$TRIPLE/release/$NAME" "$SRC/lib/$TARGET/$NAME"
# The app has another Rust library (DeepFilterNet), and Android's own C library
# a third: each brings a function of this one name, and a linker refuses the
# second. Ours gets a name of its own, in its definition and in every use.
HOST="$(rustc -vV | sed -n 's/^host: //p')"
U=""
case "$TARGET" in mac|ios|ios-sim) U=_ ;; esac
"$(rustc --print sysroot)/lib/rustlib/$HOST/bin/rust-objcopy" \
    --redefine-sym "${U}rust_eh_personality=${U}oksaspeech_eh_personality" \
    --redefine-sym "DW.ref.rust_eh_personality=DW.ref.oksaspeech_eh_personality" \
    "$SRC/lib/$TARGET/$NAME"
echo "build-speech: $SRC/lib/$TARGET/$NAME ($(du -h "$SRC/lib/$TARGET/$NAME" | cut -f1))"
