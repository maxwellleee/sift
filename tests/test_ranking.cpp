#include <gtest/gtest.h>

#include "sift/ranking.hpp"

TEST(Ranking, RrfPrefersConsensus) {
  sift::SearchHit a{"/a", "a", 1.0, 0, 0, "keyword"};
  sift::SearchHit b{"/b", "b", 0.9, 0, 0, "keyword"};
  sift::SearchHit c{"/c", "c", 0.8, 0, 0, "keyword"};

  // Keyword: a, b, c. Semantic: b, a, c → b should win via RRF.
  auto fused = sift::rrf_fuse({{a, b, c}, {b, a, c}}, 60, 3);
  ASSERT_FALSE(fused.empty());
  EXPECT_EQ(fused[0].path, "/b");
  EXPECT_EQ(fused[0].source, "hybrid");
}

TEST(Ranking, RrfRespectsLimit) {
  std::vector<sift::SearchHit> list;
  for (int i = 0; i < 20; ++i) {
    list.push_back(sift::SearchHit{"/p" + std::to_string(i), "x", 1.0, 0, i, "k"});
  }
  auto fused = sift::rrf_fuse({list}, 60, 5);
  EXPECT_EQ(fused.size(), 5u);
}
