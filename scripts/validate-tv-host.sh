#!/bin/sh
# Contracts with no network, Android SDK or physical console.
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
cpp=android/app/src/main/cpp
vulkan=$cpp/vulkan
cc=${CC:-cc}
cxx=${CXX:-c++}
# Keep assertions active even in release workflows. Sanitizers are optional on hosts
# without their runtimes (e.g. some Android toolchains).
san=${TV_SANITIZERS--fsanitize=address,undefined}
"$cc" -std=c11 -Wall -Wextra -Werror $san -I"$cpp" test/recovery-timing.c -o "$build/timing"
"$build/timing"
"$cxx" -std=c++17 -O2 -I"$vulkan" "$vulkan/frame_pacer.cpp" "$vulkan/tests/frame_pacer_test.cpp" -o "$build/pacing"
"$build/pacing"
"$cxx" -std=c++17 -Wall -Wextra -Werror $san -I"$vulkan" "$vulkan/tests/presentation_intervals_test.cpp" -o "$build/intervals"
"$build/intervals"
"$cc" -std=gnu11 -O1 -g $san -Ilib/include test/recovery-packetstats.c lib/src/packetstats.c lib/src/thread.c lib/src/time.c -pthread -o "$build/packetstats"
"$build/packetstats"
"$cc" -std=gnu11 -O1 -g $san -Ilib/include test/recovery-audio-order.c lib/src/audioreceiver.c lib/src/log.c \
    lib/src/thread.c lib/src/time.c lib/src/packetstats.c -pthread -o "$build/audio-order"
"$build/audio-order"
"$cxx" -std=c++17 $san -I"$cpp" test/recovery-pcm-queue.cpp -o "$build/pcm-queue"
"$build/pcm-queue"
"$cxx" -std=c++17 $san -I"$cpp" test/recovery-audio-reconnect.cpp -o "$build/audio-reconnect"
"$build/audio-reconnect"
"$cc" -std=gnu11 $san -Ilib/include test/tv-launchspec.c lib/src/launchspec.c lib/src/base64.c -o "$build/launchspec"
"$build/launchspec"
python3 test/tv-resources.py
python3 test/tv-session-probe.py
