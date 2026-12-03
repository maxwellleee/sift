#include <gtest/gtest.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "sift/change_detection.hpp"

TEST(ChangeDetection, AddedModifiedUnchangedDeleted) {
  sift::FileMeta a{"/a", 1, 10, "h1"};
  sift::FileMeta b{"/b", 1, 10, "h2"};
  sift::FileMeta b2{"/b", 2, 11, "h2-changed"};
  sift::FileMeta c{"/c", 1, 10, "h3"};

  std::unordered_map<std::string, sift::FileMeta> prev = {{"/a", a}, {"/b", b}, {"/c", c}};
  std::vector<sift::FileMeta> scanned = {a, b2, {"/d", 1, 1, "h4"}};

  auto changes = sift::detect_changes(scanned, prev);
  int added = 0, modified = 0, unchanged = 0, deleted = 0;
  for (const auto& ch : changes) {
    switch (ch.kind) {
      case sift::ChangeKind::Added:
        ++added;
        break;
      case sift::ChangeKind::Modified:
        ++modified;
        break;
      case sift::ChangeKind::Unchanged:
        ++unchanged;
        break;
      case sift::ChangeKind::Deleted:
        ++deleted;
        break;
    }
  }
  EXPECT_EQ(added, 1);
  EXPECT_EQ(modified, 1);
  EXPECT_EQ(unchanged, 1);
  EXPECT_EQ(deleted, 1);
}

TEST(ChangeDetection, HashMatchSkipsEvenIfMtimeDiffers) {
  sift::FileMeta prev{"/a", 1, 10, "same"};
  sift::FileMeta cur{"/a", 999, 10, "same"};
  EXPECT_FALSE(sift::needs_reindex(cur, &prev));
}
