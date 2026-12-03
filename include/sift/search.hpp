#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "sift/database.hpp"
#include "sift/embedder.hpp"
#include "sift/types.hpp"

namespace sift {

class SearchEngine {
 public:
  SearchEngine(Database& db, Embedder& embedder);

  // Reload embeddings from DB into memory (call after indexing).
  void reload();

  std::vector<SearchHit> search(const std::string& query, int limit = 10,
                                const std::string& mode = "hybrid") const;

  std::size_t embedding_count() const { return embeddings_.size(); }

  // Exposed for benchmarks: pure brute-force semantic over loaded vectors.
  std::vector<SearchHit> semantic_search(const std::vector<float>& query_vec, int limit) const;

 private:
  Database& db_;
  Embedder& embedder_;
  std::vector<IndexedChunk> embeddings_;
};

}  // namespace sift
