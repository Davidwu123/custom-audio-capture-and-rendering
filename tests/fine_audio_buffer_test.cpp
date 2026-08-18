#include "core/fine_audio_buffer.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace cadl;

// Helper: generate a PCM buffer of given size filled with a ramp pattern.
static std::vector<uint8_t> makePcm(int size, int startValue = 0) {
  std::vector<uint8_t> buf(size);
  for (int i = 0; i < size; ++i) {
    buf[i] = static_cast<uint8_t>((i + startValue) % 256);
  }
  return buf;
}

// 48kHz/1ch/S16LE: 10ms = 480 samples * 2 bytes = 960 bytes
static constexpr int kBytes10MsMono48k = 960;

TEST(FineAudioBufferTest, Exactly10Ms) {
  int callbackCount = 0;
  int lastLength = 0;
  FineAudioBuffer buf(
      [&](const void *data, int length) {
        callbackCount++;
        lastLength = length;
      },
      48000, 1);

  auto pcm = makePcm(kBytes10MsMono48k);
  buf.deliverRecordedData(pcm.data(), pcm.size());

  EXPECT_EQ(callbackCount, 1);
  EXPECT_EQ(lastLength, kBytes10MsMono48k);
  EXPECT_EQ(buf.pendingSize(), 0);
}

TEST(FineAudioBufferTest, LargerThan10Ms_20Ms) {
  int callbackCount = 0;
  FineAudioBuffer buf(
      [&](const void *, int length) {
        EXPECT_EQ(length, kBytes10MsMono48k);
        callbackCount++;
      },
      48000, 1);

  // 20ms = 1920 bytes
  auto pcm = makePcm(kBytes10MsMono48k * 2);
  buf.deliverRecordedData(pcm.data(), pcm.size());

  EXPECT_EQ(callbackCount, 2);
  EXPECT_EQ(buf.pendingSize(), 0);
}

TEST(FineAudioBufferTest, NonAligned_15Ms) {
  std::vector<int> lengths;
  FineAudioBuffer buf([&](const void *, int length) { lengths.push_back(length); }, 48000, 1);

  // 15ms = 1440 bytes
  auto pcm1 = makePcm(1440);
  buf.deliverRecordedData(pcm1.data(), pcm1.size());

  // Should deliver 1 frame (960 bytes), leaving 480 pending
  EXPECT_EQ(lengths.size(), 1u);
  EXPECT_EQ(lengths[0], kBytes10MsMono48k);
  EXPECT_EQ(buf.pendingSize(), 480);

  // Send another 5ms (480 bytes) to complete the second frame
  auto pcm2 = makePcm(480, 1440);
  buf.deliverRecordedData(pcm2.data(), pcm2.size());

  EXPECT_EQ(lengths.size(), 2u);
  EXPECT_EQ(lengths[1], kBytes10MsMono48k);
  EXPECT_EQ(buf.pendingSize(), 0);
}

TEST(FineAudioBufferTest, LessThan10Ms_5Ms) {
  int callbackCount = 0;
  FineAudioBuffer buf([&](const void *, int) { callbackCount++; }, 48000, 1);

  // 5ms = 480 bytes — not enough for a frame
  auto pcm = makePcm(480);
  buf.deliverRecordedData(pcm.data(), pcm.size());

  EXPECT_EQ(callbackCount, 0);
  EXPECT_EQ(buf.pendingSize(), 480);

  // Second 5ms completes the frame
  auto pcm2 = makePcm(480, 480);
  buf.deliverRecordedData(pcm2.data(), pcm2.size());

  EXPECT_EQ(callbackCount, 1);
  EXPECT_EQ(buf.pendingSize(), 0);
}

TEST(FineAudioBufferTest, ResetClearsBuffer) {
  int callbackCount = 0;
  FineAudioBuffer buf([&](const void *, int) { callbackCount++; }, 48000, 1);

  // Send partial data
  auto pcm = makePcm(480);
  buf.deliverRecordedData(pcm.data(), pcm.size());
  EXPECT_EQ(callbackCount, 0);
  EXPECT_EQ(buf.pendingSize(), 480);

  buf.reset();
  EXPECT_EQ(buf.pendingSize(), 0);

  // After reset, sending 480 bytes should not trigger callback
  // (still incomplete frame)
  buf.deliverRecordedData(pcm.data(), pcm.size());
  EXPECT_EQ(callbackCount, 0);
  EXPECT_EQ(buf.pendingSize(), 480);
}

