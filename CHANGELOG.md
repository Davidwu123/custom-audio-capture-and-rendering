# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- `cadl::IAudioCapture` / `cadl::IAudioPlayback` C++ device interfaces with
  compile-time backend selection (extraction from an internal RTC QA tool).
- Platform backends: AVAudioEngine (iOS), OpenSL ES capture + playback (Android),
  OHAudio (HarmonyOS); host stub backend for unit tests.
- 10 ms S16LE frame delivery via `FineAudioBuffer`.
- Raw PCM debug dump support (`cadl::RawPcmDebugDumpManager`).
- Minimal runnable sample apps for iOS, Android and HarmonyOS.
