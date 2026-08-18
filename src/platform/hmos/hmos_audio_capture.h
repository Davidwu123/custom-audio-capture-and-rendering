#pragma once

#include <ohaudio/native_audiocapturer.h>
#include <ohaudio/native_audiostream_base.h>
#include <ohaudio/native_audiostreambuilder.h>

#include <atomic>
#include <mutex>

#include "cadl/audio_capture.h"
#include "cadl/raw_pcm_debug_writer.h"
#include "core/fine_audio_buffer.h"

namespace cadl {

class HmosAudioCapture : public IAudioCapture {
 public:
  explicit HmosAudioCapture(OnCaptured onCaptured, RawPcmDebugDumpManagerPtr dumpManager = nullptr);
  ~HmosAudioCapture() override;

  bool init() override;
  void destroy() override;
  bool start(int sampleRate, int channels) override;
  void stop() override;
  bool isCapturing() const override;

 private:
  // Create and configure a new OHAudio capturer with the given params.
  // Returns true on success; on failure, cleans up any partial resources.
  bool createCapturer(int sampleRate, int channels);

  // Release capturer and builder resources (called from stop/destroy).
  void releaseCapturer();

  // OHAudio callbacks - static trampoline to instance methods
  static int32_t onReadDataCallback(OH_AudioCapturer *capturer, void *userData, void *buffer, int32_t length);
  static int32_t onInterruptCallback(OH_AudioCapturer *capturer, void *userData, OH_AudioInterrupt_ForceType type,
                                     OH_AudioInterrupt_Hint hint);
  static int32_t onErrorCallback(OH_AudioCapturer *capturer, void *userData, OH_AudioStream_Result error);

  // Instance-level callback handlers
  int32_t handleReadData(void *buffer, int32_t length);
  int32_t handleInterrupt(OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint);
  int32_t handleError(OH_AudioStream_Result error);
  void configureDebugCaptureDump(int sampleRate, int channels);

  OnCaptured onCaptured_;
  OH_AudioStreamBuilder *builder_ = nullptr;
  OH_AudioCapturer *capturer_ = nullptr;
  FineAudioBuffer fineAudioBuffer_;
  RawPcmDebugDumpManagerPtr dumpManager_;
  std::string captureDumpStem_;
  std::atomic<bool> capturing_{false};
  std::atomic<bool> initialized_{false};
  std::mutex captureMutex_;
  std::mutex bufferMutex_;
};

}  // namespace cadl
