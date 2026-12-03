#include "sift/ignore.hpp"

#include <algorithm>
#include <cctype>

namespace sift {
namespace {

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

}  // namespace

const std::unordered_set<std::string>& ignored_dir_names() {
  static const std::unordered_set<std::string> kDirs = {
      ".git",
      "node_modules",
      ".svn",
      ".hg",
      "build",
      "cmake-build-debug",
      "cmake-build-release",
      "dist",
      "target",
      ".venv",
      "venv",
      "__pycache__",
      ".tox",
      ".mypy_cache",
      ".idea",
      ".vscode",
      "DerivedData",
      ".sift",
  };
  return kDirs;
}

bool should_ignore_path(const std::filesystem::path& path) {
  for (const auto& part : path) {
    const std::string name = part.string();
    if (ignored_dir_names().count(name) > 0) {
      return true;
    }
  }
  return false;
}

bool is_indexable_extension(const std::filesystem::path& path) {
  static const std::unordered_set<std::string> kExt = {
      ".md",    ".txt",  ".rst", ".org", ".pdf", ".cpp", ".cc",    ".cxx",  ".h",    ".hpp",
      ".c",     ".py",   ".js",  ".ts",  ".tsx", ".jsx", ".java",  ".go",   ".rs",   ".rb",
      ".swift", ".kt",   ".cs",  ".m",   ".mm",  ".sh",  ".cmake", ".json", ".yaml", ".yml",
      ".toml",  ".html", ".css", ".sql", ".r",   ".jl",  ".lua",   ".pl",
  };
  std::string ext = lower(path.extension().string());
  if (ext.empty()) {
    // Allow extensionless notes that look like text filenames.
    const std::string name = lower(path.filename().string());
    return name == "readme" || name == "makefile" || name == "cmakelists.txt";
  }
  return kExt.count(ext) > 0;
}

}  // namespace sift
