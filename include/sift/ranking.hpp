#pragma once

#include <string>
#include <vector>

#include "sift/types.hpp"

namespace sift {

// Reciprocal Rank Fusion: score = sum 1/(k + rank) across lists.
// Each input list should be ordered best-first. Identities are path+chunk_index.
std::vector<SearchHit> rrf_fuse(const std::vector<std::vector<SearchHit>>& ranked_lists, int k = 60,
                                int limit = 10);

}  // namespace sift
