#pragma once

#include <optional>
#include <string>
#include <vector>

#include "sift/types.hpp"

namespace sift {

class Embedder {
 public:
  Embedder(std::string base_url = "http://127.0.0.1:11434", std::string model = "nomic-embed-text");

  bool available() const;
  int dimensions() const { return dims_; }

  // Returns nullopt if Ollama is down or request fails.
  std::optional<Embedding> embed(const std::string& text) const;
  std::vector<std::optional<Embedding>> embed_batch(const std::vector<std::string>& texts) const;

 private:
  std::string base_url_;
  std::string model_;
  mutable int dims_ = kDefaultEmbedDims;
};

double cosine_similarity(const std::vector<float>& a, const std::vector<float>& b);

}  // namespace sift
