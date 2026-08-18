# Samples

Minimal runnable apps demonstrating cadl on each platform. All three show
the same four scenarios:

| Scenario | What it proves |
|---|---|
| Loopback | capture -> playback end to end |
| RMS level meter | captured data is real and correctly scaled |
| PCM dump | raw S16LE written to disk (`ffplay -f s16le -ar 48000 -ac 1`) |
| 440 Hz tone | playback chain without microphone |

Shared demo logic lives once in `common/sample_engine.{h,cpp}`; each
platform app wraps it with a thin bridge:

| Platform | Bridge | Build |
|---|---|---|
| android/ | JNI (`cadl_sample_jni.cpp`) | `./gradlew assembleDebug` |
| ios/ | ObjC++ (`CadlSampleBridge.mm`) | Xcode project + `scripts/build-lib.sh` |
| hmos/ | NAPI (`cadl_sample_napi.cpp`) | `./hvigorw assembleHap` |

Use wired headphones for loopback to avoid acoustic feedback.
