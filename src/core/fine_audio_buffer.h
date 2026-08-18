#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace cadl {

// FineAudioBuffer splits/accumulates arbitrary-size PCM data into 10ms frames.
//
// Designed after WebRTC's FineAudioBuffer::DeliverRecordedData pattern:
//   - Append incoming data to an internal buffer
//   - Drain in 10ms chunks via the OnFrame callback
//   - Remaining data stays in the buffer for the next call
//
// This is needed because platform audio capture APIs (e.g. HarmonyOS
// OH_AudioCapturer, iOS AVAudioEngine) may deliver data in sizes that are not
// exactly 10ms, while cadl's delivery contract is strict 10ms frames.
//
// Usage:
//   FineAudioBuffer buf(onCaptured, 48000, 1);
//   buf.deliverRecordedData(buffer, bufferLen);  // splits/accumulates
//   internally buf.reset();                                  // clear on stop
class FineAudioBuffer {
 public:
  using OnFrame = std::function<void(const void *data, int length)>;

  FineAudioBuffer(OnFrame onFrame, int sampleRate, int channels);
  ~FineAudioBuffer();

  // Feed arbitrary-length PCM data (S16LE interleaved).
  // Internally splits into 10ms frames and calls onFrame for each.
  // Partial frames (< 10ms) are accumulated until enough data arrives.
  void deliverRecordedData(const void *data, int length);

  // Clear internal buffer. Call on stop/reset.
  void reset();

  // Current pending data size in bytes (for diagnostics).
  int pendingSize() const;

 private:
  OnFrame onFrame_;
  int bytesPerFrame10Ms_;
  std::vector<uint8_t> buffer_;
};

}  // namespace cadl