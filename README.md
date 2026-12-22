# Sable Watch for BlackBerry 10

[![CI](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/ci.yml)
[![CodeQL](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/sableos-project/sable-watch-bbos10/actions/workflows/codeql.yml)
[![Quality gate](https://sonarcloud.io/api/project_badges/measure?project=sableos-project_sable-watch-bbos10&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=sableos-project_sable-watch-bbos10)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Platform: BlackBerry 10](https://img.shields.io/badge/platform-BlackBerry%2010.3-1f1f1f)](docs/toolchain-ubuntu.md)
[![UI: Cascades / Qt 4.8](https://img.shields.io/badge/UI-Cascades%20%7C%20Qt%204.8-41cd52)](app/)
[![Engine: C%2B%2B17](https://img.shields.io/badge/engine-C%2B%2B17-00599c)](engine/)
[![Watch: Wear OS](https://img.shields.io/badge/watch-Wear%20OS%203%2B-4285f4)](watch/)

Connects a Wear OS watch to a BlackBerry 10 phone, directly and without a
cloud account. The watch stays paired with its Android phone at the same time.

Developed for a rooted BlackBerry Leap and a Galaxy Watch 7.

> [!WARNING]
> **Early development.** Bluetooth and Wi-Fi work between a Leap and a
> Galaxy Watch 7. Bluetooth LE is not yet confirmed on real hardware. See [what still needs proving](docs/roadmap.md).

## What it does (0.2.1)

- Connects over Bluetooth, Bluetooth LE or Wi-Fi, whichever is available, and
  reconnects by itself.
- Shows the watch's steps, heart rate and battery on the phone, in the app
  and on its Active Frame.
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

Use the newest build of each. The two are numbered separately:

- Phone: `blackberry-deploy -installApp -device <ip> -password <pw> SableWatch.bar`
- Watch: `adb install SableWatchWear-debug.apk` (with wireless debugging on)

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
