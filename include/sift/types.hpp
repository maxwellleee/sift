#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sift {

inline constexpr int kDefaultEmbedDims = 768;
inline constexpr std::size_t kDefaultChunkChars = 800;
inline constexpr std::size_t kDefaultChunkOverlap = 100;

struct FileMeta {
  std::string path;
  std::int64_t mtime_ns = 0;
  std::uint64_t size = 0;
  std::string content_hash;
};

struct ExtractedText {
  std::string path;
  std::string text;
  // Optional per-page markers for PDFs: "---page N---\n"
  bool from_pdf = false;
};

struct Chunk {
  std::string path;
  int chunk_index = 0;
  std::string text;
  int page = 0;  // 0 if unknown / non-PDF
};

struct Embedding {
  std::vector<float> values;
};

struct IndexedChunk {
  std::int64_t id = 0;
  std::string path;
  int chunk_index = 0;
  std::string text;
  int page = 0;
  std::vector<float> embedding;  // empty if keyword-only
};

struct SearchHit {
  std::string path;
  std::string snippet;
  double score = 0.0;
  int page = 0;
  int chunk_index = 0;
  std::string source;  // keyword | semantic | hybrid
};

struct IndexStats {
  std::int64_t files = 0;
  std::int64_t chunks = 0;
  std::int64_t embedded_chunks = 0;
  bool ollama_available = false;
  std::vector<std::string> folders;
};

struct PipelineStats {
  std::int64_t files_seen = 0;
  std::int64_t files_indexed = 0;
  std::int64_t files_skipped = 0;
  std::int64_t files_deleted = 0;
  std::int64_t chunks_written = 0;
  double seconds = 0.0;
};

}  // namespace sift
