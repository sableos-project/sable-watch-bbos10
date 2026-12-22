# Releasing and signing

Releases are built, signed and uploaded **on the maintainer's machine**. CI
only checks pull requests; it never builds release packages and is never
given the keystore, its password or a BBID token.

## 1. One-time: a keystore

```bash
scripts/make-keystore.sh "Your Name"
```

This asks for a new password and writes `~/.rim/author.p12`. Back the file
up with its password: updates to an installed app must be signed with the
same keystore.

The watch app needs an Android keystore of its own:

```bash
scripts/make-watch-keystore.sh "Your Name"
```

It writes `~/.rim/sable-watch.p12`. Back this one up too.

## 2. Release

1. Merge the version bump (`versionNumber` and `buildId` in
   `app/bar-descriptor.xml`, `versionName` and `versionCode` in
   `watch/build.gradle.kts`, and a `CHANGELOG.md` entry).
2. Publish a GitHub release with a tag such as `v1.0.1` on `main`.
3. On your machine, from an up-to-date `main`:

```bash
git pull
export ANDROID_HOME=~/Library/Android/sdk   # ~/Android/Sdk on Linux
scripts/release-local.sh v1.0.1 ~/.rim/author.p12
```

`release-local.sh` asks for both keystore passwords, checks out the tag
and checks its version, builds the watch app, cross-compiles the engine, builds
both packages, signs and verifies the release package, returns to the branch
you were on, and uploads to the release:

- `SableWatch-<version>.bar`: signed (AUTHOR).
- `SableWatch-<version>-devmode.bar`: unsigned `-devMode` build.
- `SableWatchWear-<version>.apk`: the watch app, signed.
- `SHA256SUMS.txt`.

Local copies stay in `dist/<tag>/`. The upload needs `gh` signed in with
write access to the repository (`gh auth refresh -h github.com -s repo`). Add `~/.rim/bbidtoken.csk` as a third
argument to also request the RDK signature (see below).

To sign a single local build instead:

```bash
SABLE_DEVMODE=0 scripts/build-app-in-docker.sh
read -rs "BB10_STOREPASS?Keystore password: "; export BB10_STOREPASS
scripts/sign-bar.sh build/bar/SableWatch.bar ~/.rim/author.p12
unset BB10_STOREPASS
```

(`read -rs "VAR?prompt"` is zsh; in bash use `read -rs -p "prompt" VAR`.)

## Which signatures a device needs

| Package | Signatures | Installs on |
| --- | --- | --- |
| `-devmode.bar` | none | rooted devices; devices with a valid debug token |
| `.bar` signed with keystore only | AUTHOR | rooted devices |
| `.bar` signed with keystore + BBID token | RDK + AUTHOR | stock devices, if the signing server answers |

The RDK signature comes from BlackBerry's signing server through the BBID
token. Those servers were shut down, so a stock device refuses a package that
only has an AUTHOR signature (`failure 881 required signatures missing`).
`blackberry-signer -verify -verbose` output lists what was applied.

## Verify a download

```bash
sha256sum -c SHA256SUMS.txt --ignore-missing
```

## The watch app

A watch accepts an update only if it is signed with the same keystore as the
installed app. Test builds (`./gradlew assembleDebug`) are signed with a debug
key that differs from machine to machine. Uninstall one of those before you
install a release.

On the phone, the signed package and the `-devMode` package count as different
apps with separate data. Keep only one installed: they use the same ports.
