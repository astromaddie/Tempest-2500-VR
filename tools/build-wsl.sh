#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/sdk.sh build-sdk
sha256sum -c inputs.sha256
docker info >/dev/null
image="${FV_IMAGE:-t2500-linux}"
if ! docker image inspect "$image" >/dev/null 2>&1; then
  docker buildx build --platform linux/arm64 --load -t "$image" -f docker/linux.Dockerfile docker
fi
export T25_OPENXR_SOURCE="$PWD/build-sdk"
bash build-frame.sh
bash tools/package-frame.sh
docker run --rm --platform linux/arm64 -v "$PWD:/project" -w /project "$image" sh -ec '
  file build-frame/t2500 | grep -i aarch64
  if ldd build-frame/t2500 | grep "not found"; then exit 1; fi
  mkdir -p build
  LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a build-frame/t2500 --capture
  test -s build/stereo.ppm
'
