# Android integration

Backend: OpenSL ES (capture + playback). minSdk 24.

## Steps

1. In your module `build.gradle`, enable native build:

   ```gradle
   externalNativeBuild {
       cmake { path file('src/main/cpp/CMakeLists.txt') }
   }
   ```

2. In your CMakeLists:

   ```cmake
   set(CADL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
   add_subdirectory(<path-to-cadl> ${CMAKE_BINARY_DIR}/cadl)
   target_link_libraries(your_lib PRIVATE cadl::cadl log)
   ```

   `cadl::cadl` carries the `OpenSLES` and `log` link dependencies.
3. Declare and request `RECORD_AUDIO` (runtime permission on API 23+)
   before `start()`.

## Known behavior and limitations

- Capture uses `SL_ANDROID_RECORDING_PRESET_GENERIC` (no OS-level AEC/NS
  preprocessing) and `SL_ANDROID_PERFORMANCE_POWER_SAVING`.
- Playback uses millihertz sample rates (`sampleRate * 1000`), so any
  integer rate is accepted.
- Capture maps a fixed set of rates (8/16/22.05/44.1/48 kHz) to OpenSL
  sampling-rate constants and falls back to 16 kHz otherwise; playback
  accepts arbitrary rates.
- OpenSL ES is deprecated in favor of AAudio but remains the most
  compatible choice across devices; an AAudio backend is on the roadmap.
- Capture and playback each hold their own OpenSL engine object (sharing a
  single engine is on the roadmap).
- Verify on real devices: emulators do not faithfully exercise OpenSL ES.
