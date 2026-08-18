#include "platform/hmos/hmos_audio_render.h"

#include <cstring>

#include "util/log.h"

namespace cadl {

namespace {
constexpr char kLogTag[] = "CadlHmosRender";
}  // namespace

HmosAudioRender::HmosAudioRender() = default;

HmosAudioRender::~HmosAudioRender() { destroy(); }

bool HmosAudioRender::init() {
  // Lightweight init - just mark initialized. The actual OHAudio renderer
  // is created on each start() call with the requested sample rate/channels.
  ringBuffer_.resize(kRingBufferCapacityBytes, 0);
  ringReadPos_ = 0;
  ringWritePos_ = 0;
  ringDataSize_ = 0;
  initialized_.store(true);
  CADL_LOGI(kLogTag, "HmosAudioRender initialized (renderer deferred to start)");
  return true;
}

void HmosAudioRender::destroy() {
  std::lock_guard<std::mutex> lock(renderMutex_);
  releaseRenderer();
  ringBuffer_.clear();
  initialized_.store(false);
}

bool HmosAudioRender::start(int sampleRate, int channels) {
  std::lock_guard<std::mutex> lock(renderMutex_);
  if (playing_.load()) {
    CADL_LOGI(kLogTag, "Already playing");
    return true;
  }
  if (!initialized_.load()) {
    CADL_LOGE(kLogTag, "Not initialized");
    return false;
  }

  // Release any previous renderer/builder (from a prior start/stop cycle).
  releaseRenderer();

  // Reset ring buffer.
  ringReadPos_ = 0;
  ringWritePos_ = 0;
  ringDataSize_ = 0;

  // Create new renderer with the requested parameters.
  if (!createRenderer(sampleRate, channels)) {
    return false;
  }

  OH_AudioStream_Result result = OH_AudioRenderer_Start(renderer_);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "OH_AudioRenderer_Start failed: %d", result);
    releaseRenderer();
    return false;
  }

  playing_.store(true);
  CADL_LOGI(kLogTag, "Playback started: %dHz, %dch", sampleRate, channels);
  return true;
}

void HmosAudioRender::stop() {
  std::lock_guard<std::mutex> lock(renderMutex_);
  if (!renderer_) {
    return;
  }

  playing_.store(false);

  // Stop and release the renderer.
  OH_AudioRenderer_Stop(renderer_);
  releaseRenderer();
  CADL_LOGI(kLogTag, "Playback stopped, renderer released");
}

bool HmosAudioRender::isPlaying() const { return playing_.load(); }

void HmosAudioRender::write(const void *data, int length) {
  if (!data || length <= 0) {
    return;
  }

  std::lock_guard<std::mutex> lock(ringMutex_);
  const auto *src = static_cast<const uint8_t *>(data);
  size_t remaining = static_cast<size_t>(length);

  // Push data into ring buffer (producer side).
  while (remaining > 0) {
    size_t available = kRingBufferCapacityBytes - ringDataSize_;
    if (available == 0) {
      // Buffer full - drop oldest data to prevent blocking the audio thread.
      const size_t drop = std::min(remaining, ringDataSize_);
      ringReadPos_ = (ringReadPos_ + drop) % kRingBufferCapacityBytes;
      ringDataSize_ -= drop;
      available = kRingBufferCapacityBytes - ringDataSize_;
    }

    const size_t chunk = std::min(remaining, available);
    // Write may wrap around the ring buffer end.
    const size_t firstPart = std::min(chunk, kRingBufferCapacityBytes - ringWritePos_);
    memcpy(&ringBuffer_[ringWritePos_], src, firstPart);
    if (chunk > firstPart) {
      memcpy(&ringBuffer_[0], src + firstPart, chunk - firstPart);
    }
    ringWritePos_ = (ringWritePos_ + chunk) % kRingBufferCapacityBytes;
    ringDataSize_ += chunk;
    src += chunk;
    remaining -= chunk;
  }
}

// --- Renderer lifecycle helpers ---

