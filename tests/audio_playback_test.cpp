#include "cadl/audio_playback.h"

#include <gtest/gtest.h>

using namespace cadl;

// Host (stub backend) tests — factory returns the stub, start() must fail
// gracefully and write() must stay safe.

namespace {

IAudioPlayback *CreatePlayback() { return createAudioPlayback(); }

}  // namespace

TEST(AudioPlaybackTest, FactoryReturnsNonNull) {
  auto *playback = CreatePlayback();
  EXPECT_NE(playback, nullptr);
  delete playback;
}

TEST(AudioPlaybackTest, InitDestroyLifecycle) {
  auto *playback = CreatePlayback();
  EXPECT_TRUE(playback->init());
  playback->destroy();
  delete playback;
}

TEST(AudioPlaybackTest, StartReturnsFalseOnHost) {
  auto *playback = CreatePlayback();
  playback->init();
  EXPECT_FALSE(playback->start(16000, 1));
  playback->destroy();
  delete playback;
}

TEST(AudioPlaybackTest, IsPlayingReturnsFalseOnHost) {
  auto *playback = CreatePlayback();
  EXPECT_FALSE(playback->isPlaying());
  playback->init();
  EXPECT_FALSE(playback->isPlaying());
  playback->start(16000, 1);
  EXPECT_FALSE(playback->isPlaying());
  playback->destroy();
  delete playback;
}

TEST(AudioPlaybackTest, StopWithoutStartIsSafe) {
  auto *playback = CreatePlayback();
  playback->stop();
  playback->init();
  playback->stop();
  playback->destroy();
  delete playback;
}

TEST(AudioPlaybackTest, WriteIsSafeOnHost) {
  const uint8_t samples[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  auto *playback = CreatePlayback();
  playback->init();
  playback->write(samples, sizeof(samples));  // must not crash or play
  EXPECT_FALSE(playback->isPlaying());
  playback->destroy();
  delete playback;
}
