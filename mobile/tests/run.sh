#!/bin/bash
# The mobile app's own small tests: Qt Core only, a few seconds.
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    spot_rules_test.cpp ../src/SpotRules.cpp ../src/WatchedSpot.cpp -o "$out/spot_rules_test" $(pkg-config --libs Qt6Core)
"$out/spot_rules_test"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    receive_only_test.cpp -o "$out/receive_only_test" $(pkg-config --libs Qt6Core)
"$out/receive_only_test"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    own_call_test.cpp -o "$out/own_call_test" $(pkg-config --libs Qt6Core)
"$out/own_call_test"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    cty_test.cpp ../../src/core/CtyDatParser.cpp -o "$out/cty_test" $(pkg-config --libs Qt6Core)
"$out/cty_test"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    lotw_users_test.cpp ../src/LotwUsers.cpp -o "$out/lotw_users_test" $(pkg-config --libs Qt6Core)
"$out/lotw_users_test"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wno-sfinae-incomplete -fPIC $(pkg-config --cflags Qt6Core) \
    watch_test.cpp ../src/TxDeadman.cpp ../src/WatchPtt.cpp ../src/WatchTalk.cpp ../src/WatchVoice.cpp ../src/WatchSound.cpp -pthread -o "$out/watch_test" $(pkg-config --libs Qt6Core)
"$out/watch_test"
