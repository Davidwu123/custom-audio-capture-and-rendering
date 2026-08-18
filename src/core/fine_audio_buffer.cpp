#include "core/fine_audio_buffer.h"

#include <cstring>

namespace cadl {

FineAudioBuffer::FineAudioBuffer(OnFrame onFrame, int sampleRate, int channels)
    : onFrame_(std::move(onFrame)), bytesPerFrame10Ms_(sampleRate * channels * sizeof(int16_t) * 10 / 1000) {}

FineAudioBuffer::~FineAudioBuffer() { reset(); }

void FineAudioBuffer::deliverRecordedData(const void *data, int length) {
  if (!data || length <= 0 || !onFrame_) {
    return;
  }

  // Append incoming data to internal buffer.
  const auto *src = static_cast<const uint8_t *>(data);
  buffer_.insert(buffer_.end(), src, src + length);

  // Drain in 10ms frames.
  while (buffer_.size() >= static_cast<size_t>(bytesPerFrame10Ms_)) {
    onFrame_(buffer_.data(), bytesPerFrame10Ms_);

    // Move remaining data to front of buffer.
    auto remaining = buffer_.size() - bytesPerFrame10Ms_;
    if (remaining > 0) {
      memmove(buffer_.data(), buffer_.data() + bytesPerFrame10Ms_, remaining);
    }
    buffer_.resize(remaining);
  }
}

void FineAudioBuffer::reset() { buffer_.clear(); }

int FineAudioBuffer::pendingSize() const { return static_cast<int>(buffer_.size()); }

}  // namespace cadl