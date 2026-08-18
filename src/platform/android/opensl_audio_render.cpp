#include "platform/android/opensl_audio_render.h"

#include <algorithm>
#include <cstring>

#include "util/log.h"

namespace {
constexpr char kLogTag[] = "CadlOpenSLRender";
}  // namespace

namespace cadl {

namespace {
thread_local OpenSLAudioRender *gActiveOpenSLRender = nullptr;
}  // namespace

OpenSLAudioRender::~OpenSLAudioRender() { destroy(); }

bool OpenSLAudioRender::init() {
  std::lock_guard<std::mutex> lock(renderMutex_);
  if (engineObject_) return true;

  SLresult result = slCreateEngine(&engineObject_, 0, nullptr, 0, nullptr, nullptr);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "slCreateEngine failed: %u", result);
    return false;
  }
  result = (*engineObject_)->Realize(engineObject_, SL_BOOLEAN_FALSE);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "Engine Realize failed: %u", result);
    (*engineObject_)->Destroy(engineObject_);
    engineObject_ = nullptr;
    return false;
  }
  result = (*engineObject_)->GetInterface(engineObject_, SL_IID_ENGINE, &engineEngine_);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "Engine GetInterface failed: %u", result);
    (*engineObject_)->Destroy(engineObject_);
    engineObject_ = nullptr;
    return false;
  }

  CADL_LOGI(kLogTag, "OpenSL engine created");
  return true;
}

void OpenSLAudioRender::destroy() {
  std::lock_guard<std::mutex> lock(renderMutex_);
  stopLocked();
  if (engineObject_) {
    (*engineObject_)->Destroy(engineObject_);
    engineObject_ = nullptr;
    engineEngine_ = nullptr;
    CADL_LOGI(kLogTag, "OpenSL engine destroyed");
  }
}

