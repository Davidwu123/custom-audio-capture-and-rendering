#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "cadl/audio_capture.h"
#include "cadl/audio_playback.h"
#include "cadl/raw_pcm_debug_writer.h"

namespace cadl {
namespace sample {

// Drives the sample-app demo scenarios on top of the cadl device layer:
//   1. loopback: capture -> playback,
//   2. RMS level metering of captured audio,
//   3. raw PCM dump to disk,
//   4. a locally generated 440 Hz tone for playback-only verification.
//
// Loopback and tone are mutually exclusive (one scenario at a time).
class SampleEngine {
 public:
  struct Callbacks {
    // Called on the platform capture thread with the RMS level in [0, 1].
    std::function<void(float)> onLevel;
    // Called with human-readable status/error messages.
    std::function<void(const std::string &)> onStatus;
  };

  explicit SampleEngine(Callbacks callbacks);
  ~SampleEngine();

  SampleEngine(const SampleEngine &) = delete;
  SampleEngine &operator=(const SampleEngine &) = delete;

  // Start capture -> playback loopback. dumpDir is where PCM dumps are
  // written when dumping is enabled.
  bool startLoopback(int sampleRate, int channels, const std::string &dumpDir);
  void stopLoopback();
  bool isLoopbackActive() const;

  // Start the locally generated 440 Hz tone (playback only, no microphone).
  bool startTone(int sampleRate, int channels);
  void stopTone();
  bool isToneActive() const;

  // Toggle raw PCM dump of captured audio (only effective during loopback).
  void setDumpEnabled(bool enabled);

  // Latest captured RMS level in [0, 1] (UI polling).
  float currentLevel() const;

 private:
  void onCapturedFrame(const void *data, int length);
  void toneThreadMain();

  Callbacks callbacks_;
  std::mutex lifecycleMutex_;

  std::unique_ptr<IAudioCapture> capture_;
  std::unique_ptr<IAudioPlayback> playback_;
  RawPcmDebugDumpManagerPtr dumpManager_;
  std::string dumpDir_;

  std::atomic<bool> loopback_{false};
  std::atomic<bool> dumpEnabled_{false};
  std::atomic<float> level_{0.0f};

  std::atomic<bool> tone_{false};
  std::thread toneThread_;
  int toneSampleRate_ = 48000;
  int toneChannels_ = 1;
  double tonePhase_ = 0.0;
};

}  // namespace sample
}  // namespace cadl
