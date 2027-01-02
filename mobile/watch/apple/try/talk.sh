#!/bin/bash
# talk.sh TOOLCHAIN/usr/bin : the test of Talk.swift and Voice.swift (they need only Foundation), and the
# grammar of the rest (swiftc -parse; SwiftUI, WatchConnectivity and AVFoundation are only on a Mac)
cd "$(dirname "$0")/.." && O=$(mktemp -d) && trap 'rm -rf "$O"' EXIT
"$1/swiftc" -parse -swift-version 5 *.swift && echo "the grammar of all files: right" || exit 1
"$1/swiftc" -swift-version 5 -parse-as-library Talk.swift Voice.swift try/TalkTry.swift -o "$O/t" && "$O/t"