bool OpenSLAudioRender::start(int sampleRate, int channels) {
  std::lock_guard<std::mutex> lock(renderMutex_);
  if (playing_.load()) return true;
  if (!engineObject_) return false;
  if (playerObject_) {
    CADL_LOGW(kLogTag, "start rejected: previous player stop is still pending");
    return false;
  }
  if (sampleRate <= 0 || (channels != 1 && channels != 2)) {
    CADL_LOGE(kLogTag, "start rejected: invalid format %dHz %dch", sampleRate, channels);
    return false;
  }

  frameSize_ = static_cast<SLuint32>(sampleRate / 100 * channels * sizeof(int16_t));
  for (int i = 0; i < kBufferCount; ++i) {
    buffers_[i].assign(frameSize_, 0);
  }
  {
    std::lock_guard<std::mutex> ringLock(ringMutex_);
    ringBuffer_.assign(kRingBufferCapacityBytes, 0);
    ringReadPos_ = ringWritePos_ = ringDataSize_ = 0;
  }

  // Output mix (no effects).
  SLresult result = (*engineEngine_)->CreateOutputMix(engineEngine_, &outputMixObject_, 0, nullptr, nullptr);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "CreateOutputMix failed: %u", result);
    return false;
  }
  result = (*outputMixObject_)->Realize(outputMixObject_, SL_BOOLEAN_FALSE);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "OutputMix Realize failed: %u", result);
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  // Audio source: buffer queue + PCM.
  // NOTE: samplesPerSec is expressed in millihertz (sample rate * 1000).
  SLDataLocator_AndroidSimpleBufferQueue locBq = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
                                                  static_cast<SLuint32>(kBufferCount)};
  SLDataFormat_PCM formatPcm;
  formatPcm.formatType = SL_DATAFORMAT_PCM;
  formatPcm.numChannels = static_cast<SLuint32>(channels);
  formatPcm.samplesPerSec = static_cast<SLuint32>(sampleRate) * 1000;
  formatPcm.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
  formatPcm.containerSize = SL_PCMSAMPLEFORMAT_FIXED_16;
  formatPcm.channelMask = channels == 1 ? SL_SPEAKER_FRONT_CENTER : SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT;
  formatPcm.endianness = SL_BYTEORDER_LITTLEENDIAN;
  SLDataSource audioSrc = {&locBq, &formatPcm};

  // Audio sink: output mix.
  SLDataLocator_OutputMix locOut = {SL_DATALOCATOR_OUTPUTMIX, outputMixObject_};
  SLDataSink audioSink = {&locOut, nullptr};

  // CreateAudioPlayer: request the buffer queue interface; SL_IID_PLAY is
  // implicit (obtained after Realize).
  SLInterfaceID ids[1] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
  SLboolean required[1] = {SL_BOOLEAN_TRUE};

  result = (*engineEngine_)->CreateAudioPlayer(engineEngine_, &playerObject_, &audioSrc, &audioSink, 1, ids, required);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "CreateAudioPlayer failed: %u", result);
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  result = (*playerObject_)->Realize(playerObject_, SL_BOOLEAN_FALSE);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "Player Realize failed: %u", result);
    (*playerObject_)->Destroy(playerObject_);
    playerObject_ = nullptr;
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  result = (*playerObject_)->GetInterface(playerObject_, SL_IID_PLAY, &playerPlay_);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "GetInterface SL_IID_PLAY failed: %u", result);
    (*playerObject_)->Destroy(playerObject_);
    playerObject_ = nullptr;
    playerPlay_ = nullptr;
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  result = (*playerObject_)->GetInterface(playerObject_, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &playerBufferQueue_);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "GetInterface SL_IID_ANDROIDSIMPLEBUFFERQUEUE failed: %u", result);
    (*playerObject_)->Destroy(playerObject_);
    playerObject_ = nullptr;
    playerPlay_ = nullptr;
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  result = (*playerBufferQueue_)->RegisterCallback(playerBufferQueue_, bufferQueueCallback, this);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "RegisterCallback failed: %u", result);
    (*playerObject_)->Destroy(playerObject_);
    playerObject_ = nullptr;
    playerPlay_ = nullptr;
    playerBufferQueue_ = nullptr;
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  // Prime the queue with silent buffers before starting playback.
  currentBufferIndex_ = 0;
  for (int i = 0; i < kBufferCount; ++i) {
    result = (*playerBufferQueue_)->Enqueue(playerBufferQueue_, buffers_[i].data(), frameSize_);
    if (result != SL_RESULT_SUCCESS) {
      CADL_LOGE(kLogTag, "Enqueue buffer %d failed: %u", i, result);
    }
  }

  result = (*playerPlay_)->SetPlayState(playerPlay_, SL_PLAYSTATE_PLAYING);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "SetPlayState PLAYING failed: %u", result);
    (*playerObject_)->Destroy(playerObject_);
    playerObject_ = nullptr;
    playerPlay_ = nullptr;
    playerBufferQueue_ = nullptr;
    (*outputMixObject_)->Destroy(outputMixObject_);
    outputMixObject_ = nullptr;
    return false;
  }

  playing_.store(true);
  CADL_LOGI(kLogTag, "OpenSL render started: %dHz, %dch, frameSize=%u", sampleRate, channels, frameSize_);
  return true;
}

void OpenSLAudioRender::stop() {
  std::lock_guard<std::mutex> lock(renderMutex_);
  stopLocked();
}

void OpenSLAudioRender::stopLocked() {
  if (!playerObject_) return;

  playing_.store(false);

  if (gActiveOpenSLRender == this) {
    std::lock_guard<std::mutex> callbackLock(callbackStateMutex_);
    stopDeferred_ = true;
    return;
  }

  (*playerPlay_)->SetPlayState(playerPlay_, SL_PLAYSTATE_STOPPED);
  (*playerBufferQueue_)->RegisterCallback(playerBufferQueue_, nullptr, nullptr);

  {
    std::unique_lock<std::mutex> callbackLock(callbackStateMutex_);
    callbacksDrained_.wait(callbackLock, [this]() { return activeCallbacks_ == 0; });
  }

  (*playerBufferQueue_)->Clear(playerBufferQueue_);
  (*playerObject_)->Destroy(playerObject_);
  (*outputMixObject_)->Destroy(outputMixObject_);

  playerObject_ = nullptr;
  playerPlay_ = nullptr;
  playerBufferQueue_ = nullptr;
  outputMixObject_ = nullptr;

  CADL_LOGI(kLogTag, "OpenSL render stopped");
}

