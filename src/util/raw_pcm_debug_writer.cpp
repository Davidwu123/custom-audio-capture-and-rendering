#include "cadl/raw_pcm_debug_writer.h"

#include <chrono>
#include <ctime>

#include "util/path_util.h"

namespace cadl {

namespace {

std::tm LocalTime(std::time_t timeValue) {
  std::tm localTime{};
#if defined(_WIN32)
  localtime_s(&localTime, &timeValue);
#else
  localtime_r(&timeValue, &localTime);
#endif
  return localTime;
}

}  // namespace

std::string BuildDefaultProcessDumpStem(const char *prefix, int sampleRate, int channels) {
  char stem[128];
  snprintf(stem, sizeof(stem), "%s_sr%d_ch%d_input", prefix, sampleRate, channels);
  return stem;
}

std::string BuildTimestampedDumpFileName(const std::string &stem, const std::string &extension) {
  const auto now = std::chrono::system_clock::now();
  const auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  const auto localTime = LocalTime(nowTimeT);
  const auto centiseconds = static_cast<int>(
      (std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() / 10) % 100);

  char fileName[256];
  snprintf(fileName, sizeof(fileName), "%s_%d-%d-%d_%d-%d-%d_%02d%s", stem.c_str(), localTime.tm_year + 1900,
           localTime.tm_mon + 1, localTime.tm_mday, localTime.tm_hour, localTime.tm_min, localTime.tm_sec, centiseconds,
           extension.c_str());
  return fileName;
}

RawPcmDebugWriter::~RawPcmDebugWriter() { close(); }

bool RawPcmDebugWriter::open(const std::string &dirPath, const std::string &fileName) {
  close();
  if (dirPath.empty() || fileName.empty()) {
    return false;
  }
  if (!EnsureDir(dirPath)) {
    return false;
  }
  std::string fullPath = dirPath;
  if (!fullPath.empty() && fullPath.back() != '/') {
    fullPath.push_back('/');
  }
  fullPath += fileName;
  FILE *file = fopen(fullPath.c_str(), "wb");
  if (!file) {
    return false;
  }
  file_ = file;
  path_ = fullPath;
  return true;
}

bool RawPcmDebugWriter::write(const void *data, int length) {
  if (!file_ || !data || length <= 0) {
    return false;
  }
  const bool wrote = fwrite(data, 1, static_cast<size_t>(length), file_) == static_cast<size_t>(length);
  if (!wrote) {
    return false;
  }
  return fflush(file_) == 0;
}

void RawPcmDebugWriter::close() {
  if (file_) {
    fclose(file_);
    file_ = nullptr;
  }
  path_.clear();
}

void RawPcmDebugDumpManager::configure(bool enabled, const std::string &dumpDir) {
  std::lock_guard<std::mutex> lock(mutex_);
  const bool dumpDirChanged = dumpDir_ != dumpDir;
  enabled_ = enabled;
  dumpDir_ = dumpDir;
  if (!enabled_ || dumpDirChanged) {
    writers_.clear();
  }
}

bool RawPcmDebugDumpManager::write(const std::string &fileStem, const void *data, int length) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!enabled_ || dumpDir_.empty() || fileStem.empty() || !data || length <= 0) {
    return false;
  }
  auto &writer = writers_[fileStem];
  if (!writer) {
    writer = std::make_unique<RawPcmDebugWriter>();
  }
  if (!writer->isOpen() && !writer->open(dumpDir_, BuildTimestampedDumpFileName(fileStem))) {
    return false;
  }
  return writer->write(data, length);
}

}  // namespace cadl
