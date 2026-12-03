#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "sift/types.hpp"

struct sqlite3;
struct sqlite3_stmt;

namespace sift {

class Database {
 public:
  explicit Database(const std::string& path);
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  void add_folder(const std::string& path);
  std::vector<std::string> list_folders() const;

  std::unordered_map<std::string, FileMeta> load_file_meta() const;
  void upsert_file(const FileMeta& meta);
  void delete_file(const std::string& path);

  // Upsert file meta and replace all chunks in one transaction (single writer).
  void write_file_chunks(const FileMeta& meta, const std::vector<Chunk>& chunks,
                         const std::vector<std::optional<Embedding>>& embeddings);

  void begin();
  void commit();
  void rollback();

  IndexStats stats() const;

  std::vector<SearchHit> keyword_search(const std::string& query, int limit) const;

  // Load all chunks that have embeddings into memory.
  std::vector<IndexedChunk> load_embedded_chunks() const;
  std::vector<IndexedChunk> load_all_chunks() const;

  std::optional<IndexedChunk> get_chunk(std::int64_t id) const;

 private:
  void exec(const char* sql);
  void migrate();

  sqlite3* db_ = nullptr;
  mutable std::mutex write_mu_;
};

}  // namespace sift
