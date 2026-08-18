#include "cadl/audio_capture.h"

#include <gtest/gtest.h>

using namespace cadl;

// Host (non-Android) tests — factory returns stub, start() must fail
// gracefully.

namespace {

IAudioCapture *CreateCapture(IAudioCapture::OnCaptured onCaptured) {
  return createAudioCapture(std::move(onCaptured), nullptr);
}

}  // namespace

TEST(AudioCaptureTest, FactoryReturnsNonNull) {
  auto *capture = CreateCapture([](const void *, int) {});
  EXPECT_NE(capture, nullptr);
  delete capture;
}

TEST(AudioCaptureTest, InitDestroyLifecycle) {
  auto *capture = CreateCapture([](const void *, int) {});
  EXPECT_TRUE(capture->init());
  capture->destroy();
  delete capture;
}

TEST(AudioCaptureTest, StartReturnsFalseOnHost) {
  auto *capture = CreateCapture([](const void *, int) {});
  capture->init();
  EXPECT_FALSE(capture->start(16000, 1));
  capture->destroy();
  delete capture;
}

TEST(AudioCaptureTest, IsCapturingReturnsFalseOnHost) {
  auto *capture = CreateCapture([](const void *, int) {});
  EXPECT_FALSE(capture->isCapturing());
  capture->init();
  EXPECT_FALSE(capture->isCapturing());
  capture->start(16000, 1);
  EXPECT_FALSE(capture->isCapturing());
  capture->destroy();
  delete capture;
}

TEST(AudioCaptureTest, StopWithoutStartIsSafe) {
  auto *capture = CreateCapture([](const void *, int) {});
  capture->stop();
  capture->init();
  capture->stop();
  capture->destroy();
  delete capture;
}

TEST(AudioCaptureTest, CapturedCallbackNotInvokedOnHost) {
  int callbackCount = 0;
  auto *capture = CreateCapture([&](const void *, int) { callbackCount++; });
  capture->init();
  capture->start(16000, 1);
  EXPECT_EQ(callbackCount, 0);
  capture->destroy();
  delete capture;
}
