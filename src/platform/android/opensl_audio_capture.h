#pragma once

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <vector>

#include "cadl/audio_capture.h"

namespace cadl {

class OpenSLAudioCapture : public IAudioCapture {
 public:
  explicit OpenSLAudioCapture(OnCaptured onCaptured);
  ~OpenSLAudioCapture() override;

  bool init() override;
  void destroy() override;
  bool start(int sampleRate, int channels) override;
  void stop() override;
  bool isCapturing() const override;

 private:
  static void bufferQueueCallback(SLAndroidSimpleBufferQueueItf bq, void *context);
  void onBufferQueueCallback(SLAndroidSimpleBufferQueueItf bq);
  void stopLocked();

  OnCaptured onCaptured_;

  SLObjectItf engineObject_ = nullptr;
  SLEngineItf engineEngine_ = nullptr;
  SLObjectItf recorderObject_ = nullptr;
  SLRecordItf recorderRecord_ = nullptr;
  SLAndroidSimpleBufferQueueItf recorderBufferQueue_ = nullptr;

  static constexpr int kBufferCount = 3;
  std::vector<uint8_t> buffers_[kBufferCount];
  int currentBufferIndex_ = 0;
  SLuint32 frameSize_ = 0;
  std::atomic<bool> capturing_{false};
  std::mutex captureMutex_;
  std::mutex callbackStateMutex_;
  std::condition_variable callbacksDrained_;
  int activeCallbacks_ = 0;
  bool stopDeferred_ = false;
};

}  // namespace cadl