TEST(FineAudioBufferTest, MultipleRates) {
  // 16kHz/1ch/S16LE: 10ms = 160 samples * 2 bytes = 320 bytes
  {
    int callbackCount = 0;
    FineAudioBuffer buf(
        [&](const void *, int length) {
          EXPECT_EQ(length, 320);
          callbackCount++;
        },
        16000, 1);

    auto pcm = makePcm(320);
    buf.deliverRecordedData(pcm.data(), pcm.size());
    EXPECT_EQ(callbackCount, 1);
  }

  // 44100Hz/2ch/S16LE: 10ms = 441 * 2 * 2 = 1764 bytes
  {
    int callbackCount = 0;
    FineAudioBuffer buf(
        [&](const void *, int length) {
          EXPECT_EQ(length, 1764);
          callbackCount++;
        },
        44100, 2);

    auto pcm = makePcm(1764);
    buf.deliverRecordedData(pcm.data(), pcm.size());
    EXPECT_EQ(callbackCount, 1);
  }

  // 8kHz/1ch/S16LE: 10ms = 80 * 2 = 160 bytes
  {
    int callbackCount = 0;
    FineAudioBuffer buf(
        [&](const void *, int length) {
          EXPECT_EQ(length, 160);
          callbackCount++;
        },
        8000, 1);

    auto pcm = makePcm(160);
    buf.deliverRecordedData(pcm.data(), pcm.size());
    EXPECT_EQ(callbackCount, 1);
  }
}

TEST(FineAudioBufferTest, EmptyData) {
  int callbackCount = 0;
  FineAudioBuffer buf([&](const void *, int) { callbackCount++; }, 48000, 1);

  buf.deliverRecordedData(nullptr, 0);
  buf.deliverRecordedData(nullptr, -1);

  uint8_t dummy = 0;
  buf.deliverRecordedData(&dummy, 0);

  EXPECT_EQ(callbackCount, 0);
  EXPECT_EQ(buf.pendingSize(), 0);
}

TEST(FineAudioBufferTest, DataIntegrityAcrossFrames) {
  // Verify that split frames contain the correct byte sequence
  std::vector<std::vector<uint8_t>> capturedFrames;
  FineAudioBuffer buf(
      [&](const void *data, int length) {
        const auto *bytes = static_cast<const uint8_t *>(data);
        capturedFrames.emplace_back(bytes, bytes + length);
      },
      48000, 1);

  // 25ms = 2400 bytes = 2 full 10ms frames + 480 remaining
  auto pcm = makePcm(2400);
  buf.deliverRecordedData(pcm.data(), pcm.size());

  EXPECT_EQ(capturedFrames.size(), 2u);

  // First frame: bytes 0..959
  for (int i = 0; i < kBytes10MsMono48k; ++i) {
    EXPECT_EQ(capturedFrames[0][i], pcm[i]);
  }

  // Second frame: bytes 960..1919
  for (int i = 0; i < kBytes10MsMono48k; ++i) {
    EXPECT_EQ(capturedFrames[1][i], pcm[960 + i]);
  }

  EXPECT_EQ(buf.pendingSize(), 480);

  // Complete the third frame
  auto pcm2 = makePcm(480, 2400);
  buf.deliverRecordedData(pcm2.data(), pcm2.size());

  EXPECT_EQ(capturedFrames.size(), 3u);

  // Third frame: original bytes 1920..1919 + new bytes 0..479
  for (int i = 0; i < 480; ++i) {
    EXPECT_EQ(capturedFrames[2][i], pcm[1920 + i]);
  }
  for (int i = 0; i < 480; ++i) {
    EXPECT_EQ(capturedFrames[2][480 + i], pcm2[i]);
  }
}