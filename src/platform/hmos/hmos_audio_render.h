#pragma once

#include <ohaudio/native_audiorenderer.h>
#include <ohaudio/native_audiostreambuilder.h>

#include <atomic>
#include <mutex>
#include <vector>

#include "cadl/audio_playback.h"

namespace cadl {

class HmosAudioRender : public IAudioPlayback {
 public:
  HmosAudioRender();
  ~HmosAudioRender();

  bool init() override;
  void destroy() override;
  bool start(int sampleRate, int channels) override;
  void stop() override;
  bool isPlaying() const override;
  void write(const void *data, int length) override;

 private:
  bool createRenderer(int sampleRate, int channels);
  void releaseRenderer();

  // Static callback trampolines (OHAudio API)
  static int32_t onWriteDataCallback(OH_AudioRenderer *renderer, void *userData, void *buffer, int32_t length);
  static int32_t onInterruptCallback(OH_AudioRenderer *renderer, void *userData, OH_AudioInterrupt_ForceType type,
                                     OH_AudioInterrupt_Hint hint);
  static int32_t onErrorCallback(OH_AudioRenderer *renderer, void *userData, OH_AudioStream_Result error);

  // Instance callback handlers
  int32_t handleWriteData(void *buffer, int32_t length);
  int32_t handleInterrupt(OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint);
  int32_t handleError(OH_AudioStream_Result error);

  std::mutex renderMutex_;
  std::mutex ringMutex_;
  OH_AudioRenderer *renderer_ = nullptr;
  OH_AudioStreamBuilder *builder_ = nullptr;
  std::atomic<bool> playing_{false};
  std::atomic<bool> initialized_{false};

  // Ring buffer for producer-consumer between write() and OnWriteData callback
  std::vector<uint8_t> ringBuffer_;
  size_t ringReadPos_ = 0;
  size_t ringWritePos_ = 0;
  size_t ringDataSize_ = 0;
  // 100 ms at 48 kHz stereo, 16-bit PCM: 48000 * 2 ch * 2 bytes / 10.
  static constexpr size_t kRingBufferCapacityBytes = 19200;
};

}  // namespace cadl
