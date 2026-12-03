#include <gtest/gtest.h>

#include "sift/chunk.hpp"

TEST(Chunk, SplitsLongText) {
  sift::ExtractedText t;
  t.path = "/note.md";
  t.text = std::string(2500, 'a');
  for (std::size_t i = 400; i < t.text.size(); i += 400) {
    t.text[i] = ' ';
  }
  auto chunks = sift::chunk_text(t, 500, 50);
  EXPECT_GT(chunks.size(), 3u);
  for (std::size_t i = 0; i < chunks.size(); ++i) {
    EXPECT_EQ(chunks[i].chunk_index, static_cast<int>(i));
    EXPECT_FALSE(chunks[i].text.empty());
  }
}

TEST(Chunk, TracksPdfPages) {
  sift::ExtractedText t;
  t.path = "/x.pdf";
  t.from_pdf = true;
  t.text = "---page 1---\nhello world\n---page 2---\nsecond page content here\n";
  auto chunks = sift::chunk_text(t, 80, 10);
  ASSERT_FALSE(chunks.empty());
  EXPECT_GE(chunks.front().page, 1);
}
