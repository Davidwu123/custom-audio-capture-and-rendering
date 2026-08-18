#pragma once

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <vector>

#include "cadl/audio_playback.h"

namespace cadl {

// OpenSL ES playback backend (symmetric counterpart of OpenSLAudioCapture).
//
// Data flow: write() pushes S16LE PCM into a ring buffer (oldest data is
// dropped on overflow); the OpenSL buffer-queue callback pulls one 10ms frame
// at a time and fills with silence when the ring runs dry, so the player
// never stalls between writes.
class OpenSLAudioRender : public IAudioPlayback {
 public:
  OpenSLAudioRender() = default;
  ~OpenSLAudioRender() override;

  bool init() override;
  void destroy() override;
  bool start(int sampleRate, int channels) override;
  void stop() override;
  bool isPlaying() const override;
  void write(const void *data, int length) override;

 private:
  static void bufferQueueCallback(SLAndroidSimpleBufferQueueItf bq, void *context);
  void onBufferQueueCallback(SLAndroidSimpleBufferQueueItf bq);
  void stopLocked();

  // Pull up to frameSize_ bytes from the ring buffer into dest,
  // zero-filling any remainder. Called with ringMutex_ held.
  void pullRingLocked(uint8_t *dest, size_t bytes);

  SLObjectItf engineObject_ = nullptr;
  SLEngineItf engineEngine_ = nullptr;
  SLObjectItf outputMixObject_ = nullptr;
  SLObjectItf playerObject_ = nullptr;
  SLPlayItf playerPlay_ = nullptr;
  SLAndroidSimpleBufferQueueItf playerBufferQueue_ = nullptr;

  std::atomic<bool> playing_{false};
  std::mutex renderMutex_;

  // Callback drain state (mirrors OpenSLAudioCapture).
  std::mutex callbackStateMutex_;
  std::condition_variable callbacksDrained_;
  int activeCallbacks_ = 0;
  bool stopDeferred_ = false;

  static constexpr int kBufferCount = 3;
  std::vector<uint8_t> buffers_[kBufferCount];
  int currentBufferIndex_ = 0;
  SLuint32 frameSize_ = 0;

  // Ring buffer between write() and the buffer-queue callback.
  // 100ms at 48kHz stereo S16LE: 48000 * 2ch * 2bytes / 10.
  static constexpr size_t kRingBufferCapacityBytes = 19200;
  std::mutex ringMutex_;
  std::vector<uint8_t> ringBuffer_;
  size_t ringReadPos_ = 0;
  size_t ringWritePos_ = 0;
  size_t ringDataSize_ = 0;
};

}  // namespace cadl
