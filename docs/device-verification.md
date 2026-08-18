# Device verification

CI only compiles; audio behavior must be verified on real devices. Record
every verification session below using the template.

## Checklist

Common (all platforms):

- [ ] Microphone permission flow works (grant / deny paths)
- [ ] Tone playback audible (playback chain, no capture involved)
- [ ] Loopback audible with wired headphones
- [ ] RMS level meter reacts to voice
- [ ] PCM dump produces a playable file
  (`ffplay -f s16le -ar 48000 -ac 1 <file>.pcm`)
- [ ] 20 start/stop cycles without crash or leak
- [ ] Stop during active playback does not deadlock

Android-specific:

- [ ] Real device only (emulator not acceptable)
- [ ] `llvm-nm` on the built .so shows `cadl::OpenSLAudioRender` and no
      `cadl::Stub*` symbols

HMOS-specific:

- [ ] Dynamic `user_grant` permission request
- [ ] Simulated incoming call: interrupt logged, restart works

## Session template

```
date:
platform (iOS / Android / HMOS):
device model:
OS version:
build commit / artifact hash:
commands:
results (per checklist item):
issues:
```

## Log

(empty — first real-device session to be recorded here)
