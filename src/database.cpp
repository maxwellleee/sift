#include "sift/database.hpp"

#include <sqlite3.h>

#include <cstring>
#include <stdexcept>

namespace sift {
namespace {

void bind_text(sqlite3_stmt* stmt, int idx, const std::string& s) {
  sqlite3_bind_text(stmt, idx, s.c_str(), static_cast<int>(s.size()), SQLITE_TRANSIENT);
}

std::string column_text(sqlite3_stmt* stmt, int idx) {
  const unsigned char* t = sqlite3_column_text(stmt, idx);
  if (!t) {
    return {};
  }
  return reinterpret_cast<const char*>(t);
}

std::vector<float> blob_to_floats(const void* blob, int bytes) {
  std::vector<float> out;
  if (!blob || bytes <= 0 || bytes % static_cast<int>(sizeof(float)) != 0) {
    return out;
  }
  const std::size_t n = static_cast<std::size_t>(bytes) / sizeof(float);
  out.resize(n);
  std::memcpy(out.data(), blob, static_cast<std::size_t>(bytes));
  return out;
}

}  // namespace

Database::Database(const std::string& path) {
  if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
    throw std::runtime_error(std::string("sqlite open failed: ") +
                             (db_ ? sqlite3_errmsg(db_) : "null"));
  }
  exec("PRAGMA journal_mode=WAL;");
  exec("PRAGMA synchronous=NORMAL;");
  exec("PRAGMA temp_store=MEMORY;");
  exec("PRAGMA foreign_keys=ON;");
  migrate();
}

