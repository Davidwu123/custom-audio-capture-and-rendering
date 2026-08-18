// Host stub: IAudioCapture factory returns a stub that always fails to start.
// Real OpenSL ES implementation lives in
// proj.android/app/src/main/cpp/capture/.

#include "cadl/audio_capture.h"

namespace cadl {

class StubAudioCapture : public IAudioCapture {
 public:
  explicit StubAudioCapture(OnCaptured onCaptured) : onCaptured_(std::move(onCaptured)) {}

  bool init() override { return true; }
  void destroy() override {}
  bool start(int, int) override { return false; }
  void stop() override {}
  bool isCapturing() const override { return false; }

 private:
  OnCaptured onCaptured_;
};

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured, RawPcmDebugDumpManagerPtr /*dumpManager*/) {
  return new StubAudioCapture(std::move(onCaptured));
}

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured) {
  return createAudioCapture(std::move(onCaptured), nullptr);
}

}  // namespace cadl
