#!/bin/bash
# build-speech.sh TARGET: builds the live translation's library (roadmap 585,
# third_party/speech) and puts it where CMake looks for it with
# -DOKSASDR_LIVE_TRANSLATION=ON:
#   linux | windows | mac | ios | ios-sim | android
#   -> third_party/speech/lib/TARGET/liboksaspeech.a (windows: oksaspeech.lib)
# Needs a C++ compiler (windows: clang-cl, and the MSVC environment set up);
# android needs ANDROID_NDK_ROOT, mac and ios a Mac. Rust is this one version
# on every machine; rustup fetches it, and is itself fetched where missing.
set -euo pipefail

RUST=1.101.0
TARGET="${1:?usage: build-speech.sh linux|windows|mac|ios|ios-sim|android}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/third_party/speech"
export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-${RUNNER_TEMP:-${TMPDIR:-/tmp}}/oksaspeech-build}"
# Without the C++ kernels the translator would be many times slower: fail instead.
export FXTRANSLATE_REQUIRE_SIMD=1
NAME=liboksaspeech.a
case "$TARGET" in
    linux) TRIPLE=x86_64-unknown-linux-gnu ;;
    windows)
        TRIPLE=x86_64-pc-windows-msvc; NAME=oksaspeech.lib
        # The translator's C++ kernels are written for clang's and gcc's flags
        # (-mavx2); cl.exe ignores those and the kernels then do not compile.
        PATH="$PATH:/c/Program Files/LLVM/bin"
        command -v clang-cl >/dev/null || { echo "build-speech: no clang-cl (LLVM)" >&2; exit 1; }
        export CXX_x86_64_pc_windows_msvc=clang-cl
        # The C++ headers of a newer Visual Studio may ask for a newer clang.
        export CXXFLAGS_x86_64_pc_windows_msvc=-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH
        # Git's bash has a link.exe of its own (coreutils) before MSVC's.
        [ -n "${VCToolsInstallDir:-}" ] || { echo "build-speech: the MSVC environment is not set up" >&2; exit 1; }
        export CARGO_TARGET_X86_64_PC_WINDOWS_MSVC_LINKER="${VCToolsInstallDir%[\\/]}\\bin\\Hostx64\\x64\\link.exe"
        ;;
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

if [ "$(rustc --version 2>/dev/null | cut -d' ' -f2)" != "$RUST" ]; then
    if ! command -v rustup >/dev/null; then
        curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain none
        export PATH="${CARGO_HOME:-$HOME/.cargo}/bin:$PATH"
    fi
    rustup toolchain install "$RUST" --profile minimal --no-self-update
    export RUSTUP_TOOLCHAIN="$RUST"
fi
HOST="$(rustc -vV | sed -n 's/^host: //p')"
if [ "$TRIPLE" != "$HOST" ]; then
    rustup target add "$TRIPLE"
fi
cargo build --release --locked --manifest-path "$SRC/Cargo.toml" --target "$TRIPLE"
LIB="$CARGO_TARGET_DIR/$TRIPLE/release/$NAME"
OUT="$SRC/lib/$TARGET"
mkdir -p "$OUT"
# The app has another Rust library (DeepFilterNet; on Windows it is a DLL).
# Both bring parts of Rust's runtime, and a linker refuses the second of a name:
# - std's own names carry its crate number, the same in every library one Rust
#   version built: ours get another number, as long as the first;
# - the function that handles a panic has one plain name. Ours is renamed, in
#   its definition and in every use. Not for Apple: a program there may have
#   three such functions and C++, Objective-C and DeepFilterNet have one each,
#   so ours is a weak one and gives way to the other library's.
if [ "$TARGET" = windows ]; then
    cp "$LIB" "$OUT/$NAME.new"
else
    perl -0777 -pe 's/(Cs[0-9A-Za-z]+)([0-9A-Za-z])(_(?:3std|4core|5alloc))(?=[0-9])/$1 . ($2 eq "Q" ? "R" : "Q") . $3/ge' \
        < "$LIB" > "$CARGO_TARGET_DIR/$NAME.own"
    case "$TARGET" in
        mac|ios|ios-sim) how=(--weaken-symbol=_rust_eh_personality) ;;
        *) how=(--redefine-sym rust_eh_personality=oksaspeech_eh_personality
                --redefine-sym DW.ref.rust_eh_personality=DW.ref.oksaspeech_eh_personality) ;;
    esac
    "$(rustc --print sysroot)/lib/rustlib/$HOST/bin/rust-objcopy" "${how[@]}" "$CARGO_TARGET_DIR/$NAME.own" "$OUT/$NAME.new"
    rm -f "$CARGO_TARGET_DIR/$NAME.own"
fi
# Into its place only when whole: what is there is what CMake links.
mv -f "$OUT/$NAME.new" "$OUT/$NAME"
echo "build-speech: $OUT/$NAME ($(du -h "$OUT/$NAME" | cut -f1)), Rust $RUST"
