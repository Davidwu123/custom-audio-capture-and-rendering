# custom-audio-capture-and-rendering

[中文文档](README.zh-CN.md)

Cross-platform Audio Device Layer (**cadl**): a small C++ library that gives your app
direct control over microphone capture and speaker playback on **iOS**, **Android** and
**HarmonyOS**, with one identical API on all three platforms.

It is the device layer you need when building *custom audio capture and rendering* on top
of an RTC SDK: capture PCM yourself, feed it wherever you want; receive PCM from
anywhere, render it yourself.

## Features

- One C++ interface pair: `cadl::IAudioCapture` / `cadl::IAudioPlayback`,
  selected per platform at compile time.
- Backends: AVAudioEngine (iOS), OpenSL ES (Android), OHAudio (HarmonyOS),
  host stub for unit tests.
- 16-bit little-endian PCM, delivered/consumed in 10 ms frames.
- Raw PCM debug dump for field troubleshooting.
- No third-party runtime dependencies; no RTC SDK, no audio processing included.

## Repository layout

```
include/cadl/     Public headers (the whole API surface)
src/              Library implementation (core / util / platform backends)
tests/            GoogleTest unit tests
samples/          Minimal runnable sample apps (ios / android / hmos)
docs/             Architecture, integration and verification docs
```

## Quick start

```bash
git clone <repo-url> && cd custom-audio-capture-and-rendering
./scripts/run_host_tests.sh     # build + run unit tests on the host
```

Platform integration guides: [docs/integration-ios.md](docs/integration-ios.md),
[docs/integration-android.md](docs/integration-android.md),
[docs/integration-hmos.md](docs/integration-hmos.md).

## Documentation

- [Architecture](docs/architecture.md)
- [Getting started](docs/getting-started.md)
- [Building](docs/building.md)
- [API reference](docs/api-reference.md)
- [Design decisions](docs/design-decisions.md)
- [FAQ](docs/faq.md)

## License

[Apache License 2.0](LICENSE)
