#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
result="${1:-${TMPDIR:-/tmp}/mic-trigger-offline}"
"${CXX:-c++}" -std=c++17 -DFIELD_HOST -Wall -Wextra -Werror -O2 \
  native/pack.cpp native/menu.cpp native/eye.cpp native/music.cpp native/core/mic_triggers.cpp \
  native/core/settings.cpp tests/offline.cpp -o "$result"
"$result"
"$result" --queued
