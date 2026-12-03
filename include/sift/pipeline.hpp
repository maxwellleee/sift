#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "sift/database.hpp"
#include "sift/embedder.hpp"
#include "sift/types.hpp"

namespace sift {

struct PipelineConfig {
  std::size_t num_workers = 4;
  std::size_t queue_capacity = 64;
  std::size_t chunk_chars = kDefaultChunkChars;
  std::size_t chunk_overlap = kDefaultChunkOverlap;
  bool embed = true;
};

class IndexPipeline {
 public:
  IndexPipeline(Database& db, Embedder& embedder, PipelineConfig cfg = {});

  // Index one folder (incremental).
  PipelineStats index_folder(const std::string& folder);

  // Index all registered folders.
  PipelineStats index_all();

 private:
  Database& db_;
  Embedder& embedder_;
  PipelineConfig cfg_;
};

}  // namespace sift