bool OpenSLAudioRender::isPlaying() const { return playing_.load(); }

void OpenSLAudioRender::write(const void *data, int length) {
  if (!data || length <= 0 || !playing_.load()) return;

  std::lock_guard<std::mutex> ringLock(ringMutex_);
  if (ringBuffer_.empty()) return;

  const auto *src = static_cast<const uint8_t *>(data);
  size_t remaining = static_cast<size_t>(length);

  // Drop oldest data when the ring cannot hold the incoming bytes.
  if (ringDataSize_ + remaining > kRingBufferCapacityBytes) {
    const size_t overflow = ringDataSize_ + remaining - kRingBufferCapacityBytes;
    ringReadPos_ = (ringReadPos_ + overflow) % kRingBufferCapacityBytes;
    ringDataSize_ -= overflow;
  }

  while (remaining > 0) {
    const size_t chunk = std::min(remaining, kRingBufferCapacityBytes - ringWritePos_);
    std::memcpy(ringBuffer_.data() + ringWritePos_, src, chunk);
    ringWritePos_ = (ringWritePos_ + chunk) % kRingBufferCapacityBytes;
    ringDataSize_ += chunk;
    src += chunk;
    remaining -= chunk;
  }
}

void OpenSLAudioRender::pullRingLocked(uint8_t *dest, size_t bytes) {
  const size_t available = std::min(bytes, ringDataSize_);
  size_t copied = 0;
  while (copied < available) {
    const size_t chunk = std::min(available - copied, kRingBufferCapacityBytes - ringReadPos_);
    std::memcpy(dest + copied, ringBuffer_.data() + ringReadPos_, chunk);
    ringReadPos_ = (ringReadPos_ + chunk) % kRingBufferCapacityBytes;
    copied += chunk;
  }
  ringDataSize_ -= available;
  if (available < bytes) {
    std::memset(dest + available, 0, bytes - available);
  }
}

void OpenSLAudioRender::bufferQueueCallback(SLAndroidSimpleBufferQueueItf bq, void *context) {
  auto *self = static_cast<OpenSLAudioRender *>(context);
  self->onBufferQueueCallback(bq);
}

void OpenSLAudioRender::onBufferQueueCallback(SLAndroidSimpleBufferQueueItf bq) {
  {
    std::lock_guard<std::mutex> lock(callbackStateMutex_);
    if (!playing_.load()) return;
    ++activeCallbacks_;
  }
  OpenSLAudioRender *previousActiveRender = gActiveOpenSLRender;
  gActiveOpenSLRender = this;

  auto &buf = buffers_[currentBufferIndex_];
  {
    std::lock_guard<std::mutex> ringLock(ringMutex_);
    pullRingLocked(buf.data(), buf.size());
  }

  if (playing_.load()) {
    (*bq)->Enqueue(bq, buf.data(), frameSize_);
    currentBufferIndex_ = (currentBufferIndex_ + 1) % kBufferCount;
  }

  bool finishDeferredStop = false;
  {
    std::lock_guard<std::mutex> lock(callbackStateMutex_);
    --activeCallbacks_;
    finishDeferredStop = activeCallbacks_ == 0 && stopDeferred_;
    if (finishDeferredStop) {
      stopDeferred_ = false;
    }
  }
  gActiveOpenSLRender = previousActiveRender;
  callbacksDrained_.notify_all();
  if (finishDeferredStop) {
    stop();
  }
}

}  // namespace cadl

namespace cadl {

IAudioPlayback *createAudioPlayback() { return new OpenSLAudioRender(); }

}  // namespace cadl
