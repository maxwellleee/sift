#include <gtest/gtest.h>

#include <filesystem>

#include "sift/database.hpp"
#include "sift/embedder.hpp"
#include "sift/ranking.hpp"
#include "sift/search.hpp"

TEST(SearchIntegration, KeywordSearchFindsChunk) {
  const auto dir = std::filesystem::temp_directory_path() / "sift_test_db";
  std::filesystem::create_directories(dir);
  const auto db_path = (dir / "t.db").string();
  std::filesystem::remove(db_path);

  sift::Database db(db_path);
  sift::FileMeta meta;
  meta.path = "/tmp/notes/vector_spaces.md";
  meta.mtime_ns = 1;
  meta.size = 10;
  meta.content_hash = "abc";

  sift::Chunk c;
  c.path = meta.path;
  c.chunk_index = 0;
  c.text = "Linear algebra covers eigenvalues and orthonormal bases.";
  c.page = 0;

  std::vector<std::optional<sift::Embedding>> emb(1);
  db.write_file_chunks(meta, {c}, emb);

  auto hits = db.keyword_search("eigenvalues", 5);
  ASSERT_FALSE(hits.empty());
  EXPECT_EQ(hits[0].path, meta.path);

  std::filesystem::remove_all(dir);
}
