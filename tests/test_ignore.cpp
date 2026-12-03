#include <gtest/gtest.h>

#include "sift/ignore.hpp"

TEST(Ignore, SkipsGitAndNodeModules) {
  EXPECT_TRUE(sift::should_ignore_path("/home/me/proj/.git/config"));
  EXPECT_TRUE(sift::should_ignore_path("/home/me/proj/node_modules/pkg/index.js"));
  EXPECT_TRUE(sift::should_ignore_path("/home/me/proj/build/out.o"));
  EXPECT_FALSE(sift::should_ignore_path("/home/me/proj/src/main.cpp"));
}

TEST(Ignore, IndexableExtensions) {
  EXPECT_TRUE(sift::is_indexable_extension("/a/notes.md"));
  EXPECT_TRUE(sift::is_indexable_extension("/a/paper.pdf"));
  EXPECT_TRUE(sift::is_indexable_extension("/a/main.cpp"));
  EXPECT_FALSE(sift::is_indexable_extension("/a/photo.png"));
  EXPECT_FALSE(sift::is_indexable_extension("/a/bin.o"));
}
