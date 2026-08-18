#pragma once

#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace cadl {

std::string BuildDefaultProcessDumpStem(const char *prefix, int sampleRate, int channels);

std::string BuildTimestampedDumpFileName(const std::string &stem, const std::string &extension = ".pcm");

class RawPcmDebugWriter {
 public:
  RawPcmDebugWriter() = default;
  ~RawPcmDebugWriter();

  RawPcmDebugWriter(const RawPcmDebugWriter &) = delete;
  RawPcmDebugWriter &operator=(const RawPcmDebugWriter &) = delete;

  bool open(const std::string &dirPath, const std::string &fileName);
  bool write(const void *data, int length);
  void close();

  bool isOpen() const { return file_ != nullptr; }
  const std::string &path() const { return path_; }

 private:
  FILE *file_ = nullptr;
  std::string path_;
};

class RawPcmDebugDumpManager {
 public:
  RawPcmDebugDumpManager() = default;

  void configure(bool enabled, const std::string &dumpDir);
  bool write(const std::string &fileStem, const void *data, int length);

 private:
  std::mutex mutex_;
  bool enabled_ = false;
  std::string dumpDir_;
  std::unordered_map<std::string, std::unique_ptr<RawPcmDebugWriter>> writers_;
};

using RawPcmDebugDumpManagerPtr = std::shared_ptr<RawPcmDebugDumpManager>;

}  // namespace cadl
