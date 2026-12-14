#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ ! -x build/t2500 ]; then
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --target t2500 -j6
fi
exec build/t2500 "$@"
