#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "sift/types.hpp"

namespace sift {

enum class ChangeKind { Unchanged, Added, Modified, Deleted };

struct FileChange {
  ChangeKind kind = ChangeKind::Unchanged;
  FileMeta current;
  // For Deleted, current.path is the old path; hash/mtime may be empty/0.
};

// Compare scanned files against previously indexed metadata.
// `previous` is keyed by absolute path.
std::vector<FileChange> detect_changes(const std::vector<FileMeta>& scanned,
                                       const std::unordered_map<std::string, FileMeta>& previous);

// Convenience: decide if a single file needs re-index.
bool needs_reindex(const FileMeta& current, const FileMeta* previous);

}  // namespace sift
