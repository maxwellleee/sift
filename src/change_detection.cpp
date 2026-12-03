#include "sift/change_detection.hpp"

#include <unordered_set>

namespace sift {

bool needs_reindex(const FileMeta& current, const FileMeta* previous) {
  if (previous == nullptr) {
    return true;
  }
  if (current.content_hash != previous->content_hash) {
    return true;
  }
  // Hash match → content identical; mtime alone is not enough to force work.
  return false;
}

std::vector<FileChange> detect_changes(const std::vector<FileMeta>& scanned,
                                       const std::unordered_map<std::string, FileMeta>& previous) {
  std::vector<FileChange> changes;
  std::unordered_set<std::string> seen;
  seen.reserve(scanned.size());

  for (const auto& cur : scanned) {
    seen.insert(cur.path);
    auto it = previous.find(cur.path);
    if (it == previous.end()) {
      changes.push_back(FileChange{ChangeKind::Added, cur});
      continue;
    }
    if (needs_reindex(cur, &it->second)) {
      changes.push_back(FileChange{ChangeKind::Modified, cur});
    } else {
      changes.push_back(FileChange{ChangeKind::Unchanged, cur});
    }
  }

  for (const auto& [path, meta] : previous) {
    if (seen.count(path) == 0) {
      FileMeta deleted = meta;
      deleted.path = path;
      changes.push_back(FileChange{ChangeKind::Deleted, deleted});
    }
  }
  return changes;
}

}  // namespace sift
