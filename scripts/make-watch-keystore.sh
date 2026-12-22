#!/usr/bin/env bash
# Create the Android keystore that signs the watch app, on the maintainer's
# machine. Nothing leaves this machine.
#
#   scripts/make-watch-keystore.sh ["Your Name"] [~/.rim/sable-watch.p12]
#
# Asks for a new password (or reads WATCH_STOREPASS). Back the file up with
# its password: a watch only accepts an update signed with the same keystore.
# Needs keytool, which comes with any JDK.
set -euo pipefail
NAME="${1:-Sable Watch}"
KEYSTORE="${2:-$HOME/.rim/sable-watch.p12}"

if [[ -e "$KEYSTORE" ]]; then
  echo "$KEYSTORE already exists; not overwriting it." >&2
  exit 1
fi
if [[ -z "${WATCH_STOREPASS:-}" ]]; then
  read -r -s -p "New keystore password (6 characters or more): " WATCH_STOREPASS
  echo
  read -r -s -p "Repeat it: " again
  echo
  [[ "$WATCH_STOREPASS" = "$again" ]] || { echo "Passwords differ." >&2; exit 1; }
fi
export WATCH_STOREPASS
mkdir -p "$(dirname "$KEYSTORE")"

umask 077
keytool -genkeypair -keystore "$KEYSTORE" -storetype PKCS12 -storepass:env WATCH_STOREPASS \
  -alias sablewatch -keyalg RSA -keysize 4096 -validity 9125 -dname "CN=$NAME"
echo "Created $KEYSTORE. Back it up with its password."
