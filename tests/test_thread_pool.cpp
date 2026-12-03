#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <vector>

#include "sift/thread_pool.hpp"

TEST(ThreadPool, RunsJobs) {
  sift::ThreadPool pool(4);
  std::atomic<int> sum{0};
  std::vector<std::future<void>> futs;
  for (int i = 0; i < 100; ++i) {
    futs.push_back(pool.submit([&sum] { sum.fetch_add(1); }));
  }
  for (auto& f : futs) {
    f.get();
  }
  EXPECT_EQ(sum.load(), 100);
}

TEST(ThreadPool, ReturnsValues) {
  sift::ThreadPool pool(2);
  auto f = pool.submit([] { return 42; });
  EXPECT_EQ(f.get(), 42);
}

TEST(ThreadPool, RejectsZero) {
  EXPECT_THROW(sift::ThreadPool{0}, std::invalid_argument);
}
