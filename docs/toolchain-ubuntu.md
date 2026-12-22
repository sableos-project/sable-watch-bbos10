# Toolchain setup on Ubuntu

There are three builds, because the parts need different compilers:

| Part | What | Compiler | Where |
| --- | --- | --- | --- |
| `app/` | Cascades UI and headless service (Qt 4.8, C++03) | NDK GCC 4.6.3 via `qcc` | `novelprofessor/bbndk` Docker image |
| `engine/` | Protocol, scheduler, health store (C++17) | Host GCC for tests; GCC 9.3 cross for the phone | Host, `vaachak/bb10-gcc9` Docker image |
| `watch/` | Wear OS app (Kotlin) | Gradle, JDK 17 or later, Android SDK 35 | Host |

The app includes only the engine's C header (`engine/include/sable_engine.h`),
because the two compilers' C++ libraries do not mix.

## 1. Host packages

```bash
sudo apt-get install -y build-essential cmake ninja-build git docker.io openjdk-17-jdk
sudo usermod -aG docker $USER   # then log out and back in
```

## 2. Checks that CI runs

```bash
pip install clang-format==21.1.8 && sudo apt-get install -y cppcheck shellcheck
scripts/check-format.sh         # --fix applies the formatting
scripts/check-static.sh
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure
(cd watch && ./gradlew testDebugUnitTest lintDebug)
```

CI also runs the engine tests with ASan/UBSan, lints scripts, the Dockerfile
and workflows, and runs CodeQL and SonarCloud. It cannot build the phone app, so build that
yourself before you merge a change to `app/`.

## 3. Engine for the phone

Build the cross-compiler once (30 to 60 minutes; it is the same image as
vaachak-bbos10, so skip this if you have it):

```bash
docker build --platform linux/amd64 -t vaachak/bb10-gcc9 toolchain/
```

Then, after every change to `engine/`:

```bash
scripts/build-engine-bb10.sh
```

## 4. Phone app

```bash
docker pull --platform linux/amd64 novelprofessor/bbndk   # about 10 GB, once
scripts/build-app-in-docker.sh
scripts/find-unresolved.sh      # symbols the phone would fail to load
```

The package is `build/bar/SableWatch.bar` (unsigned, `-devMode`). To sign it,
see [RELEASE_SIGNING.md](RELEASE_SIGNING.md).

> [!NOTE]
> `build-app-in-docker.sh` always writes `SableWatch.bar`; `sign-bar.sh`
> writes `SableWatch-signed.bar`. After a rebuild, sign again, or you install
> the previous code.

Turn on Settings > Security and Privacy > Development Mode on the phone, then:

```bash
blackberry-deploy -installApp -device 169.254.0.1 -password <password> build/bar/SableWatch.bar
```

## 5. Watch app

Set `ANDROID_HOME`, or `sdk.dir` in `watch/local.properties`.

```bash
cd watch
./gradlew assembleDebug
adb connect <watch ip>:<port>   # Developer options > Wireless debugging
adb install -r build/outputs/apk/debug/SableWatchWear-debug.apk
adb logcat -s SableBridge SableClassic SableBle SableWifi SableHealth
```
