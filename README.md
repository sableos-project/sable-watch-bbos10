# Sable Watch for BlackBerry 10

[![CI](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/ci.yml)
[![CodeQL](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/codeql.yml)
[![Quality gate](https://sonarcloud.io/api/project_badges/measure?project=sableos-project_sable-watch-bbos10&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=sableos-project_sable-watch-bbos10)
[![Release](https://img.shields.io/github/v/release/sableos-project/sable-watch-bbos10?sort=semver)](https://github.com/sableos-project/sable-watch-bbos10/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Platform: BlackBerry 10](https://img.shields.io/badge/platform-BlackBerry%2010.3-1f1f1f)](docs/toolchain-ubuntu.md)
[![UI: Cascades / Qt 4.8](https://img.shields.io/badge/UI-Cascades%20%7C%20Qt%204.8-41cd52)](app/)
[![Engine: C%2B%2B17](https://img.shields.io/badge/engine-C%2B%2B17-00599c)](engine/)
[![Watch: Wear OS](https://img.shields.io/badge/watch-Wear%20OS%203%2B-4285f4)](watch/)

Connects a Wear OS watch to a BlackBerry 10 phone, directly and without a
cloud account. The watch stays paired with its Android phone at the same time.

Developed for a rooted BlackBerry Leap and a Galaxy Watch 7.

> [!WARNING]
> **Wi-Fi is not encrypted.** Use it only on a network you trust; see
> [SECURITY.md](SECURITY.md). Bluetooth LE is not yet confirmed on real
> hardware. Bluetooth and Wi-Fi work between a Leap and a Galaxy Watch 7. See
> [what still needs proving](docs/roadmap.md).

<p align="center">
  <img src="docs/screenshots/today.png" width="170" alt="Today: steps, distance, calories, floors, battery and heart rate">
  <img src="docs/screenshots/trends-7-days.png" width="170" alt="Trends: steps and heart rate for 7 days">
  <img src="docs/screenshots/watch.png" width="170" alt="Watch: the links to the watch">
  <img src="docs/screenshots/active-frame.png" width="170" alt="Active Frame on the home screen">
</p>

## What it does (1.0.1)

- Connects over Bluetooth, Bluetooth LE or Wi-Fi, whichever is available, and
  reconnects by itself.
- **Today:** steps against your goal, distance, calories, floors, heart rate
  and the watch's battery, in the app and on its Active Frame.
- **Trends:** steps and heart rate for the last 7 or 30 days.
- Follows the region set on the phone for units, numbers, dates and times.
- Sends a test alert from the phone to the watch.
- Accepts media commands on the phone (the watch has no buttons for them yet).

BlackBerry Hub messages, quick replies, calendar on the watch and sleep are
**not** implemented yet; see [docs/roadmap.md](docs/roadmap.md).

New here? Read the [user guide](docs/user-guide.md), which also covers what to
do when the devices do not connect.

## Install

> [!IMPORTANT]
> **Rooted BlackBerry 10 phones only.** BlackBerry's signing servers have been
> shut down, so these packages cannot get the RDK signature that a stock
> (unrooted) phone requires.

Each [release](https://github.com/sableos-project/sable-watch-bbos10/releases)
has three packages and `SHA256SUMS.txt`:

- `SableWatch-<version>.bar`: for the phone, signed (AUTHOR).
- `SableWatch-<version>-devmode.bar`: for the phone, unsigned, if the signed one is refused.
- `SableWatchWear-<version>.apk`: for the watch.

```bash
blackberry-deploy -installApp -device <ip> -password <pw> SableWatch-<version>.bar
adb install SableWatchWear-<version>.apk   # with wireless debugging on
```

An update installs over version 1.0.0 and keeps the readings. Uninstall a 0.2 build or any other test build from both devices first: they
have other signatures. This also removes the readings saved on the phone.
How packages are signed: [docs/RELEASE_SIGNING.md](docs/RELEASE_SIGNING.md).

## Build from source (Ubuntu)

```bash
git clone https://github.com/sableos-project/sable-watch-bbos10
cd sable-watch-bbos10
./scripts/build-engine-bb10.sh
./scripts/build-app-in-docker.sh
(cd watch && ./gradlew assembleDebug)
```

The packages are written to `build/bar/SableWatch.bar` and
`watch/build/outputs/apk/debug/`. Docker setup, checks and deploying are in
[docs/toolchain-ubuntu.md](docs/toolchain-ubuntu.md).

Host build of the engine and its tests:

```bash
sudo apt-get install -y build-essential cmake ninja-build
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure
```

## Repository layout

```
app/                 BlackBerry app (Qt 4.8 + QML, C++03), built with the BB10 NDK
  src/ui/            The app you open
  src/service/       Headless service: the links to the watch, calendar, media
  assets/            QML screens
engine/              Shared library with a C API: protocol, choice of link, health store
  include/           sable_engine.h: the only header the app uses
watch/               Wear OS app (Kotlin, Compose)
test/                Engine tests, and frames both sides are tested against
toolchain/           GCC 9 cross-compiler image for the engine
scripts/             Build, check, signing and release helpers
third_party/         SQLite
docs/                User guide, architecture, protocol, toolchain, roadmap, release signing
```

Design notes: [docs/architecture.md](docs/architecture.md) and
[docs/protocol.md](docs/protocol.md). Security: [SECURITY.md](SECURITY.md).

## Licence

MIT ([LICENSE](LICENSE)). SQLite is in the public domain. The BlackBerry NDK
is not redistributed here.
