#include "samples/common/sample_engine.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "util/log.h"

namespace cadl {
namespace sample {

namespace {
constexpr char kLogTag[] = "CadlSample";
constexpr double kPi = 3.14159265358979323846;
constexpr double kToneFrequencyHz = 440.0;
constexpr double kToneAmplitude = 0.3;

float ComputeRms(const void *data, int length) {
  const auto *samples = static_cast<const int16_t *>(data);
  const int count = length / static_cast<int>(sizeof(int16_t));
  if (count <= 0) {
    return 0.0f;
  }
  double sum = 0.0;
  for (int i = 0; i < count; ++i) {
    const double value = samples[i] / 32768.0;
    sum += value * value;
  }
  return static_cast<float>(std::sqrt(sum / count));
}
}  // namespace

SampleEngine::SampleEngine(Callbacks callbacks)
    : callbacks_(std::move(callbacks)), dumpManager_(std::make_shared<RawPcmDebugDumpManager>()) {}

SampleEngine::~SampleEngine() {
  stopTone();
  stopLoopback();
}

bool SampleEngine::startLoopback(int sampleRate, int channels, const std::string &dumpDir) {
  std::lock_guard<std::mutex> lock(lifecycleMutex_);
  if (loopback_.load() || tone_.load()) {
    return false;
  }

  dumpDir_ = dumpDir;
  dumpManager_->configure(dumpEnabled_.load(), dumpDir_);

  // Sink first, then source.
  playback_.reset(createAudioPlayback());
  if (!playback_->init() || !playback_->start(sampleRate, channels)) {
    if (callbacks_.onStatus) {
      callbacks_.onStatus("playback start failed");
    }
    playback_.reset();
    return false;
  }

  capture_.reset(
      createAudioCapture([this](const void *data, int length) { onCapturedFrame(data, length); }, dumpManager_));
  if (!capture_->init() || !capture_->start(sampleRate, channels)) {
    if (callbacks_.onStatus) {
      callbacks_.onStatus("capture start failed (check microphone permission)");
    }
    capture_.reset();
    playback_->stop();
    playback_.reset();
    return false;
  }

  loopback_.store(true);
  CADL_LOGI(kLogTag, "loopback started: %dHz %dch", sampleRate, channels);
  if (callbacks_.onStatus) {
    callbacks_.onStatus("loopback running");
  }
  return true;
}

void SampleEngine::stopLoopback() {
  std::lock_guard<std::mutex> lock(lifecycleMutex_);
  if (!loopback_.load()) {
    return;
  }
  loopback_.store(false);

  // Source first, then sink.
  if (capture_) {
    capture_->stop();
    capture_->destroy();
    capture_.reset();
  }
  if (playback_) {
    playback_->stop();
    playback_->destroy();
    playback_.reset();
  }
  level_.store(0.0f);
  CADL_LOGI(kLogTag, "loopback stopped");
  if (callbacks_.onStatus) {
    callbacks_.onStatus("loopback stopped");
  }
}

bool SampleEngine::isLoopbackActive() const { return loopback_.load(); }

bool SampleEngine::startTone(int sampleRate, int channels) {
  std::lock_guard<std::mutex> lock(lifecycleMutex_);
  if (tone_.load() || loopback_.load()) {
    return false;
  }

  playback_.reset(createAudioPlayback());
  if (!playback_->init() || !playback_->start(sampleRate, channels)) {
    if (callbacks_.onStatus) {
      callbacks_.onStatus("playback start failed");
    }
    playback_.reset();
    return false;
  }

  toneSampleRate_ = sampleRate;
  toneChannels_ = channels;
  tonePhase_ = 0.0;
  tone_.store(true);
  toneThread_ = std::thread([this]() { toneThreadMain(); });

  CADL_LOGI(kLogTag, "tone started: %dHz %dch", sampleRate, channels);
  if (callbacks_.onStatus) {
    callbacks_.onStatus("440Hz tone playing");
  }
  return true;
}

void SampleEngine::stopTone() {
  {
    std::lock_guard<std::mutex> lock(lifecycleMutex_);
    if (!tone_.load()) {
      return;
    }
    tone_.store(false);
  }
  if (toneThread_.joinable()) {
    toneThread_.join();
  }
  std::lock_guard<std::mutex> lock(lifecycleMutex_);
  if (playback_) {
    playback_->stop();
    playback_->destroy();
    playback_.reset();
  }
  CADL_LOGI(kLogTag, "tone stopped");
  if (callbacks_.onStatus) {
    callbacks_.onStatus("tone stopped");
  }
}

bool SampleEngine::isToneActive() const { return tone_.load(); }

void SampleEngine::setDumpEnabled(bool enabled) {
  dumpEnabled_.store(enabled);
  dumpManager_->configure(enabled, dumpDir_);
  CADL_LOGI(kLogTag, "pcm dump %s", enabled ? "enabled" : "disabled");
  if (callbacks_.onStatus) {
    callbacks_.onStatus(enabled ? "pcm dump on" : "pcm dump off");
  }
}

float SampleEngine::currentLevel() const { return level_.load(); }

void SampleEngine::onCapturedFrame(const void *data, int length) {
  level_.store(ComputeRms(data, length));
  if (callbacks_.onLevel) {
    callbacks_.onLevel(level_.load());
  }
  if (loopback_.load() && playback_) {
    playback_->write(data, length);
  }
}

void SampleEngine::toneThreadMain() {
  const int framesPer10Ms = toneSampleRate_ / 100;
  std::vector<int16_t> frame(static_cast<size_t>(framesPer10Ms) * toneChannels_);
  const double twoPiF = 2.0 * kPi * kToneFrequencyHz;

  auto next = std::chrono::steady_clock::now();
  while (tone_.load()) {
    for (int i = 0; i < framesPer10Ms; ++i) {
      const double t = (tonePhase_ + i) / toneSampleRate_;
      const auto value = static_cast<int16_t>(kToneAmplitude * 32767.0 * std::sin(twoPiF * t));
      for (int c = 0; c < toneChannels_; ++c) {
        frame[static_cast<size_t>(i) * toneChannels_ + c] = value;
      }
    }
    // 440 is an integer, so wrapping at whole seconds keeps phase continuity.
    tonePhase_ += framesPer10Ms;
    if (tonePhase_ >= toneSampleRate_) {
      tonePhase_ -= toneSampleRate_;
    }

    playback_->write(frame.data(), static_cast<int>(frame.size() * sizeof(int16_t)));

    next += std::chrono::milliseconds(10);
    std::this_thread::sleep_until(next);
  }
}

}  // namespace sample
}  // namespace cadl
