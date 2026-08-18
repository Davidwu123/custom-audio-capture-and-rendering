#include "cadl/raw_pcm_debug_writer.h"

#include <dirent.h>
#include <unistd.h>

#include <cstdio>
#include <regex>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace cadl {
namespace {

std::string MakeTempDir() {
  char path[256];
  snprintf(path, sizeof(path), "/tmp/cadl_raw_pcm_writer_%d", getpid());
  return path;
}

std::vector<uint8_t> ReadAllBytes(const std::string &path) {
  FILE *file = fopen(path.c_str(), "rb");
  if (!file) {
    return {};
  }
  std::vector<uint8_t> bytes;
  uint8_t buffer[128];
  while (true) {
    const size_t count = fread(buffer, 1, sizeof(buffer), file);
    if (count == 0) {
      break;
    }
    bytes.insert(bytes.end(), buffer, buffer + count);
  }
  fclose(file);
  return bytes;
}

std::string FindSingleFileWithPrefix(const std::string &dir, const std::string &prefix) {
  DIR *directory = opendir(dir.c_str());
  if (!directory) {
    return "";
  }
  std::string match;
  while (dirent *entry = readdir(directory)) {
    const std::string name = entry->d_name;
    if (name.rfind(prefix, 0) == 0) {
      match = dir + "/" + name;
      break;
    }
  }
  closedir(directory);
  return match;
}

}  // namespace

TEST(RawPcmDebugWriterTest, OpenWriteAndCloseCreatesExpectedFile) {
  RawPcmDebugWriter writer;
  const std::string dir = MakeTempDir();
  const std::string name = "capture_input.pcm";
  const std::vector<uint8_t> input = {1, 2, 3, 4, 5, 6};

  ASSERT_TRUE(writer.open(dir, name));
  EXPECT_TRUE(writer.isOpen());
  EXPECT_TRUE(writer.write(input.data(), static_cast<int>(input.size())));
  const std::string expectedPath = dir + "/" + name;
  EXPECT_EQ(expectedPath, writer.path());

  writer.close();
  EXPECT_FALSE(writer.isOpen());
  EXPECT_TRUE(writer.path().empty());

  const std::vector<uint8_t> output = ReadAllBytes(expectedPath);
  EXPECT_EQ(input, output);
  remove(expectedPath.c_str());
  rmdir(dir.c_str());
}

TEST(RawPcmDebugWriterTest, WriteFailsWhenNotOpen) {
  RawPcmDebugWriter writer;
  const uint8_t input[4] = {0, 1, 2, 3};
  EXPECT_FALSE(writer.write(input, sizeof(input)));
}

TEST(RawPcmDebugWriterTest, OpenFailsForEmptyInputs) {
  RawPcmDebugWriter writer;
  EXPECT_FALSE(writer.open("", "a.pcm"));
  EXPECT_FALSE(writer.open("/tmp", ""));
}

TEST(RawPcmDebugWriterTest, DumpManagerWritesCallerProvidedFileNames) {
  RawPcmDebugDumpManager manager;
  const std::string dir = MakeTempDir();
  const std::string nearStem = "custom_near_input";
  const std::string farStem = "custom_far_input";
  const std::vector<uint8_t> nearInput = {1, 3, 5, 7};
  const std::vector<uint8_t> farInput = {2, 4, 6, 8};

  manager.configure(true, dir);
  ASSERT_TRUE(manager.write(nearStem, nearInput.data(), static_cast<int>(nearInput.size())));
  ASSERT_TRUE(manager.write(farStem, farInput.data(), static_cast<int>(farInput.size())));

  const std::string nearPath = FindSingleFileWithPrefix(dir, nearStem + "_");
  const std::string farPath = FindSingleFileWithPrefix(dir, farStem + "_");
  ASSERT_FALSE(nearPath.empty());
  ASSERT_FALSE(farPath.empty());
  EXPECT_EQ(nearInput, ReadAllBytes(nearPath));
  EXPECT_EQ(farInput, ReadAllBytes(farPath));

  remove(nearPath.c_str());
  remove(farPath.c_str());
  rmdir(dir.c_str());
}

TEST(RawPcmDebugWriterTest, TimestampedDumpFileNameUsesExpectedFormat) {
  const std::string fileName = BuildTimestampedDumpFileName("process_stream_sr16000_ch1_input");
  const std::regex pattern(
      R"(process_stream_sr16000_ch1_input_\d{4}-\d{1,2}-\d{1,2}_\d{1,2}-\d{1,2}-\d{1,2}_\d{2}\.pcm)");
  EXPECT_TRUE(std::regex_match(fileName, pattern));
}

TEST(RawPcmDebugWriterTest, DefaultCaptureDumpStemUsesExpectedFormat) {
  EXPECT_EQ("hmos_capture_sr16000_ch2_input", BuildDefaultProcessDumpStem("hmos_capture", 16000, 2));
}

TEST(RawPcmDebugWriterTest, ReconfigureToNewDirectoryCreatesNewFile) {
  RawPcmDebugDumpManager manager;
  const std::string dir1 = MakeTempDir() + "_dir1";
  const std::string dir2 = MakeTempDir() + "_dir2";
  const std::string stem = "switch_dir_input";
  const std::vector<uint8_t> input1 = {1, 2, 3};
  const std::vector<uint8_t> input2 = {4, 5, 6};

  manager.configure(true, dir1);
  ASSERT_TRUE(manager.write(stem, input1.data(), static_cast<int>(input1.size())));
  const std::string path1 = FindSingleFileWithPrefix(dir1, stem + "_");
  ASSERT_FALSE(path1.empty());

  manager.configure(true, dir2);
  ASSERT_TRUE(manager.write(stem, input2.data(), static_cast<int>(input2.size())));
  const std::string path2 = FindSingleFileWithPrefix(dir2, stem + "_");
  ASSERT_FALSE(path2.empty());
  EXPECT_NE(path1, path2);
  EXPECT_EQ(input2, ReadAllBytes(path2));

  remove(path1.c_str());
  remove(path2.c_str());
  rmdir(dir1.c_str());
  rmdir(dir2.c_str());
}

}  // namespace cadl
