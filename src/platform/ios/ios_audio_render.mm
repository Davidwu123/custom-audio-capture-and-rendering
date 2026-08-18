// iOS AVAudioEngine playback backend implementing cadl::IAudioPlayback.
// AVAudioSourceNode render block <- ring buffer (S16LE -> Float32 non-interleaved into AudioBufferList).
// write() pushes into the ring (oldest dropped when full); the render block pulls (silence on underrun).
#include "cadl/audio_playback.h"
#include "util/log.h"

#import <AVFoundation/AVFoundation.h>
#import <CoreAudioTypes/CoreAudioTypes.h>

#include <cstring>

namespace cadl {
namespace {

constexpr char kLogTag[] = "CadlIosAudioRender";
static constexpr size_t kRingBufferCapacityBytes = 19200; // 100ms @48k stereo S16LE

class IosAudioRender : public IAudioPlayback {
public:
  IosAudioRender() : ringBuffer_(kRingBufferCapacityBytes, 0) {}
  ~IosAudioRender() override { destroy(); }

  bool init() override {
    std::lock_guard<std::mutex> lock(renderMutex_);
    ringBuffer_.assign(kRingBufferCapacityBytes, 0);
    ringReadPos_ = ringWritePos_ = ringDataSize_ = 0;
    initialized_.store(true);
    return true;
  }
  void destroy() override {
    stop();
    initialized_.store(false);
  }

  bool start(int sampleRate, int channels) override {
    std::lock_guard<std::mutex> lock(renderMutex_);
    if (playing_.load())
      return true;
    if (!initialized_.load())
      return false;
    releaseEngine();
    {
      std::lock_guard<std::mutex> rl(ringMutex_);
      ringReadPos_ = ringWritePos_ = ringDataSize_ = 0;
    }
    const int ch = channels;
    AVAudioFormat *format = [[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
                                                             sampleRate:(double)sampleRate
                                                               channels:(AVAudioChannelCount)ch
                                                            interleaved:NO];
    // NOTE: despite the name, weakSelf is a raw pointer capture. Safety
    // relies on destroy() calling stop() (which removes the tap / source
    // node) before the object is deleted.
    // TODO: use a weak/strong reference scheme or drain callbacks after removal.
    __block auto weakSelf = this;
    AVAudioSourceNodeRenderBlock renderBlock = ^OSStatus(BOOL *silent, const AudioTimeStamp *timestamp,
                                                         AVAudioFrameCount frameCount, AudioBufferList *outputData) {
      (void)timestamp;
      (void)silent;
      IosAudioRender *self = weakSelf;
      int ch2 = (int)outputData->mNumberBuffers;
      if (ch2 < 1)
        ch2 = 1;
      int neededBytes = (int)frameCount * ch2 * (int)sizeof(int16_t);
      int16_t *tmp = (int16_t *)alloca(neededBytes > 0 ? neededBytes : 1);
      int got = 0;
      if (self && self->playing_.load()) {
        std::lock_guard<std::mutex> rl(self->ringMutex_);
        got = self->pullRing((uint8_t *)tmp, neededBytes);
      }
      int gotFrames = (ch2 > 0) ? got / (ch2 * (int)sizeof(int16_t)) : 0;
      for (int c = 0; c < ch2; c++) {
        float *dst = (float *)outputData->mBuffers[c].mData;
        for (UInt32 i = 0; i < frameCount; i++) {
          dst[i] = (i < (UInt32)gotFrames) ? ((float)tmp[i * ch2 + c] / 32768.0f) : 0.0f;
        }
      }
      return noErr;
    };
    sourceNode_ = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:renderBlock];
    engine_ = [[AVAudioEngine alloc] init];
    [engine_ attachNode:sourceNode_];
    [engine_ connect:sourceNode_ to:engine_.mainMixerNode format:format];
    NSError *err = nil;
    if (![engine_ startAndReturnError:&err]) {
      CADL_LOGE(kLogTag, "render engine start failed: %s", [[err localizedDescription] UTF8String]);
      releaseEngine();
      return false;
    }
    playing_.store(true);
    CADL_LOGI(kLogTag, "render start sr=%d ch=%d", sampleRate, channels);
    return true;
  }

  void stop() override {
    std::lock_guard<std::mutex> lock(renderMutex_);
    if (!playing_.load())
      return;
    playing_.store(false);
    [engine_ stop];
    releaseEngine();
    CADL_LOGI(kLogTag, "render stop");
  }
  bool isPlaying() const override { return playing_.load(); }

  void write(const void *data, int length) override {
    if (!data || length <= 0)
      return;
    std::lock_guard<std::mutex> lock(ringMutex_);
    const uint8_t *src = (const uint8_t *)data;
    for (int i = 0; i < length; i++) {
      if (ringDataSize_ >= kRingBufferCapacityBytes) {
        ringReadPos_ = (ringReadPos_ + 1) % kRingBufferCapacityBytes;
        ringDataSize_--;
      }
      ringBuffer_[ringWritePos_] = src[i];
      ringWritePos_ = (ringWritePos_ + 1) % kRingBufferCapacityBytes;
      ringDataSize_++;
    }
  }

private:
  void releaseEngine() {
    if (engine_) {
      [engine_ stop];
      engine_ = nil;
      sourceNode_ = nil;
    }
  }
  int pullRing(uint8_t *dst, int length) {
    int toCopy = (int)std::min((size_t)length, ringDataSize_);
    for (int i = 0; i < toCopy; i++) {
      dst[i] = ringBuffer_[ringReadPos_];
      ringReadPos_ = (ringReadPos_ + 1) % kRingBufferCapacityBytes;
    }
    ringDataSize_ -= toCopy;
    return toCopy;
  }
  std::vector<uint8_t> ringBuffer_;
  size_t ringReadPos_ = 0, ringWritePos_ = 0, ringDataSize_ = 0;
  std::atomic<bool> playing_{false}, initialized_{false};
  std::mutex renderMutex_, ringMutex_;
  AVAudioEngine *engine_ = nil;
  AVAudioSourceNode *sourceNode_ = nil;
};

} // namespace

IAudioPlayback *createAudioPlayback() { return new IosAudioRender(); }

} // namespace cadl
