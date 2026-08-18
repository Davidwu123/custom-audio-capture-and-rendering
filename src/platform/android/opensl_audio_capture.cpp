#include "platform/android/opensl_audio_capture.h"

#include <chrono>

#include "util/log.h"

using Clock = std::chrono::steady_clock;

namespace {
constexpr char kLogTag[] = "CadlOpenSLCapture";
}  // namespace

namespace cadl {

namespace {
thread_local OpenSLAudioCapture *gActiveOpenSLCapture = nullptr;
}  // namespace

OpenSLAudioCapture::OpenSLAudioCapture(OnCaptured onCaptured) : onCaptured_(std::move(onCaptured)) {}

OpenSLAudioCapture::~OpenSLAudioCapture() { destroy(); }

bool OpenSLAudioCapture::init() {
  std::lock_guard<std::mutex> lock(captureMutex_);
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

void OpenSLAudioCapture::destroy() {
  std::lock_guard<std::mutex> lock(captureMutex_);
  stopLocked();
  if (engineObject_) {
    (*engineObject_)->Destroy(engineObject_);
    engineObject_ = nullptr;
    engineEngine_ = nullptr;
    CADL_LOGI(kLogTag, "OpenSL engine destroyed");
  }
}

bool OpenSLAudioCapture::start(int sampleRate, int channels) {
  std::lock_guard<std::mutex> lock(captureMutex_);
  if (capturing_.load()) return true;
  if (!engineObject_) return false;
  if (recorderObject_) {
    CADL_LOGW(kLogTag, "start rejected: previous recorder stop is still pending");
    return false;
  }

  frameSize_ = static_cast<SLuint32>(sampleRate / 100 * channels * sizeof(int16_t));
  for (int i = 0; i < kBufferCount; ++i) {
    buffers_[i].resize(frameSize_);
  }

  // Audio source: MIC
  SLDataLocator_IODevice locDev = {SL_DATALOCATOR_IODEVICE, SL_IODEVICE_AUDIOINPUT, SL_DEFAULTDEVICEID_AUDIOINPUT,
                                   nullptr};
  SLDataSource audioSrc = {&locDev, nullptr};

  // Audio sink: buffer queue + PCM
  SLDataLocator_AndroidSimpleBufferQueue locBq = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
                                                  static_cast<SLuint32>(kBufferCount)};
  SLDataFormat_PCM formatPcm;
  formatPcm.formatType = SL_DATAFORMAT_PCM;
  formatPcm.numChannels = static_cast<SLuint32>(channels);
  formatPcm.samplesPerSec = sampleRate == 8000    ? SL_SAMPLINGRATE_8
                            : sampleRate == 16000 ? SL_SAMPLINGRATE_16
                            : sampleRate == 22050 ? SL_SAMPLINGRATE_22_05
                            : sampleRate == 44100 ? SL_SAMPLINGRATE_44_1
                            : sampleRate == 48000 ? SL_SAMPLINGRATE_48
                                                  : SL_SAMPLINGRATE_16;
  formatPcm.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
  formatPcm.containerSize = SL_PCMSAMPLEFORMAT_FIXED_16;
  formatPcm.channelMask = channels == 1 ? SL_SPEAKER_FRONT_CENTER : SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT;
  formatPcm.endianness = SL_BYTEORDER_LITTLEENDIAN;
  SLDataSink audioSink = {&locBq, &formatPcm};

  // CreateAudioRecorder: request only ANDROIDSIMPLEBUFFERQUEUE +
  // ANDROIDCONFIGURATION. SL_IID_RECORD is implicit (obtained after Realize).
  SLInterfaceID ids[2] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_ANDROIDCONFIGURATION};
  SLboolean required[2] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_TRUE};

  SLresult result =
      (*engineEngine_)->CreateAudioRecorder(engineEngine_, &recorderObject_, &audioSrc, &audioSink, 2, ids, required);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "CreateAudioRecorder failed: %u", result);
    return false;
  }

  // Configure recording preset and performance mode before Realize.
  SLAndroidConfigurationItf recorderConfig;
  result = (*recorderObject_)->GetInterface(recorderObject_, SL_IID_ANDROIDCONFIGURATION, &recorderConfig);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "GetInterface SL_IID_ANDROIDCONFIGURATION failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // GENERIC preset (MIC source, no AEC/AGC/NS preprocessing)
  SLint32 preset = SL_ANDROID_RECORDING_PRESET_GENERIC;
  result =
      (*recorderConfig)->SetConfiguration(recorderConfig, SL_ANDROID_KEY_RECORDING_PRESET, &preset, sizeof(SLint32));
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "SetConfiguration RECORDING_PRESET failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Power saving performance mode (less latency-sensitive)
  SLuint32 performanceMode = SL_ANDROID_PERFORMANCE_POWER_SAVING;
  result = (*recorderConfig)
               ->SetConfiguration(recorderConfig, SL_ANDROID_KEY_PERFORMANCE_MODE, &performanceMode, sizeof(SLuint32));
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "SetConfiguration PERFORMANCE_MODE failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Realize the recorder object after configuration.
  result = (*recorderObject_)->Realize(recorderObject_, SL_BOOLEAN_FALSE);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "Recorder Realize failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Get the implicit SL_IID_RECORD interface (not requested in
  // CreateAudioRecorder).
  result = (*recorderObject_)->GetInterface(recorderObject_, SL_IID_RECORD, &recorderRecord_);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "GetInterface SL_IID_RECORD failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Get the buffer queue interface (explicitly requested).
  result = (*recorderObject_)->GetInterface(recorderObject_, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &recorderBufferQueue_);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "GetInterface SL_IID_ANDROIDSIMPLEBUFFERQUEUE failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Register callback for the buffer queue.
  result = (*recorderBufferQueue_)->RegisterCallback(recorderBufferQueue_, bufferQueueCallback, this);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "RegisterCallback failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    return false;
  }

  // Enqueue buffers before starting recording.
  currentBufferIndex_ = 0;
  for (int i = 0; i < kBufferCount; ++i) {
    result = (*recorderBufferQueue_)->Enqueue(recorderBufferQueue_, buffers_[i].data(), frameSize_);
    if (result != SL_RESULT_SUCCESS) {
      CADL_LOGE(kLogTag, "Enqueue buffer %d failed: %u", i, result);
    }
  }

  // Start recording.
  result = (*recorderRecord_)->SetRecordState(recorderRecord_, SL_RECORDSTATE_RECORDING);
  if (result != SL_RESULT_SUCCESS) {
    CADL_LOGE(kLogTag, "SetRecordState RECORDING failed: %u", result);
    (*recorderObject_)->Destroy(recorderObject_);
    recorderObject_ = nullptr;
    recorderRecord_ = nullptr;
    recorderBufferQueue_ = nullptr;
    return false;
  }

  capturing_.store(true);
  CADL_LOGI(kLogTag, "OpenSL capture started: %dHz, %dch, frameSize=%u", sampleRate, channels, frameSize_);
  return true;
}

