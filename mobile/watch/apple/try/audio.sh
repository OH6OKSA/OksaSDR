#!/bin/bash
# audio.sh TOOLCHAIN/usr/bin : the speaker and the microphone on one audio session (AudioTry.swift), against a made-up AVFoundation, on Linux
cd "$(dirname "$0")" && O=$(mktemp -d) && trap 'rm -rf "$O"' EXIT; B=$(readlink -f "$1"); H=$PWD; cd "$O" || exit 1
"$B/swiftc" -swift-version 5 -parse-as-library -emit-module -emit-library -static -module-name AVFoundation "$H/audio/AVFoundation.swift" -o libAVFoundation.a -emit-module-path AVFoundation.swiftmodule &&
"$B/swiftc" -swift-version 5 -parse-as-library -I . -L . -lAVFoundation "$H/AudioTry.swift" "$H/../Ear.swift" "$H/../VoiceSender.swift" "$H/../Voice.swift" -o try 2>&1 | grep -E 'error' ; ./try
