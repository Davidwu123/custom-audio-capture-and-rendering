# HarmonyOS integration

Backend: OHAudio (`OH_AudioCapturer` / `OH_AudioRenderer`).

## Steps

1. In `entry/build-profile.json5` point `externalNativeOptions.path` to a
   CMakeLists that does:

   ```cmake
   set(CADL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
   add_subdirectory(<path-to-cadl> ${CMAKE_BINARY_DIR}/cadl)
   target_link_libraries(your_lib PRIVATE cadl::cadl)
   ```

   `cadl::cadl` links `libohaudio.so` and `libhilog_ndk.z.so` and defines
   `OHOS_PLATFORM` for its own sources.
2. In `module.json5` declare `ohos.permission.MICROPHONE` and request it at
   runtime (`abilityAccessCtrl` `requestPermissionsFromUser`) before
   `start()` — it is a `user_grant` permission.

## Known behavior and limitations

- Capture uses `AUDIOSTREAM_SOURCE_TYPE_MIC` (no OS-level preprocessing).
- Playback uses `AUDIOSTREAM_USAGE_MUSIC`: the media/music stream avoids
  the OS-level AEC/NS that `VOICE_COMMUNICATION`-style usage triggers on
  some devices, so rendered PCM reaches the speaker unmodified.
- Latency mode is `AUDIOSTREAM_LATENCY_MODE_NORMAL` (power-saving, mirrors
  the Android capture choice).
- Interrupt events (calls, other apps taking the audio focus) are logged
  but not auto-recovered in v0.1; restart the stream after an interrupt if
  needed.
