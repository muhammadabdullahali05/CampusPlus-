#!/usr/bin/env sh
# CampusPulse - build (first time) and start on Linux / macOS
cd "$(dirname "$0")"
if [ ! -x build/CampusPulse ]; then
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4 || exit 1
fi
exec ./build/CampusPulse "$@"
