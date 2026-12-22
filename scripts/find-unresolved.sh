#!/usr/bin/env bash
# List symbols in the packaged app that no library in the NDK or the package provides.
# Run from the project root: bash scripts/find-unresolved.sh
set -euo pipefail
IMAGE="${BBNDK_IMAGE:-novelprofessor/bbndk@sha256:c1c619539c050eae5895eccb6ed5fb3c40a808663402edada44bf1370018727e}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
chmod 755 "$TMP"  # the image runs as another user
unzip -q -j build/bar/SableWatch.bar native/SableWatch.so native/SableWatchService native/lib/libsable_engine.so -d "$TMP"

docker run --rm --platform linux/amd64 -v "$TMP:/pkg:ro" "$IMAGE" bash -c '
  source /home/admin/bin/bbndk/bbndk-env_10_3_1_995.sh >/dev/null
  export LC_ALL=C
  RE=ntoarm-readelf
  : > /tmp/defined; : > /tmp/seen
  queue="/pkg/SableWatch.so /pkg/SableWatchService /pkg/libsable_engine.so"
  # Walk every library the two objects depend on, directly or indirectly.
  while [[ -n "$queue" ]]; do
    set -- $queue; f=$1; shift; queue="$*"
    $RE -W --dyn-syms "$f" | awk "\$7!=\"UND\" && \$5!=\"LOCAL\" && NF>=8 {sub(/@.*/,\"\",\$8); print \$8}" >> /tmp/defined
    for n in $($RE -d "$f" | sed -n "s/.*(NEEDED).*\[\(.*\)\].*/\1/p"); do
      grep -qxF "$n" /tmp/seen && continue
      echo "$n" >> /tmp/seen
      p=/pkg/$n
      [[ -e "$p" ]] || p=$(find "$QNX_TARGET/armle-v7" -name "$n" 2>/dev/null | head -n 1)
      if [[ -n "$p" ]]; then queue="$queue $p"; else echo "LIBRARY NOT FOUND: $n"; fi
    done
  done
  sort -u /tmp/defined -o /tmp/defined
  for f in /pkg/SableWatch.so /pkg/SableWatchService /pkg/libsable_engine.so; do
    echo "== unresolved in ${f##*/} =="
    $RE -W --dyn-syms "$f" | awk "\$7==\"UND\" && \$5==\"GLOBAL\" && NF>=8 {sub(/@.*/,\"\",\$8); print \$8}" | sort -u | comm -23 - /tmp/defined | ntoarm-c++filt
  done
'
