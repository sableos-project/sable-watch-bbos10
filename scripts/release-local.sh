#!/usr/bin/env bash
# Build, sign and attach a release's packages, all on the maintainer's machine.
#
#   scripts/release-local.sh v1.0.1 ~/.rim/author.p12 [~/.rim/bbidtoken.csk]
#
# Run it from main. It checks out the tag, builds the
# engine and both packages from it, returns to where you were, signs the
# release package, then uploads to the GitHub release (which must exist):
#   SableWatch-<version>.bar          signed (AUTHOR; RDK too with a token)
#   SableWatch-<version>-devmode.bar  unsigned -devMode build
#   SableWatchWear-<version>.apk      the watch app, signed
#   SHA256SUMS.txt
# Needs: docker, the NDK image, gh (signed in), a JDK 17 or later, the Android
# SDK (ANDROID_HOME) and two keystores (scripts/make-keystore.sh and
# scripts/make-watch-keystore.sh; WATCH_KEYSTORE says where the second one is).
# The keystores and passwords never leave this machine.
set -euo pipefail
TAG="${1:?usage: release-local.sh <tag> <author.p12> [bbidtoken.csk]}"
KEYSTORE="${2:?usage: release-local.sh <tag> <author.p12> [bbidtoken.csk]}"
TOKEN="${3:-}"
REPO_DIR="${REPO_DIR:-$(cd "$(dirname "$0")/.." && pwd)}"
VERSION="${TAG#v}"
export WATCH_KEYSTORE="${WATCH_KEYSTORE:-$HOME/.rim/sable-watch.p12}"
cd "$REPO_DIR"

# The tag's checkout replaces this file, so run from a copy.
if [[ -z "${SABLE_RELEASE_COPY:-}" ]]; then
  copy="$(mktemp)"
  cp "$0" "$copy"
  SABLE_RELEASE_COPY="$copy" REPO_DIR="$REPO_DIR" exec bash "$copy" "$@"
fi
trap 'rm -f "$SABLE_RELEASE_COPY"' EXIT

[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Tags look like v1.2.3 (got $TAG)." >&2; exit 1; }
[[ -f "$KEYSTORE" ]] || { echo "No keystore at $KEYSTORE (create one with scripts/make-keystore.sh)." >&2; exit 1; }
[[ -f "$WATCH_KEYSTORE" ]] || { echo "No keystore at $WATCH_KEYSTORE (create one with scripts/make-watch-keystore.sh)." >&2; exit 1; }
[[ -d "${ANDROID_HOME:-}" ]] || { echo "Set ANDROID_HOME to the Android SDK (on a Mac: ~/Library/Android/sdk)." >&2; exit 1; }
if [[ -n "$(git status --porcelain --untracked-files=no)" ]]; then
  echo "Commit or stash local changes first; the tag is checked out to build." >&2
  exit 1
fi
git fetch --tags --quiet origin
git rev-parse --verify --quiet "$TAG^{commit}" >/dev/null || { echo "No tag $TAG." >&2; exit 1; }
gh release view "$TAG" --repo sableos-project/sable-watch-bbos10 >/dev/null
if [[ -z "${BB10_STOREPASS:-}" ]]; then
  read -r -s -p "Keystore password: " BB10_STOREPASS
  echo
fi
export BB10_STOREPASS
if [[ -z "${WATCH_STOREPASS:-}" ]]; then
  read -r -s -p "Watch keystore password: " WATCH_STOREPASS
  echo
fi
export WATCH_STOREPASS

DIST="$REPO_DIR/dist/$TAG"
rm -rf "$DIST" && mkdir -p "$DIST"

ORIGINAL="$(git symbolic-ref --quiet --short HEAD || git rev-parse HEAD)"
restore() {
  git checkout --quiet "$ORIGINAL"
}
trap 'restore; rm -f "$SABLE_RELEASE_COPY"' EXIT
git checkout --quiet "$TAG"
grep -q "<versionNumber>$VERSION</versionNumber>" app/bar-descriptor.xml || {
  echo "app/bar-descriptor.xml at $TAG does not say version $VERSION." >&2
  exit 1
}
grep -q "versionName = \"$VERSION\"" watch/build.gradle.kts || {
  echo "watch/build.gradle.kts at $TAG does not say version $VERSION." >&2
  exit 1
}

# First, because it is the quickest to fail.
(cd watch && ./gradlew --no-daemon clean assembleRelease)
cp watch/build/outputs/apk/release/SableWatchWear-release.apk "$DIST/SableWatchWear-$VERSION.apk"

scripts/build-engine-bb10.sh
scripts/build-app-in-docker.sh
cp build/bar/SableWatch.bar "$DIST/SableWatch-$VERSION-devmode.bar"
SABLE_DEVMODE=0 scripts/build-app-in-docker.sh
cp build/bar/SableWatch.bar "$DIST/release.bar"
args=("$DIST/release.bar" "$KEYSTORE")
[[ -n "$TOKEN" ]] && args+=("$TOKEN")
scripts/sign-bar.sh "${args[@]}"
mv "$DIST/release-signed.bar" "$DIST/SableWatch-$VERSION.bar"
rm -f "$DIST/release.bar"

cd "$DIST"
sha256sum ./*.bar ./*.apk | sed 's|  \./|  |' > SHA256SUMS.txt
cat SHA256SUMS.txt
gh release upload "$TAG" ./*.bar ./*.apk SHA256SUMS.txt --clobber --repo sableos-project/sable-watch-bbos10
echo "Attached to $TAG. Local copies: $DIST"
