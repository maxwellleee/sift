#include "sift/search.hpp"

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

#include "sift/ranking.hpp"

namespace sift {

SearchEngine::SearchEngine(Database& db, Embedder& embedder) : db_(db), embedder_(embedder) {}

void SearchEngine::reload() {
  embeddings_ = db_.load_embedded_chunks();
}

std::vector<SearchHit> SearchEngine::semantic_search(const std::vector<float>& query_vec,
                                                     int limit) const {
  struct Scored {
    std::size_t idx;
    double score;
  };

  const std::size_t n = embeddings_.size();
  if (n == 0 || query_vec.empty()) {
    return {};
  }

  const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
  const std::size_t n_threads = std::min<std::size_t>(hw, n);
  std::vector<std::vector<Scored>> local(n_threads);

  auto worker = [&](std::size_t tid) {
    const std::size_t chunk = (n + n_threads - 1) / n_threads;
    const std::size_t begin = tid * chunk;
    const std::size_t end = std::min(n, begin + chunk);
    auto& out = local[tid];
    out.reserve(std::min<std::size_t>(static_cast<std::size_t>(limit) * 2, end - begin));
    for (std::size_t i = begin; i < end; ++i) {
      const double s = cosine_similarity(query_vec, embeddings_[i].embedding);
      out.push_back(Scored{i, s});
    }
  };

  std::vector<std::thread> threads;
  threads.reserve(n_threads);
  for (std::size_t t = 0; t < n_threads; ++t) {
    threads.emplace_back(worker, t);
  }
  for (auto& th : threads) {
    th.join();
  }

  std::vector<Scored> all;
  for (auto& part : local) {
    all.insert(all.end(), part.begin(), part.end());
  }
  const std::size_t keep = std::min(all.size(), static_cast<std::size_t>(std::max(limit, 1)));
  std::partial_sort(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(keep), all.end(),
                    [](const Scored& a, const Scored& b) { return a.score > b.score; });

  std::vector<SearchHit> hits;
  hits.reserve(keep);
  for (std::size_t i = 0; i < keep; ++i) {
    const auto& c = embeddings_[all[i].idx];
    SearchHit h;
    h.path = c.path;
    h.snippet = c.text.size() > 240 ? c.text.substr(0, 237) + "..." : c.text;
    h.score = all[i].score;
    h.page = c.page;
    h.chunk_index = c.chunk_index;
    h.source = "semantic";
    hits.push_back(std::move(h));
  }
  return hits;
}

std::vector<SearchHit> SearchEngine::search(const std::string& query, int limit,
                                            const std::string& mode) const {
  if (mode == "keyword") {
    return db_.keyword_search(query, limit);
  }

  std::vector<SearchHit> semantic;
  if (mode == "semantic" || mode == "hybrid") {
    if (embedder_.available()) {
      auto emb = embedder_.embed(query);
      if (emb) {
        semantic = semantic_search(emb->values, limit);
      }
    }
    if (mode == "semantic") {
      return semantic;
    }
  }

  auto keyword = db_.keyword_search(query, limit);
  if (semantic.empty()) {
    return keyword;
  }
  if (keyword.empty()) {
    return semantic;
  }
  return rrf_fuse({keyword, semantic}, 60, limit);
}

}  // namespace sift
