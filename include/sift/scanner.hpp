#pragma once

#include <filesystem>
#include <functional>
#include <vector>

#include "sift/types.hpp"

namespace sift {

using FileVisitor = std::function<void(const FileMeta&)>;

// Crawl a root directory, visiting indexable files (not ignored).
std::vector<FileMeta> scan_folder(const std::filesystem::path& root);
void scan_folder(const std::filesystem::path& root, const FileVisitor& visit);

}  // namespace sift
