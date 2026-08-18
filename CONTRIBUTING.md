# Contributing

## Scope

cadl is deliberately small: a cross-platform audio capture/playback device
layer, its tests, docs and samples. Changes that add RTC transport, audio
processing, codecs or binary SDK dependencies will be rejected — see
[design-decisions.md](docs/design-decisions.md).

## Development loop

1. Make your change.
2. `./scripts/run_host_tests.sh` — must pass (add tests for new behavior).
3. If you touched platform backends, build the affected sample(s):
   - Android: `cd samples/android && ./gradlew assembleDebug`
   - iOS: `xcodebuild build -project samples/ios/CadlSample.xcodeproj -scheme CadlSample -destination 'generic/platform=iOS Simulator' CODE_SIGNING_ALLOWED=NO`
   - HarmonyOS: `cd samples/hmos && ./hvigorw assembleHap --mode module -p buildMode=debug`
4. `./scripts/check_format.sh` — clang-format must be clean.

## Conventions

- Namespace `cadl`; logging via `CADL_LOGD/I/W/E` with a per-file tag.
- Keep the S16LE / 10 ms contract intact.
- Public headers live only in `include/cadl/`; never expose internal
  headers there.
- Never call external callbacks while holding internal locks.
- `stop()`/`destroy()` must drain platform callbacks before teardown.

## Commits

Conventional-style prefixes: `feat:` / `fix:` / `refactor:` / `docs:` /
`chore:`. Describe what changed and why.

## Device changes

Backend changes require real-device verification — record the session in
[docs/device-verification.md](docs/device-verification.md). CI compiling is
not device verification.
