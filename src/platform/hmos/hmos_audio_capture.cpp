#include "platform/hmos/hmos_audio_capture.h"

#include <cstdio>

#include "util/log.h"

namespace cadl {

namespace {
constexpr char kLogTag[] = "CadlHmosCapture";
}  // namespace

HmosAudioCapture::HmosAudioCapture(OnCaptured onCaptured, RawPcmDebugDumpManagerPtr dumpManager)
    : onCaptured_(std::move(onCaptured)),
      fineAudioBuffer_(onCaptured_, 48000, 1),
      dumpManager_(std::move(dumpManager)) {}

HmosAudioCapture::~HmosAudioCapture() { destroy(); }

bool HmosAudioCapture::init() {
  // Lightweight init - just mark initialized. The actual OHAudio capturer
  // is created on each start() call with the requested sample rate/channels,
  // aligned with Android OpenSL's pattern of creating a recorder per session.
  initialized_.store(true);
  CADL_LOGI(kLogTag, "HmosAudioCapture initialized (capturer deferred to start)");
  return true;
}

void HmosAudioCapture::destroy() {
  std::lock_guard<std::mutex> lock(captureMutex_);
  captureDumpStem_.clear();
  releaseCapturer();
  initialized_.store(false);
}

bool HmosAudioCapture::start(int sampleRate, int channels) {
  std::lock_guard<std::mutex> lock(captureMutex_);
  if (capturing_.load()) {
    CADL_LOGI(kLogTag, "Already capturing");
    return true;
  }
  if (!initialized_.load()) {
    CADL_LOGE(kLogTag, "Not initialized");
    return false;
  }

  // Release any previous capturer/builder (from a prior start/stop cycle).
  releaseCapturer();

  // Create new capturer with the requested parameters.
  if (!createCapturer(sampleRate, channels)) {
    return false;
  }

  // FineAudioBuffer must match the capturer's actual sample rate/channels.
  fineAudioBuffer_ = FineAudioBuffer(onCaptured_, sampleRate, channels);
  configureDebugCaptureDump(sampleRate, channels);

  OH_AudioStream_Result result = OH_AudioCapturer_Start(capturer_);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "OH_AudioCapturer_Start failed: %d", result);
    captureDumpStem_.clear();
    releaseCapturer();
    return false;
  }

  capturing_.store(true);
  CADL_LOGI(kLogTag, "Capture started: %dHz, %dch", sampleRate, channels);
  return true;
}

void HmosAudioCapture::stop() {
  std::lock_guard<std::mutex> lock(captureMutex_);
  if (!capturer_) {
    return;
  }

  capturing_.store(false);

  // Stop and release the capturer - aligned with Android OpenSL pattern
  // where the recorder is destroyed on stop and recreated on next start().
  OH_AudioCapturer_Stop(capturer_);
  releaseCapturer();
  captureDumpStem_.clear();
  {
    std::lock_guard<std::mutex> bufferLock(bufferMutex_);
    fineAudioBuffer_.reset();
  }
  CADL_LOGI(kLogTag, "Capture stopped, capturer released");
}

bool HmosAudioCapture::isCapturing() const { return capturing_.load(); }

// --- Capturer lifecycle helpers ---

bool HmosAudioCapture::createCapturer(int sampleRate, int channels) {
  // 1. Create stream builder for capturer type
  OH_AudioStream_Result result = OH_AudioStreamBuilder_Create(&builder_, AUDIOSTREAM_TYPE_CAPTURER);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "OH_AudioStreamBuilder_Create failed: %d", result);
    return false;
  }

  // 2. Configure capturer parameters with the requested sample rate/channels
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

  // MIC source - no system AEC/NS preprocessing (aligned with Android
  // OpenSL SL_ANDROID_RECORDING_PRESET_GENERIC)
  result = OH_AudioStreamBuilder_SetCapturerInfo(builder_, AUDIOSTREAM_SOURCE_TYPE_MIC);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetCapturerInfo failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // Keep NORMAL mode for mono capture correctness. On tested HMOS devices,
  // FAST reports 48 kHz/1ch but delivers 48 kHz/2ch/5 ms callback payloads.
  result = OH_AudioStreamBuilder_SetLatencyMode(builder_, AUDIOSTREAM_LATENCY_MODE_NORMAL);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetLatencyMode failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // 3. Register callbacks
  OH_AudioCapturer_Callbacks callbacks;
  callbacks.OH_AudioCapturer_OnReadData = onReadDataCallback;
  callbacks.OH_AudioCapturer_OnStreamEvent = nullptr;
  callbacks.OH_AudioCapturer_OnInterruptEvent = onInterruptCallback;
  callbacks.OH_AudioCapturer_OnError = onErrorCallback;

  result = OH_AudioStreamBuilder_SetCapturerCallback(builder_, callbacks, this);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "SetCapturerCallback failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  // 4. Generate capturer instance
  result = OH_AudioStreamBuilder_GenerateCapturer(builder_, &capturer_);
  if (result != AUDIOSTREAM_SUCCESS) {
    CADL_LOGE(kLogTag, "GenerateCapturer failed: %d", result);
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    return false;
  }

  CADL_LOGI(kLogTag, "OHAudio capturer created: %dHz, %dch", sampleRate, channels);
  return true;
}

