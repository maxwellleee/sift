#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

namespace sift {

bool should_ignore_path(const std::filesystem::path& path);
bool is_indexable_extension(const std::filesystem::path& path);

const std::unordered_set<std::string>& ignored_dir_names();

}  // namespace sift
