#pragma once

#include <string>

namespace cadl {

/// Ensure dirPath exists (created recursively, like `mkdir -p`).
/// Returns true if the directory already existed or was created.
bool EnsureDir(const std::string &dirPath);

/// Prefer comparing filesystem identity; fall back to comparing
/// absolute + lexically-normalized paths when identity is unavailable.
bool ArePathsSameFile(const std::string &first, const std::string &second);

}  // namespace cadl