void HmosAudioCapture::releaseCapturer() {
  if (capturer_) {
    OH_AudioCapturer_Release(capturer_);
    capturer_ = nullptr;
    CADL_LOGI(kLogTag, "OHAudio capturer released");
  }
  if (builder_) {
    OH_AudioStreamBuilder_Destroy(builder_);
    builder_ = nullptr;
    CADL_LOGI(kLogTag, "OHAudio builder destroyed");
  }
}

// --- Static callback trampolines ---

int32_t HmosAudioCapture::onReadDataCallback(OH_AudioCapturer *capturer, void *userData, void *buffer, int32_t length) {
  auto *self = static_cast<HmosAudioCapture *>(userData);
  return self->handleReadData(buffer, length);
}

int32_t HmosAudioCapture::onInterruptCallback(OH_AudioCapturer *capturer, void *userData,
                                              OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint) {
  auto *self = static_cast<HmosAudioCapture *>(userData);
  return self->handleInterrupt(type, hint);
}

int32_t HmosAudioCapture::onErrorCallback(OH_AudioCapturer *capturer, void *userData, OH_AudioStream_Result error) {
  auto *self = static_cast<HmosAudioCapture *>(userData);
  return self->handleError(error);
}

// --- Instance callback handlers ---

int32_t HmosAudioCapture::handleReadData(void *buffer, int32_t length) {
  if (!capturing_.load()) {
    return 0;
  }

  // Feed data to FineAudioBuffer which splits/accumulates into 10ms frames.
  std::lock_guard<std::mutex> lock(bufferMutex_);
  if (dumpManager_ && !captureDumpStem_.empty()) {
    const bool wrote = dumpManager_->write(captureDumpStem_, buffer, length);
    if (!wrote) {
      CADL_LOGW(kLogTag, "Debug capture write failed stem=%{public}s len=%{public}d", captureDumpStem_.c_str(),
                static_cast<int>(length));
    }
  }
  fineAudioBuffer_.deliverRecordedData(buffer, length);
  return 0;
}

int32_t HmosAudioCapture::handleInterrupt(OH_AudioInterrupt_ForceType type, OH_AudioInterrupt_Hint hint) {
  CADL_LOGW(kLogTag, "Audio interrupt: forceType=%d, hint=%d", static_cast<int>(type), static_cast<int>(hint));

  // If the interrupt is forced and we should pause, stop capturing.
  // When hint resumes, the framework will resume the capturer automatically.
  if (type == OH_AudioInterrupt_ForceType::AUDIOSTREAM_INTERRUPT_FORCE &&
      hint == OH_AudioInterrupt_Hint::AUDIOSTREAM_INTERRUPT_HINT_PAUSE) {
    capturing_.store(false);
    CADL_LOGI(kLogTag, "Capture paused by audio interrupt");
  } else if (hint == OH_AudioInterrupt_Hint::AUDIOSTREAM_INTERRUPT_HINT_RESUME) {
    capturing_.store(true);
    CADL_LOGI(kLogTag, "Capture resumed after audio interrupt");
  }
  return 0;
}

int32_t HmosAudioCapture::handleError(OH_AudioStream_Result error) {
  CADL_LOGE(kLogTag, "Audio capturer error: %d", static_cast<int>(error));
  capturing_.store(false);
  captureDumpStem_.clear();
  return 0;
}

void HmosAudioCapture::configureDebugCaptureDump(int sampleRate, int channels) {
  captureDumpStem_.clear();
  if (!dumpManager_) {
    return;
  }
  captureDumpStem_ = BuildDefaultProcessDumpStem("hmos_capture", sampleRate, channels);
}

// --- Factory function (replaces hmos_audio_capture_stub.cpp) ---

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured, RawPcmDebugDumpManagerPtr dumpManager) {
  return new HmosAudioCapture(std::move(onCaptured), std::move(dumpManager));
}

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured) {
  return createAudioCapture(std::move(onCaptured), nullptr);
}

}  // namespace cadl
