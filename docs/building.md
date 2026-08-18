# Building

## CMake options

| Option | Default | Meaning |
|---|---|---|
| `CADL_AUDIO_BACKEND` | `AUTO` | `AUTO`, `STUB`, `IOS`, `OPENSL` or `OHAUDIO`. AUTO resolves by target platform (Android->OPENSL, iOS->IOS, HarmonyOS->OHAUDIO, host->STUB). |
| `CADL_BUILD_TESTS` | `ON` | Build the GoogleTest unit test binary `cadl_ut`. |
| `CADL_FETCH_GTEST` | `ON` | Fetch pinned GoogleTest v1.14.0; `OFF` uses `find_package(GTest)`. |
| `CADL_ENABLE_ASAN` | `OFF` | AddressSanitizer instrumentation. |
| `CADL_ENABLE_COVERAGE` | `OFF` | gcov instrumentation. |

## Host

```bash
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host -j
ctest --test-dir build/host --output-on-failure
```

## iOS

```bash
./samples/ios/scripts/build-lib.sh iphoneos           # device arm64
./samples/ios/scripts/build-lib.sh iphonesimulator arm64
```

Both write `samples/ios/build/libcadl.a`. The Xcode sample project calls this
script automatically with the active platform.

## Android

The sample uses Gradle `externalNativeBuild` (NDK 28.2, CMake 3.22.1):

```bash
cd samples/android
./gradlew assembleDebug
```

## HarmonyOS

hvigor drives CMake via `externalNativeOptions` in
`entry/build-profile.json5`:

```bash
cd samples/hmos
./hvigorw assembleHap --mode module -p buildMode=debug
```

## Sanitizers and coverage

```bash
./scripts/run_host_tests.sh --asan
./scripts/run_host_tests.sh --coverage    # .gcda/.gcno under build/host-coverage
```
