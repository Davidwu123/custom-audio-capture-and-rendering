#pragma once

#include <functional>

namespace cadl {

class IAudioPlayback {
 public:
  virtual ~IAudioPlayback() = default;
  virtual bool init() = 0;
  virtual void destroy() = 0;
  virtual bool start(int sampleRate, int channels) = 0;
  virtual void stop() = 0;
  virtual bool isPlaying() const = 0;
  virtual void write(const void *data, int length) = 0;
};

// Factory: returns platform-specific implementation.
// Stub on host (for UT), OHAudioRenderer on HMOS.
IAudioPlayback *createAudioPlayback();

}  // namespace cadl