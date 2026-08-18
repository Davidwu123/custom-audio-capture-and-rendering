#import "CadlSampleBridge.h"

#include <memory>
#include <mutex>
#include <string>

#include "samples/common/sample_engine.h"

namespace {
constexpr int kSampleRate = 48000;
constexpr int kChannels = 1;
} // namespace

@implementation CadlSampleBridge {
  std::mutex _mutex;
  std::unique_ptr<cadl::sample::SampleEngine> _engine;
  std::string _status;
}

- (instancetype)init {
  if ((self = [super init])) {
    _status = "idle";
    cadl::sample::SampleEngine::Callbacks callbacks;
    callbacks.onLevel = nullptr;
    callbacks.onStatus = [self](const std::string &message) {
      std::lock_guard<std::mutex> lock(_mutex);
      _status = message;
    };
    _engine = std::make_unique<cadl::sample::SampleEngine>(std::move(callbacks));
  }
  return self;
}

- (BOOL)startLoopback:(NSString *)dumpDir {
  std::lock_guard<std::mutex> lock(_mutex);
  return _engine->startLoopback(kSampleRate, kChannels, std::string(dumpDir.UTF8String ?: ""));
}

- (void)stopLoopback {
  std::lock_guard<std::mutex> lock(_mutex);
  _engine->stopLoopback();
}

- (BOOL)isLoopbackActive {
  std::lock_guard<std::mutex> lock(_mutex);
  return _engine->isLoopbackActive();
}

- (BOOL)startTone {
  std::lock_guard<std::mutex> lock(_mutex);
  return _engine->startTone(kSampleRate, kChannels);
}

- (void)stopTone {
  std::lock_guard<std::mutex> lock(_mutex);
  _engine->stopTone();
}

- (BOOL)isToneActive {
  std::lock_guard<std::mutex> lock(_mutex);
  return _engine->isToneActive();
}

- (void)setDumpEnabled:(BOOL)enabled {
  std::lock_guard<std::mutex> lock(_mutex);
  _engine->setDumpEnabled(enabled);
}

- (float)currentLevel {
  std::lock_guard<std::mutex> lock(_mutex);
  return _engine->currentLevel();
}

- (NSString *)status {
  std::lock_guard<std::mutex> lock(_mutex);
  return [NSString stringWithUTF8String:_status.c_str()];
}

@end