void OpenSLAudioCapture::stop() {
  std::lock_guard<std::mutex> lock(captureMutex_);
  stopLocked();
}

void OpenSLAudioCapture::stopLocked() {
  if (!recorderObject_) return;

  capturing_.store(false);

  if (gActiveOpenSLCapture == this) {
    std::lock_guard<std::mutex> callbackLock(callbackStateMutex_);
    stopDeferred_ = true;
    return;
  }

  (*recorderRecord_)->SetRecordState(recorderRecord_, SL_RECORDSTATE_STOPPED);
  (*recorderBufferQueue_)->RegisterCallback(recorderBufferQueue_, nullptr, nullptr);

  {
    std::unique_lock<std::mutex> callbackLock(callbackStateMutex_);
    callbacksDrained_.wait(callbackLock, [this]() { return activeCallbacks_ == 0; });
  }

  (*recorderBufferQueue_)->Clear(recorderBufferQueue_);
  (*recorderObject_)->Destroy(recorderObject_);

  recorderObject_ = nullptr;
  recorderRecord_ = nullptr;
  recorderBufferQueue_ = nullptr;

  CADL_LOGI(kLogTag, "OpenSL capture stopped");
}

bool OpenSLAudioCapture::isCapturing() const { return capturing_.load(); }

void OpenSLAudioCapture::bufferQueueCallback(SLAndroidSimpleBufferQueueItf bq, void *context) {
  auto *self = static_cast<OpenSLAudioCapture *>(context);
  self->onBufferQueueCallback(bq);
}

void OpenSLAudioCapture::onBufferQueueCallback(SLAndroidSimpleBufferQueueItf bq) {
  {
    std::lock_guard<std::mutex> lock(callbackStateMutex_);
    if (!capturing_.load()) return;
    ++activeCallbacks_;
  }
  OpenSLAudioCapture *previousActiveCapture = gActiveOpenSLCapture;
  gActiveOpenSLCapture = this;

  auto &buf = buffers_[currentBufferIndex_];
  if (onCaptured_) {
    auto t0 = Clock::now();
    try {
      onCaptured_(buf.data(), static_cast<int>(frameSize_));
    } catch (...) {
      CADL_LOGE(kLogTag, "onCaptured_ threw; dropping current frame");
    }
    auto t1 = Clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    // Per-frame callback cost, kept at debug level to avoid log flooding.
    CADL_LOGD(kLogTag, "onCaptured_ cost: %lldus, frameSize=%u", us, frameSize_);
  }

  if (capturing_.load()) {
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
  gActiveOpenSLCapture = previousActiveCapture;
  callbacksDrained_.notify_all();
  if (finishDeferredStop) {
    stop();
  }
}

}  // namespace cadl

namespace cadl {

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured, RawPcmDebugDumpManagerPtr /*dumpManager*/) {
  return new OpenSLAudioCapture(std::move(onCaptured));
}

IAudioCapture *createAudioCapture(IAudioCapture::OnCaptured onCaptured) {
  return createAudioCapture(std::move(onCaptured), nullptr);
}

}  // namespace cadl
