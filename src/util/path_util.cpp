#include "util/path_util.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <sys/stat.h>
#include <windows.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#define MKDIR(path) ::mkdir(path, 0755)
#endif

namespace cadl {

namespace {

struct FileIdentity {
  uint64_t device = 0;
  uint64_t inode = 0;
};

bool ReadFileIdentity(const std::string &path, FileIdentity *identity) {
#ifdef _WIN32
  struct _stat64 fileStat{};
  if (_stat64(path.c_str(), &fileStat) != 0) return false;
#else
  struct stat fileStat{};
  if (stat(path.c_str(), &fileStat) != 0) return false;
#endif
  identity->device = static_cast<uint64_t>(fileStat.st_dev);
  identity->inode = static_cast<uint64_t>(fileStat.st_ino);
  return true;
}

std::string CurrentWorkingDirectory() {
  std::vector<char> buffer(256);
  while (true) {
#ifdef _WIN32
    if (_getcwd(buffer.data(), static_cast<int>(buffer.size())) != nullptr)
#else
    if (getcwd(buffer.data(), buffer.size()) != nullptr)
#endif
      return buffer.data();
    if (errno != ERANGE) return "";
    buffer.resize(buffer.size() * 2);
  }
}

bool IsAbsolutePath(const std::string &path) {
#ifdef _WIN32
  return path.size() >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
         path[1] == ':' && (path[2] == '/' || path[2] == '\\');
#else
  return !path.empty() && path.front() == '/';
#endif
}

std::string LexicallyNormalizeAbsolutePath(const std::string &path) {
#ifdef _WIN32
  constexpr char kPathSeparators[] = "/\\";
#else
  constexpr char kPathSeparators[] = "/";
#endif
  const std::string workingDirectory = CurrentWorkingDirectory();
  std::string absolutePath = path;
  if (!IsAbsolutePath(absolutePath) && !workingDirectory.empty()) {
    absolutePath = workingDirectory + "/" + absolutePath;
  }

  const bool isAbsolute = IsAbsolutePath(absolutePath);
  const size_t lastSeparator = absolutePath.find_last_of(kPathSeparators);
  const std::string lastComponent =
      lastSeparator == std::string::npos ? absolutePath : absolutePath.substr(lastSeparator + 1);
  const bool keepTrailingSeparator =
      !absolutePath.empty() && (lastComponent.empty() || lastComponent == "." || lastComponent == "..");

  std::vector<std::string> components;
  size_t begin = 0;
  while (begin <= absolutePath.size()) {
    const size_t end = absolutePath.find_first_of(kPathSeparators, begin);
    const std::string component =
        absolutePath.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
    if (!component.empty() && component != ".") {
      if (component == "..") {
        if (!components.empty() && components.back() != "..") {
          components.pop_back();
        } else if (!isAbsolute) {
          components.push_back(component);
        }
      } else {
        components.push_back(component);
      }
    }
    if (end == std::string::npos) break;
    begin = end + 1;
  }

  std::string normalized = isAbsolute ? "/" : "";
  for (size_t i = 0; i < components.size(); ++i) {
    if (i > 0 || isAbsolute) normalized += i == 0 && isAbsolute ? "" : "/";
    normalized += components[i];
  }
  if (keepTrailingSeparator && normalized != "/" && !normalized.empty()) normalized += "/";
  return normalized;
}

}  // namespace

bool EnsureDir(const std::string &dirPath) {
  if (dirPath.empty()) return false;

  // Create level by level; skip directories that already exist.
  std::string path = dirPath;
  // Strip trailing slashes.
  while (!path.empty() && path.back() == '/') {
    path.pop_back();
  }
  if (path.empty()) return true;

  size_t pos = 0;
  while (pos != std::string::npos) {
    pos = path.find('/', pos + 1);
    std::string sub = (pos == std::string::npos) ? path : path.substr(0, pos);
    if (sub.empty()) continue;

#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(sub.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
      continue;
    }
#else
    struct stat st;
    if (stat(sub.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
      continue;
    }
#endif

    if (MKDIR(sub.c_str()) != 0) {
      // Treat "already exists" (EEXIST) as success.
#ifdef _WIN32
      // _mkdir returns -1 with errno == EEXIST when the directory exists.
      if (errno == EEXIST) continue;
#else
      if (errno == EEXIST) continue;
#endif
      return false;
    }
  }
  return true;
}

bool ArePathsSameFile(const std::string &first, const std::string &second) {
  FileIdentity firstIdentity;
  FileIdentity secondIdentity;
  const bool hasFirstIdentity = ReadFileIdentity(first, &firstIdentity);
  const bool hasSecondIdentity = ReadFileIdentity(second, &secondIdentity);
  if (hasFirstIdentity && hasSecondIdentity) {
    return firstIdentity.device == secondIdentity.device && firstIdentity.inode == secondIdentity.inode;
  }
  return LexicallyNormalizeAbsolutePath(first) == LexicallyNormalizeAbsolutePath(second);
}

}  // namespace cadl
