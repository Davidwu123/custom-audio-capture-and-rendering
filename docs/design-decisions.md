# Design decisions

## Namespace `cadl` instead of the source project's internal namespace

The code was extracted from an internal QA tool where the namespace carried
the internal product name (including "3a", referring to AEC/AGC/ANS audio
processing). This repository intentionally contains **no** audio processing,
so the internal name would mislead users. `cadl` (Cross-platform Audio
Device Layer) is neutral and matches the repository purpose.

## CMake only, no second build system

The source repository maintained a parallel GN build for host tests. GN is
not a tool external users have, and with RTC/APM dependencies removed there
was no technical reason left to keep it. One build system = one source of
truth.

## OpenSL ES instead of AAudio for Android playback

OpenSL ES matches the existing capture implementation and works on all
supported API levels (AAudio requires API 26+). Symmetry with capture keeps
one threading/lifecycle model to maintain. AAudio is on the roadmap.

## Host builds use stubs

Unit tests must run on any host (including CI without audio hardware), so
the host backend's `start()` always fails gracefully. The tests verify the
factory contract and lifecycle, not device behavior — device behavior is
verified on real hardware per [device-verification.md](device-verification.md).

## 10 ms frame delivery

Capture callbacks deliver 10 ms frames via `FineAudioBuffer`. The source
project needed this granularity for its downstream processing; here it is
kept as the delivery contract because it gives consumers a predictable,
jitter-free frame cadence. Configurable frame sizes are on the roadmap.

## `RawPcmDebugDumpManager` stays in the public API

Dumping raw PCM is the single most useful field-debugging tool for audio
device issues. It is dependency-free and cheap, so it ships as part of the
API rather than being left as a downstream exercise.

## No RTC SDK, no APM, no codecs

The repository is deliberately the *device layer only*. Mixing transport or
processing in would force SDK dependencies, licensing constraints and
platform binary blobs into the tree; the value proposition is a clean,
auditable ~2k-line audio I/O layer.
