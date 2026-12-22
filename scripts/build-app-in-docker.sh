#!/usr/bin/env bash
# Build and package the Cascades app + headless service inside the BB10 NDK Docker image.
# Output: build/bar/SableWatch.bar.
# Set SABLE_DEVMODE=0 to package without -devMode for signing with scripts/sign-bar.sh.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${BBNDK_IMAGE:-novelprofessor/bbndk@sha256:c1c619539c050eae5895eccb6ed5fb3c40a808663402edada44bf1370018727e}"
DEVMODE_FLAG="-devMode"
[[ "${SABLE_DEVMODE:-1}" = "0" ]] && DEVMODE_FLAG=""
mkdir -p "$REPO/build/bar"

if [[ ! -f "$REPO/app/lib/armle-v7/libsable_engine.so" ]]; then
  echo "Missing app/lib/armle-v7/libsable_engine.so: run scripts/build-engine-bb10.sh first" >&2
  exit 1
fi

docker run --rm --platform linux/amd64 -e DEVMODE_FLAG="$DEVMODE_FLAG" -v "$REPO:/repo:ro" "$IMAGE" bash -c '
    set -e
    source /home/admin/bin/bbndk/bbndk-env_10_3_1_995.sh >/dev/null
    mkdir -p /tmp/engine && cp -r /repo/engine/include /tmp/engine/
    cp -r /repo/app /tmp/app && cd /tmp/app
    make Device-Release >&2
    # shellcheck disable=SC2086 # empty when packaging for signing
    blackberry-nativepackager -package /tmp/SableWatch.bar $DEVMODE_FLAG bar-descriptor.xml >&2
    cat /tmp/SableWatch.bar
  ' > "$REPO/build/bar/SableWatch.bar"

echo "Built $REPO/build/bar/SableWatch.bar"
