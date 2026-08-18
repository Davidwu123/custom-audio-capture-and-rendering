# Architecture

cadl is a thin C++ device layer: one interface pair, one backend per platform,
selected at compile time.

```
        +----------------------------------------------+
        |                your app / bridge             |
        +----------------------+-----------------------+
                               |
                     #include <cadl/...>
                               |
        +----------------------v-----------------------+
        |   IAudioCapture        IAudioPlayback        |   include/cadl/
        |   createAudioCapture   createAudioPlayback   |   (public API)
        +----------------------+-----------------------+
                               |  compile-time backend selection
        +----------+-----------+-----------+-----------+
        | IOS      | OPENSL    | OHAUDIO   | STUB      |
        | AVAudio- | OpenSL ES | OHAudio   | host unit |   src/platform/,
        | Engine   | capture + | capture + | tests     |   src/core/
        | (.mm)    | render    | render    |           |
        +----------+-----------+-----------+-----------+
```

## Public API

- `cadl::IAudioCapture` — microphone capture. Deliver frames through the
  `OnCaptured` callback; optionally attach a `RawPcmDebugDumpManager` to the
  factory for PCM dumps.
- `cadl::IAudioPlayback` — speaker playback. Push frames with `write()`.
- Both are produced by free functions (`createAudioCapture` /
  `createAudioPlayback`) whose implementation is chosen at **compile time**.

## Data contract

- Sample format: 16-bit little-endian PCM (S16LE), interleaved.
- Capture callbacks deliver **10 ms frames** (`FineAudioBuffer` splits or
  accumulates whatever chunk size the platform delivers). This is a delivery
  granularity contract, not a latency optimization.
- Playback accepts arbitrary lengths; backends buffer internally.

## Backends

| Backend | Platform | Capture | Playback |
|---|---|---|---|
| IOS | iOS | AVAudioEngine input tap (Float32 -> S16LE) | AVAudioSourceNode + ring buffer |
| OPENSL | Android | OpenSL ES recorder, GENERIC preset | OpenSL ES player + ring buffer |
| OHAUDIO | HarmonyOS | OH_AudioCapturer (MIC source) | OH_AudioRenderer (MUSIC usage) |
| STUB | host | always fails `start()` | always fails `start()` |

Selection: `CADL_AUDIO_BACKEND=AUTO|STUB|IOS|OPENSL|OHAUDIO` (default AUTO =
by target platform). The build asserts exactly one capture and one playback
implementation is linked; stubs and real backends are mutually exclusive, so
duplicate factory symbols cannot happen.

## Data flow

Capture: platform audio thread -> backend converts to S16LE ->
`FineAudioBuffer` frames it to 10 ms -> `OnCaptured(data, length)`.
The data pointer is valid only for the duration of the callback.

Playback: `write(data, length)` -> ring buffer (oldest dropped on overflow)
-> platform render callback pulls 10 ms frames, zero-filled on underrun.
Playback never blocks the writer.

## Threading model

- Callbacks run on platform audio threads; keep `OnCaptured` work bounded.
- `stop()`/`destroy()` drain in-flight callbacks before destroying native
  objects (OpenSL backends: active-callback counter + condition variable +
  deferred-stop flag when stop is requested from the callback thread itself).

## What cadl deliberately does not do

- No RTC transport, no audio processing (3A/APM), no codecs.
- No permission management — the host app requests microphone permission.
- No device enumeration/routing.
- On iOS the library configures `AVAudioSession` (PlayAndRecord,
  DefaultToSpeaker) inside `start()`; parameterizing this is on the roadmap.
