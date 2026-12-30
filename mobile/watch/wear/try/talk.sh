#!/bin/bash
# talk.sh : the test of the watch's own part of PTT (Talk.java), without a watch
cd "$(dirname "$0")" && O=$(mktemp -d) && trap 'rm -rf "$O"' EXIT; J=$(ls -d ~/.local/share/mise/installs/java/temurin-17* | head -1)/bin
"$J/javac" -d "$O" TalkTry.java ../app/src/main/java/fi/oh6oksa/oksasdr/watch/Talk.java ../app/src/main/java/fi/oh6oksa/oksasdr/watch/Voice.java && "$J/java" -cp "$O" fi.oh6oksa.oksasdr.watch.TalkTry
