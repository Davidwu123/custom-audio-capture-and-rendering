#pragma once

#include <functional>
#include <memory>

#include "cadl/raw_pcm_debug_writer.h"

namespace cadl {

class IAudioCapture {
 public:
  using OnCaptured = std::function<void(const void *data, int length)>;

  virtual ~IAudioCapture() = default;
  virtual bool init() = 0;
  virtual void destroy() = 0;
  virtual bool start(int sampleRate, int channels) = 0;
  virtual void stop() = 0;
  virtual bool isCapturing() const = 0;
};

// Factory: returns platform-specific implementation.
// Stub on host (for UT), OpenSL ES on Android.
IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured,
                                  RawPcmDebugDumpManagerPtr dumpManager = nullptr);
IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured);

}  // namespace cadl