bool HmosAudioRender::createRenderer(int sampleRate, int channels) {
  // 1. Create stream builder for renderer type
  OH_AudioStream_Result result = OH_AudioStreamBuilder_Create(&builder_, AUDIOSTREAM_TYPE_RENDERER);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "OH_AudioStreamBuilder_Create failed: %d", result);
    return false;
  }

  // 2. Configure renderer parameters
  result = OH_AudioStreamBuilder_SetSamplingRate(builder_, sampleRate);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetSamplingRate(%d) failed: %d", sampleRate, result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  result = OH_AudioStreamBuilder_SetChannelCount(builder_, channels);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetChannelCount(%d) failed: %d", channels, result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  result = OH_AudioStreamBuilder_SetSampleFormat(builder_, AUDIOSTREAM_SAMPLE_S16LE);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetSampleFormat failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  result = OH_AudioStreamBuilder_SetEncodingType(builder_, AUDIOSTREAM_ENCODING_TYPE_RAW);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetEncodingType failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // Music usage: the media/music stream avoids the OS-level AEC/NS
  // preprocessing that VOICE_COMMUNICATION triggers on some devices, so
  // the rendered PCM reaches the speaker unmodified.
  result = OH_AudioStreamBuilder_SetRendererInfo(builder_, AUDIOSTREAM_USAGE_MUSIC);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetRendererInfo failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // Normal latency mode - aligned with Android PERFORMANCE_POWER_SAVING
  result = OH_AudioStreamBuilder_SetLatencyMode(builder_, AUDIOSTREAM_LATENCY_MODE_NORMAL);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetLatencyMode failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // 3. Register callbacks
  OH_AudioRenderer_Callbacks callbacks;
  callbacks.OH_AudioRenderer_OnWriteData = onWriteDataCallback;
  callbacks.OH_AudioRenderer_OnStreamEvent = nullptr;
  callbacks.OH_AudioRenderer_OnInterruptEvent = onInterruptCallback;
  callbacks.OH_AudioRenderer_OnError = onErrorCallback;

  result = OH_AudioStreamBuilder_SetRendererCallback(builder_, callbacks, this);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetRendererCallback failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // 4. Generate renderer instance
  result = OH_AudioStreamBuilder_GenerateRenderer(builder_, &renderer_);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "GenerateRenderer failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  CADL_LOGI(kLogTag, "OHAudio renderer created: %dHz, %dch", sampleRate, channels);
  return true;
}

void HmosAudioRender::releaseRenderer() {
  if (renderer_) {
    OH_AudioRenderer_Release(renderer_);
    renderer_ = nullptr;
    CADL_LOGI(kLogTag, "OHAudio renderer released");
  }
  if (builder_) {
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    CADL_LOGI(kLogTag, "OHAudio builder destroyed");
  }
}

// --- Static callback trampolines ---

int32_t HmosAudioRender::onWriteDataCallback(OH_AudioRenderer *renderer, void *userData, void *buffer, int32_t length) {
  auto *self = static_cast<HmosAudioRender *>(userData);
  return self->handleWriteData(buffer, length);
}

int32_t HmosAudioRender::onInterruptCallback(OH_AudioRenderer *renderer, void *userData,
                                             OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint) {
  auto *self = static_cast<HmosAudioRender *>(userData);
  return self->handleInterrupt(type, hint);
}

int32_t HmosAudioRender::onErrorCallback(OH_AudioRenderer *renderer, void *userData, OH_AudioStream_Result error) {
  auto *self = static_cast<HmosAudioRender *>(userData);
  return self->handleError(error);
}

// --- Instance callback handlers ---

int32_t HmosAudioRender::handleWriteData(void *buffer, int32_t length) {
  if (!playing_.load()) {
    // Fill with silence when not playing.
    memset(buffer, 0, length);
    return 0;
  }

  std::lock_guard<std::mutex> lock(ringMutex_);
  auto *dst = static_cast<uint8_t *>(buffer);
  size_t remaining = static_cast<size_t>(length);

  // Pull data from ring buffer (consumer side).
  while (remaining > 0 && ringDataSize_ > 0) {
    const size_t chunk = std::min(remaining, ringDataSize_);
    // Read may wrap around the ring buffer end.
    const size_t firstPart = std::min(chunk, kRingBufferCapacityBytes - ringReadPos_);
    memcpy(dst, &ringBuffer_[ringReadPos_], firstPart);
    if (chunk > firstPart) {
      memcpy(dst + firstPart, &ringBuffer_[0], chunk - firstPart);
    }
    ringReadPos_ = (ringReadPos_ + chunk) % kRingBufferCapacityBytes;
    ringDataSize_ -= chunk;
    dst += chunk;
    remaining -= chunk;
  }

  // Fill remaining with silence if ring buffer is empty.
  if (remaining > 0) {
    memset(dst, 0, remaining);
  }

  return 0;
}

int32_t HmosAudioRender::handleInterrupt(OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint) {
  CADL_LOGW(kLogTag, "Audio interrupt: forceType=%d, hint=%d", static_cast<int>(type), static_cast<int>(hint));

  if (type == OH_AudioInterrupt_ForceType::AUDIOSTREAM_INTERRUPT_FORCE &&
      hint == OH_AudioInterrupt_Hint::AUDIOSTREAM_INTERRUPT_HINT_PAUSE) {
    playing_.store(false);
    CADL_LOGI(kLogTag, "Playback paused by audio interrupt");
  } else if (hint == OH_AudioInterrupt_Hint::AUDIOSTREAM_INTERRUPT_HINT_RESUME) {
    playing_.store(true);
    CADL_LOGI(kLogTag, "Playback resumed after audio interrupt");
  }
  return 0;
}

int32_t HmosAudioRender::handleError(OH_AudioStream_Result error) {
  CADL_LOGE(kLogTag, "Audio renderer error: %d", static_cast<int>(error));
  playing_.store(false);
  return 0;
}

// --- Factory function ---

IAudioPlayback *createAudioPlayback() { return new HmosAudioRender(); }

}  // namespace cadl
