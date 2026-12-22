#!/usr/bin/env bash
# Cross-compile sable_engine for BlackBerry 10 with the GCC 9.3
# toolchain (toolchain/Dockerfile) and place it at:
#   app/lib/armle-v7/libsable_engine.so
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${BB10_GCC9_IMAGE:-vaachak/bb10-gcc9}"

build() {
  local qnx="$1" repo="$2" out="$3"
  export QNX_TARGET="$qnx" QNX_HOST="$qnx/x86_64-linux" QNX_INC="$qnx/include" QNX_PREBUILT="$qnx/arm-blackberry-qnx8eabi"
  export QNX_PREBUILT_GCCLIB="$qnx/x86_64-linux/arm-blackberry-qnx8eabi/lib/gcc/arm-blackberry-qnx8eabi/9.3.0"
  cmake -S "$repo" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/toolchains/bb10-armle-v7-gcc9.cmake" \
    -DBB10_QNX800="$qnx" \
    -DBUILD_TESTS=OFF
  cmake --build "$out" --target sable_engine
  "$qnx/bin/arm-blackberry-qnx8eabi-strip" -o "$repo/app/lib/armle-v7/libsable_engine.so" \
    "$out/engine/libsable_engine.so"
}

mkdir -p "$REPO/app/lib/armle-v7"
if [[ -n "${BB10_QNX800:-}" ]]; then
  build "$BB10_QNX800" "$REPO" "$REPO/build-bb10"
else
  docker run --rm --platform linux/amd64 -u "$(id -u):$(id -g)" -v "$REPO:/repo" "$IMAGE" \
    bash -c "$(declare -f build); build /opt/qnx800 /repo /repo/build-bb10"
fi
ls -l "$REPO/app/lib/armle-v7/libsable_engine.so"
