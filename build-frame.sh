#!/bin/sh
set -eu
cd "$(dirname "$0")"
sdk=${T25_OPENXR_SOURCE:-build-sdk}
if [ -z "${T25_OPENXR_SOURCE:-}" ]; then bash tools/sdk.sh "$sdk"; fi
test -f "$sdk/CMakeLists.txt" || { echo 'Set T25_OPENXR_SOURCE to an OpenXR-SDK source directory.' >&2; exit 1; }
docker run --rm --platform linux/arm64 -v "$PWD:/project" -v "$(cd "$sdk" && pwd):/sdk:ro" -w /project "${FV_IMAGE:-t2500-linux}" sh -ec '
 cmake -S . -B build-frame -G Ninja -DCMAKE_BUILD_TYPE=Release -DT25_OPENXR_SOURCE=/sdk
 cmake --build build-frame --target t2500 -j6
 file build-frame/t2500
 ldd build-frame/t2500
 build-frame/t2500 --test
'
