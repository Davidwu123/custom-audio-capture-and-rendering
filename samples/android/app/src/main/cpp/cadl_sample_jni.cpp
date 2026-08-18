#include <jni.h>

#include <memory>
#include <mutex>
#include <string>

#include "samples/common/sample_engine.h"

namespace {

constexpr int kSampleRate = 48000;
constexpr int kChannels = 1;

std::mutex gMutex;
std::unique_ptr<cadl::sample::SampleEngine> gEngine;
std::string gLastStatus = "idle";

void ReportStatus(const std::string &message) {
  std::lock_guard<std::mutex> lock(gMutex);
  gLastStatus = message;
}

cadl::sample::SampleEngine *Engine() {
  if (!gEngine) {
    gEngine = std::make_unique<cadl::sample::SampleEngine>(cadl::sample::SampleEngine::Callbacks{
        /*onLevel=*/nullptr,
        /*onStatus=*/[](const std::string &message) { ReportStatus(message); },
    });
  }
  return gEngine.get();
}

}  // namespace

extern "C" {

JNIEXPORT jboolean JNICALL Java_io_cadl_sample_MainActivity_nativeStartLoopback(JNIEnv *env, jclass, jstring dumpDir) {
  const char *dir = env->GetStringUTFChars(dumpDir, nullptr);
  std::string dumpDirCopy = dir ? dir : "";
  env->ReleaseStringUTFChars(dumpDir, dir);
  std::lock_guard<std::mutex> lock(gMutex);
  return Engine()->startLoopback(kSampleRate, kChannels, dumpDirCopy);
}

JNIEXPORT void JNICALL Java_io_cadl_sample_MainActivity_nativeStopLoopback(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->stopLoopback();
}

JNIEXPORT jboolean JNICALL Java_io_cadl_sample_MainActivity_nativeStartTone(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  return Engine()->startTone(kSampleRate, kChannels);
}

JNIEXPORT void JNICALL Java_io_cadl_sample_MainActivity_nativeStopTone(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->stopTone();
}

JNIEXPORT void JNICALL Java_io_cadl_sample_MainActivity_nativeSetDumpEnabled(JNIEnv *, jclass, jboolean enabled) {
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->setDumpEnabled(enabled);
}

JNIEXPORT jboolean JNICALL Java_io_cadl_sample_MainActivity_nativeIsLoopbackActive(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  return Engine()->isLoopbackActive();
}

JNIEXPORT jboolean JNICALL Java_io_cadl_sample_MainActivity_nativeIsToneActive(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  return Engine()->isToneActive();
}

JNIEXPORT jfloat JNICALL Java_io_cadl_sample_MainActivity_nativeGetLevel(JNIEnv *, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  return Engine()->currentLevel();
}

JNIEXPORT jstring JNICALL Java_io_cadl_sample_MainActivity_nativeGetStatus(JNIEnv *env, jclass) {
  std::lock_guard<std::mutex> lock(gMutex);
  return env->NewStringUTF(gLastStatus.c_str());
}

}  // extern "C"
