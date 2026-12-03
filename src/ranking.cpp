#include "sift/ranking.hpp"

#include <algorithm>
#include <unordered_map>

namespace sift {
namespace {

std::string hit_key(const SearchHit& h) {
  return h.path + "#" + std::to_string(h.chunk_index);
}

}  // namespace

std::vector<SearchHit> rrf_fuse(const std::vector<std::vector<SearchHit>>& ranked_lists, int k,
                                int limit) {
  struct Acc {
    SearchHit hit;
    double score = 0.0;
  };
  std::unordered_map<std::string, Acc> acc;
  for (const auto& list : ranked_lists) {
    for (std::size_t i = 0; i < list.size(); ++i) {
      const SearchHit& h = list[i];
      const std::string key = hit_key(h);
      const double contrib = 1.0 / (static_cast<double>(k) + static_cast<double>(i + 1));
      auto& a = acc[key];
      if (a.hit.path.empty()) {
        a.hit = h;
      }
      a.score += contrib;
    }
  }

  std::vector<SearchHit> out;
  out.reserve(acc.size());
  for (auto& [_, a] : acc) {
    a.hit.score = a.score;
    a.hit.source = "hybrid";
    out.push_back(std::move(a.hit));
  }
  std::sort(out.begin(), out.end(),
            [](const SearchHit& a, const SearchHit& b) { return a.score > b.score; });
  if (static_cast<int>(out.size()) > limit) {
    out.resize(static_cast<std::size_t>(limit));
  }
  return out;
}

}  // namespace sift
