#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "sift/hash.hpp"

TEST(Hash, Sha256KnownVector) {
  // echo -n "abc" | sha256sum
  EXPECT_EQ(sift::sha256_hex("abc"),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(Hash, FileMatchesString) {
  const auto path = std::filesystem::temp_directory_path() / "sift_hash_test.txt";
  {
    std::ofstream out(path);
    out << "abc";
  }
  EXPECT_EQ(sift::sha256_file(path), sift::sha256_hex("abc"));
  std::filesystem::remove(path);
}
