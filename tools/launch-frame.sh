#!/usr/bin/env bash
set -eu
cd "$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$PWD/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=x11 SDL_VIDEO_X11_FORCE_EGL=0
export DISPLAY=${DISPLAY:-:0}
export XR_RUNTIME_JSON=${XR_RUNTIME_JSON:-$HOME/.config/openxr/1/active_runtime.json}
if [ -f test-once ]; then
    read -r T25_PROBE T25_CAPTURE T25_PRESET T25_WAVE < test-once
    rm -- test-once
    export T25_PROBE T25_CAPTURE T25_PRESET T25_WAVE
    echo "T25 launch: ${SteamAppId:-direct}" > session.log
    exec "$PWD/t2500" --xr >> session.log 2>&1
fi
exec "$PWD/t2500" --xr "$@"