Database::~Database() {
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

void Database::exec(const char* sql) {
  char* err = nullptr;
  if (sqlite3_exec(db_, sql, nullptr, nullptr, &err) != SQLITE_OK) {
    std::string msg = err ? err : "unknown";
    sqlite3_free(err);
    throw std::runtime_error("sqlite exec failed: " + msg);
  }
}

void Database::migrate() {
  exec(R"SQL(
    CREATE TABLE IF NOT EXISTS folders (
      path TEXT PRIMARY KEY
    );
    CREATE TABLE IF NOT EXISTS files (
      path TEXT PRIMARY KEY,
      mtime_ns INTEGER NOT NULL,
      size INTEGER NOT NULL,
      content_hash TEXT NOT NULL
    );
    CREATE TABLE IF NOT EXISTS chunks (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      path TEXT NOT NULL,
      chunk_index INTEGER NOT NULL,
      text TEXT NOT NULL,
      page INTEGER NOT NULL DEFAULT 0,
      embedding BLOB,
      FOREIGN KEY(path) REFERENCES files(path) ON DELETE CASCADE,
      UNIQUE(path, chunk_index)
    );
    CREATE VIRTUAL TABLE IF NOT EXISTS chunks_fts USING fts5(
      text,
      path UNINDEXED,
      chunk_index UNINDEXED,
      page UNINDEXED,
      content='chunks',
      content_rowid='id'
    );
    CREATE TRIGGER IF NOT EXISTS chunks_ai AFTER INSERT ON chunks BEGIN
      INSERT INTO chunks_fts(rowid, text, path, chunk_index, page)
      VALUES (new.id, new.text, new.path, new.chunk_index, new.page);
    END;
    CREATE TRIGGER IF NOT EXISTS chunks_ad AFTER DELETE ON chunks BEGIN
      INSERT INTO chunks_fts(chunks_fts, rowid, text, path, chunk_index, page)
      VALUES ('delete', old.id, old.text, old.path, old.chunk_index, old.page);
    END;
    CREATE TRIGGER IF NOT EXISTS chunks_au AFTER UPDATE ON chunks BEGIN
      INSERT INTO chunks_fts(chunks_fts, rowid, text, path, chunk_index, page)
      VALUES ('delete', old.id, old.text, old.path, old.chunk_index, old.page);
      INSERT INTO chunks_fts(rowid, text, path, chunk_index, page)
      VALUES (new.id, new.text, new.path, new.chunk_index, new.page);
    END;
  )SQL");
}

void Database::add_folder(const std::string& path) {
  std::lock_guard lock(write_mu_);
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, "INSERT OR IGNORE INTO folders(path) VALUES (?1);", -1, &stmt,
                         nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  bind_text(stmt, 1, path);
  sqlite3_step(stmt);
  sqlite3_finalize(stmt);
}

std::vector<std::string> Database::list_folders() const {
  std::vector<std::string> out;
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT path FROM folders ORDER BY path;", -1, &stmt, nullptr) !=
      SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    out.push_back(column_text(stmt, 0));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::unordered_map<std::string, FileMeta> Database::load_file_meta() const {
  std::unordered_map<std::string, FileMeta> out;
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT path, mtime_ns, size, content_hash FROM files;", -1, &stmt,
                         nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    FileMeta m;
    m.path = column_text(stmt, 0);
    m.mtime_ns = sqlite3_column_int64(stmt, 1);
    m.size = static_cast<std::uint64_t>(sqlite3_column_int64(stmt, 2));
    m.content_hash = column_text(stmt, 3);
    out.emplace(m.path, std::move(m));
  }
  sqlite3_finalize(stmt);
  return out;
}

void Database::upsert_file(const FileMeta& meta) {
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(
          db_,
          "INSERT INTO files(path, mtime_ns, size, content_hash) VALUES(?1,?2,?3,?4) "
          "ON CONFLICT(path) DO UPDATE SET mtime_ns=excluded.mtime_ns, "
          "size=excluded.size, content_hash=excluded.content_hash;",
          -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  bind_text(stmt, 1, meta.path);
  sqlite3_bind_int64(stmt, 2, meta.mtime_ns);
  sqlite3_bind_int64(stmt, 3, static_cast<sqlite3_int64>(meta.size));
  bind_text(stmt, 4, meta.content_hash);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  sqlite3_finalize(stmt);
}

void Database::delete_file(const std::string& path) {
  std::lock_guard lock(write_mu_);
  sqlite3_stmt* del_chunks = nullptr;
  if (sqlite3_prepare_v2(db_, "DELETE FROM chunks WHERE path=?1;", -1, &del_chunks, nullptr) !=
      SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  bind_text(del_chunks, 1, path);
  sqlite3_step(del_chunks);
  sqlite3_finalize(del_chunks);

  sqlite3_stmt* del_file = nullptr;
  if (sqlite3_prepare_v2(db_, "DELETE FROM files WHERE path=?1;", -1, &del_file, nullptr) !=
      SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  bind_text(del_file, 1, path);
  sqlite3_step(del_file);
  sqlite3_finalize(del_file);
}

void Database::begin() {
  exec("BEGIN IMMEDIATE;");
}
void Database::commit() {
  exec("COMMIT;");
}
void Database::rollback() {
  exec("ROLLBACK;");
}

void Database::write_file_chunks(const FileMeta& meta, const std::vector<Chunk>& chunks,
                                 const std::vector<std::optional<Embedding>>& embeddings) {
  std::lock_guard lock(write_mu_);
  begin();
  try {
    upsert_file(meta);
    sqlite3_stmt* del = nullptr;
    if (sqlite3_prepare_v2(db_, "DELETE FROM chunks WHERE path=?1;", -1, &del, nullptr) !=
        SQLITE_OK) {
      throw std::runtime_error(sqlite3_errmsg(db_));
    }
    bind_text(del, 1, meta.path);
    sqlite3_step(del);
    sqlite3_finalize(del);

    sqlite3_stmt* ins = nullptr;
    if (sqlite3_prepare_v2(db_,
                           "INSERT INTO chunks(path, chunk_index, text, page, embedding) "
                           "VALUES(?1,?2,?3,?4,?5);",
                           -1, &ins, nullptr) != SQLITE_OK) {
      throw std::runtime_error(sqlite3_errmsg(db_));
    }
    for (std::size_t i = 0; i < chunks.size(); ++i) {
      const Chunk& c = chunks[i];
      sqlite3_reset(ins);
      sqlite3_clear_bindings(ins);
      bind_text(ins, 1, meta.path);
      sqlite3_bind_int(ins, 2, c.chunk_index);
      bind_text(ins, 3, c.text);
      sqlite3_bind_int(ins, 4, c.page);
      if (i < embeddings.size() && embeddings[i].has_value()) {
        const auto& vals = embeddings[i]->values;
        sqlite3_bind_blob(ins, 5, vals.data(), static_cast<int>(vals.size() * sizeof(float)),
                          SQLITE_TRANSIENT);
      } else {
        sqlite3_bind_null(ins, 5);
      }
      if (sqlite3_step(ins) != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(db_));
      }
    }
    sqlite3_finalize(ins);
    commit();
  } catch (...) {
    rollback();
    throw;
  }
}

IndexStats Database::stats() const {
  IndexStats s;
  s.folders = list_folders();
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM files;", -1, &stmt, nullptr) == SQLITE_OK) {
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      s.files = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
  }
  if (sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM chunks;", -1, &stmt, nullptr) == SQLITE_OK) {
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      s.chunks = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
  }
  if (sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM chunks WHERE embedding IS NOT NULL;", -1, &stmt,
                         nullptr) == SQLITE_OK) {
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      s.embedded_chunks = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
  }
  return s;
}

std::vector<SearchHit> Database::keyword_search(const std::string& query, int limit) const {
  std::vector<SearchHit> out;
  sqlite3_stmt* stmt = nullptr;
  // Use FTS5 bm25; lower is better, convert to positive score.
  const char* sql =
      "SELECT c.path, c.text, c.page, c.chunk_index, bm25(chunks_fts) AS rank "
      "FROM chunks_fts "
      "JOIN chunks c ON c.id = chunks_fts.rowid "
      "WHERE chunks_fts MATCH ?1 "
      "ORDER BY rank LIMIT ?2;";
  if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
    // Fallback: if MATCH parse fails, return empty.
    return out;
  }
  bind_text(stmt, 1, query);
  sqlite3_bind_int(stmt, 2, limit);
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    SearchHit h;
    h.path = column_text(stmt, 0);
    h.snippet = column_text(stmt, 1);
    if (h.snippet.size() > 240) {
      h.snippet = h.snippet.substr(0, 237) + "...";
    }
    h.page = sqlite3_column_int(stmt, 2);
    h.chunk_index = sqlite3_column_int(stmt, 3);
    const double bm25 = sqlite3_column_double(stmt, 4);
    h.score = -bm25;  // higher is better for callers
    h.source = "keyword";
    out.push_back(std::move(h));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::vector<IndexedChunk> Database::load_embedded_chunks() const {
  std::vector<IndexedChunk> out;
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT id, path, chunk_index, text, page, embedding FROM chunks "
                         "WHERE embedding IS NOT NULL;",
                         -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    IndexedChunk c;
    c.id = sqlite3_column_int64(stmt, 0);
    c.path = column_text(stmt, 1);
    c.chunk_index = sqlite3_column_int(stmt, 2);
    c.text = column_text(stmt, 3);
    c.page = sqlite3_column_int(stmt, 4);
    const void* blob = sqlite3_column_blob(stmt, 5);
    const int bytes = sqlite3_column_bytes(stmt, 5);
    c.embedding = blob_to_floats(blob, bytes);
    out.push_back(std::move(c));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::vector<IndexedChunk> Database::load_all_chunks() const {
  std::vector<IndexedChunk> out;
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT id, path, chunk_index, text, page, embedding FROM chunks;",
                         -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    IndexedChunk c;
    c.id = sqlite3_column_int64(stmt, 0);
    c.path = column_text(stmt, 1);
    c.chunk_index = sqlite3_column_int(stmt, 2);
    c.text = column_text(stmt, 3);
    c.page = sqlite3_column_int(stmt, 4);
    const void* blob = sqlite3_column_blob(stmt, 5);
    const int bytes = sqlite3_column_bytes(stmt, 5);
    c.embedding = blob_to_floats(blob, bytes);
    out.push_back(std::move(c));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::optional<IndexedChunk> Database::get_chunk(std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT id, path, chunk_index, text, page, embedding FROM chunks WHERE "
                         "id=?1;",
                         -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  sqlite3_bind_int64(stmt, 1, id);
  std::optional<IndexedChunk> out;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    IndexedChunk c;
    c.id = sqlite3_column_int64(stmt, 0);
    c.path = column_text(stmt, 1);
    c.chunk_index = sqlite3_column_int(stmt, 2);
    c.text = column_text(stmt, 3);
    c.page = sqlite3_column_int(stmt, 4);
    const void* blob = sqlite3_column_blob(stmt, 5);
    const int bytes = sqlite3_column_bytes(stmt, 5);
    c.embedding = blob_to_floats(blob, bytes);
    out = std::move(c);
  }
  sqlite3_finalize(stmt);
  return out;
}

}  // namespace sift
