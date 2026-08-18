# FAQ

**Loopback produces a loud squeal (feedback).**
Use wired headphones, or lower the playback path to the earpiece. Speaker +
microphone on the same device forms a feedback loop by design.

**No microphone input on the iOS simulator.**
Expected — simulator microphone capture is unreliable. Use a device for
capture; the tone scenario works on the simulator.

**Android: capture fails with `start()` returning false.**
Check that `RECORD_AUDIO` was granted at runtime, and test on a real device.
Also check logcat tag `CadlOpenSLCapture`.

**Android: no sound from playback.**
Check the device media volume (playback uses the media stream), and verify
the tone scenario first — it exercises playback without the microphone.
logcat tag: `CadlOpenSLRender`.

**HarmonyOS: permission request never appears.**
`ohos.permission.MICROPHONE` is `user_grant`; it must be requested at
runtime with `abilityAccessCtrl`, declaring it in `module.json5` alone is
not enough.

**HarmonyOS: logs missing.**
cadl's HiLog branch requires `OHOS_PLATFORM` to be defined (the sample
CMake does this). Without it, logging silently falls back to stderr.

**The host unit tests say `start()` failed — is that a bug?**
No. On host builds the stub backend is linked and `start()` always returns
false by design. See [architecture.md](architecture.md).

**Can I use a frame size other than 10 ms?**
Capture callbacks are fixed at 10 ms in v0.1; reassemble frames downstream
if needed. Configurable cadence is on the roadmap.
