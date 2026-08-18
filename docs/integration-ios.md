# iOS integration

Backend: AVAudioEngine (capture tap + source node). iOS 15+.

## Steps

1. Add cadl sources to your build (CMake `add_subdirectory`, or build
   `libcadl.a` with `samples/ios/scripts/build-lib.sh`).
2. Link frameworks: `AVFoundation`, `AudioToolbox`; C++ runtime (`libc++`).
3. Compile your bridge file as Objective-C++ (`.mm`).
4. Add `NSMicrophoneUsageDescription` to Info.plist and request the
   microphone permission before `start()`.

## Known behavior and limitations

- **AVAudioSession**: `start()` sets category `PlayAndRecord` with
  `DefaultToSpeaker` and activates the session. If your app manages the
  session itself, apply your configuration *after* calling `start()`;
  parameterizing this is on the roadmap.
- Audio interruptions (incoming call, Siri) and route changes are not
  handled in v0.1; the engine stops producing/consuming frames until
  restarted. See ROADMAP.
- The capture tap block captures the backend object by raw pointer;
  `destroy()` always stops and removes the tap first. Always call
  `stop()`/`destroy()` on the same object before deleting it.
- Simulator microphone input is unreliable; verify capture on a device.
  Playback (tone) works on the simulator.
