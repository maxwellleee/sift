#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace sift {

std::string sha256_hex(const std::string& data);
std::string sha256_file(const std::filesystem::path& path);
std::int64_t mtime_ns(const std::filesystem::path& path);

}  // namespace sift
