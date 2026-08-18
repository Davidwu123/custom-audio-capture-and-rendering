// iOS AVAudioEngine capture backend implementing cadl::IAudioCapture.
// AVAudioEngine inputNode installTapOnBus -> Float32 non-interleaved -> S16LE interleaved
// -> FineAudioBuffer.deliverRecordedData -> OnCaptured (10ms S16LE frames).
#include "cadl/audio_capture.h"
#include "cadl/raw_pcm_debug_writer.h"
#include "core/fine_audio_buffer.h"
#include "util/log.h"

#import <AVFoundation/AVFoundation.h>

namespace cadl {
namespace {

constexpr char kLogTag[] = "CadlIosAudioCapture";

class IosAudioCapture : public IAudioCapture {
public:
  explicit IosAudioCapture(OnCaptured onCaptured, RawPcmDebugDumpManagerPtr dumpManager = nullptr)
      : onCaptured_(std::move(onCaptured)), fineAudioBuffer_(onCaptured_, 48000, 1),
        dumpManager_(std::move(dumpManager)) {}

  ~IosAudioCapture() override { destroy(); }

  bool init() override {
    initialized_.store(true);
    return true;
  }

  void destroy() override {
    stop();
    initialized_.store(false);
  }

  bool start(int sampleRate, int channels) override {
    std::lock_guard<std::mutex> lock(captureMutex_);
    if (capturing_.load())
      return true;
    if (!initialized_.load())
      return false;
    releaseEngine();
    fineAudioBuffer_ = FineAudioBuffer(onCaptured_, sampleRate, channels);
    NSError *err = nil;
    AVAudioSession *session = [AVAudioSession sharedInstance];
    [session setCategory:AVAudioSessionCategoryPlayAndRecord
                    mode:AVAudioSessionModeDefault
                 options:AVAudioSessionCategoryOptionDefaultToSpeaker
                   error:&err];
    [session setActive:YES error:&err];
    engine_ = [[AVAudioEngine alloc] init];
    AVAudioInputNode *input = engine_.inputNode;
    AVAudioFormat *format = [[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
                                                             sampleRate:(double)sampleRate
                                                               channels:(AVAudioChannelCount)channels
                                                            interleaved:NO];
    // NOTE: despite the name, weakSelf is a raw pointer capture. Safety
    // relies on destroy() calling stop() (which removes the tap / source
    // node) before the object is deleted.
    // TODO: use a weak/strong reference scheme or drain callbacks after removal.
    __block auto weakSelf = this;
    [input installTapOnBus:0
                bufferSize:0
                    format:format
                     block:^(AVAudioPCMBuffer *buffer, AVAudioTime *when) {
                       (void)when;
                       IosAudioCapture *self = weakSelf;
                       if (!self || !self->capturing_.load())
                         return;
                       int frames = (int)buffer.frameLength;
                       int ch = (int)buffer.format.channelCount;
                       int totalSamples = frames * ch;
                       std::vector<int16_t> s16(totalSamples);
                       for (int c = 0; c < ch; c++) {
                         const float *src = buffer.floatChannelData[c];
                         for (int i = 0; i < frames; i++) {
                           float f = src[i];
                           if (f > 1.0f)
                             f = 1.0f;
                           else if (f < -1.0f)
                             f = -1.0f;
                           s16[i * ch + c] = (int16_t)(f * 32767.0f);
                         }
                       }
                       std::lock_guard<std::mutex> blk(self->bufferMutex_);
                       self->fineAudioBuffer_.deliverRecordedData(s16.data(), totalSamples * (int)sizeof(int16_t));
                     }];
    if (![engine_ startAndReturnError:&err]) {
      CADL_LOGE(kLogTag, "AVAudioEngine start failed: %s", [[err localizedDescription] UTF8String]);
      releaseEngine();
      return false;
    }
    capturing_.store(true);
    CADL_LOGI(kLogTag, "capture start sr=%d ch=%d", sampleRate, channels);
    return true;
  }

  void stop() override {
    std::lock_guard<std::mutex> lock(captureMutex_);
    if (!capturing_.load())
      return;
    capturing_.store(false);
    @try {
      [engine_.inputNode removeTapOnBus:0];
    } @catch (NSException *e) {
    }
    [engine_ stop];
    releaseEngine();
    {
      std::lock_guard<std::mutex> blk(bufferMutex_);
      fineAudioBuffer_.reset();
    }
    CADL_LOGI(kLogTag, "capture stop");
  }

  bool isCapturing() const override { return capturing_.load(); }

private:
  void releaseEngine() {
    if (engine_) {
      [engine_ stop];
      engine_ = nil;
    }
  }
  OnCaptured onCaptured_;
  FineAudioBuffer fineAudioBuffer_;
  RawPcmDebugDumpManagerPtr dumpManager_;
  std::string captureDumpStem_;
  std::atomic<bool> capturing_{false};
  std::atomic<bool> initialized_{false};
  std::mutex captureMutex_;
  std::mutex bufferMutex_;
  AVAudioEngine *engine_ = nil;
};

} // namespace

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured, RawPcmDebugDumpManagerPtr dumpManager) {
  return new IosAudioCapture(std::move(onCaptured), std::move(dumpManager));
}
IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured) {
  return createAudioCapture(std::move(onCaptured), nullptr);
}

} // namespace cadl
