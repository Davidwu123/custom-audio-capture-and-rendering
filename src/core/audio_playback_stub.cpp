// Host stub: IAudioPlayback factory returns a stub that always fails to start.
// Real OHAudioRenderer implementation lives in
// proj.hmos/entry/src/main/cpp/platform/audio/.

#include "cadl/audio_playback.h"

namespace cadl {

class StubAudioPlayback : public IAudioPlayback {
 public:
  bool init() override { return true; }
  void destroy() override {}
  bool start(int, int) override { return false; }
  void stop() override {}
  bool isPlaying() const override { return false; }
  void write(const void *, int) override {}
};

IAudioPlayback *createAudioPlayback() { return new StubAudioPlayback(); }

}  // namespace cadl