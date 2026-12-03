#include "sift/scanner.hpp"

#include <system_error>

#include "sift/hash.hpp"
#include "sift/ignore.hpp"

namespace sift {

void scan_folder(const std::filesystem::path& root, const FileVisitor& visit) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::exists(root, ec)) {
    return;
  }
  fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
  fs::recursive_directory_iterator end;
  for (; it != end; it.increment(ec)) {
    if (ec) {
      ec.clear();
      continue;
    }
    const fs::path& p = it->path();
    if (it->is_directory(ec)) {
      if (ignored_dir_names().count(p.filename().string()) > 0) {
        it.disable_recursion_pending();
      }
      continue;
    }
    if (!it->is_regular_file(ec)) {
      continue;
    }
    if (should_ignore_path(p) || !is_indexable_extension(p)) {
      continue;
    }
    FileMeta meta;
    meta.path = fs::weakly_canonical(p, ec).string();
    if (ec) {
      meta.path = fs::absolute(p, ec).string();
      ec.clear();
    }
    meta.size = static_cast<std::uint64_t>(it->file_size(ec));
    if (ec) {
      ec.clear();
      meta.size = 0;
    }
    meta.mtime_ns = mtime_ns(p);
    try {
      meta.content_hash = sha256_file(p);
    } catch (...) {
      continue;
    }
    visit(meta);
  }
}

std::vector<FileMeta> scan_folder(const std::filesystem::path& root) {
  std::vector<FileMeta> out;
  scan_folder(root, [&](const FileMeta& m) { out.push_back(m); });
  return out;
}

}  // namespace sift
