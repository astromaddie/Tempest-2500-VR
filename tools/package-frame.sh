#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/Tempest2500VR
mkdir -p "$out/lib"
file build-frame/t2500 | grep -i aarch64
install -m755 build-frame/t2500 "$out/t2500"
install -m755 tools/launch-frame.sh "$out/LAUNCH-STEAM-FRAME.sh"
cp upstream/src/vlm/LICENSE-MIT-0.txt "$out/"
cp build-sdk/LICENSE "$out/OpenXR-LICENSE"
docker run --rm --platform linux/arm64 --user "$(id -u):$(id -g)" \
    -v "$PWD/$out:/package" "${FV_IMAGE:-t2500-linux}" sh -ec '
    cp -L /usr/lib/aarch64-linux-gnu/libGLEW.so.2.2 /package/lib/
    cp /usr/share/doc/libglew2.2/copyright /package/lib/GLEW-copyright
    cd /package
    LD_LIBRARY_PATH="$PWD/lib" ldd ./t2500 > deps.txt
    if grep "not found" deps.txt; then exit 1; fi
    sha256sum LICENSE-MIT-0.txt OpenXR-LICENSE t2500 LAUNCH-STEAM-FRAME.sh lib/libGLEW.so.2.2 lib/GLEW-copyright > SHA256SUMS
    sha256sum -c SHA256SUMS
'
# Always list the files explicitly so a local game folder cannot slip in.
tar -C build -czf build/Tempest2500VR-arm64.tar.gz \
    Tempest2500VR/t2500 "Tempest2500VR/LAUNCH-STEAM-FRAME.sh" \
    Tempest2500VR/lib/libGLEW.so.2.2 Tempest2500VR/lib/GLEW-copyright Tempest2500VR/LICENSE-MIT-0.txt Tempest2500VR/OpenXR-LICENSE Tempest2500VR/SHA256SUMS
