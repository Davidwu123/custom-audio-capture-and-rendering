# Getting started

## Prerequisites

- CMake 3.18+, a C++17 compiler (host unit tests)
- iOS: Xcode 15+
- Android: Android SDK (platform 36, build-tools, NDK 28.2), JDK 17
- HarmonyOS: DevEco Studio 5.x

## Host unit tests

```bash
./scripts/run_host_tests.sh            # Debug build + ctest
./scripts/run_host_tests.sh --asan     # with AddressSanitizer
./scripts/run_host_tests.sh --coverage # with gcov instrumentation
```

## Sample apps

All three samples demonstrate the same four scenarios on top of cadl:

1. **Loopback** — capture -> playback (use wired headphones to avoid feedback)
2. **RMS level meter** — proves captured data is real and correctly scaled
3. **PCM dump** — writes captured audio to disk for offline inspection:
   `ffplay -f s16le -ar 48000 -ac 1 <dump>.pcm`
4. **440 Hz tone** — playback-only verification, no microphone needed

### Android

```bash
cd samples/android
./gradlew assembleDebug     # requires local.properties with sdk.dir
```

Install `app/build/outputs/apk/debug/app-debug.apk` on a **real device**
(emulators are not a substitute for OpenSL ES verification).

### iOS

```bash
cd samples/ios
xcodebuild build -project CadlSample.xcodeproj -scheme CadlSample \
    -destination 'generic/platform=iOS Simulator' CODE_SIGNING_ALLOWED=NO
```

Open `CadlSample.xcodeproj` in Xcode to run on a device (set your
development team first). The build phase script compiles `libcadl.a`
automatically via `scripts/build-lib.sh`.

### HarmonyOS

Open `samples/hmos` in DevEco Studio (auto-sign for debug), or:

```bash
cd samples/hmos
./hvigorw assembleHap --mode module -p buildMode=debug
```

Install `entry/build/default/outputs/default/entry-default-unsigned.hap`
on a device with `hdc` (signed build required for real devices).

## Using cadl in your own project

Two integration paths:

1. `add_subdirectory(<path-to-cadl>)` in CMake, then
   `target_link_libraries(your_target PRIVATE cadl::cadl)`.
2. Build a static library with `cmake -S . -B build && cmake --build build`
   and link `libcadl.a` plus platform frameworks manually.

See [integration-ios.md](integration-ios.md),
[integration-android.md](integration-android.md) and
[integration-hmos.md](integration-hmos.md) for platform specifics.
