#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "sift/bounded_queue.hpp"

TEST(BoundedQueue, PushPopOrder) {
  sift::BoundedQueue<int> q(2);
  EXPECT_TRUE(q.push(1));
  EXPECT_TRUE(q.push(2));
  EXPECT_EQ(q.size(), 2u);
  auto a = q.pop();
  auto b = q.pop();
  ASSERT_TRUE(a.has_value());
  ASSERT_TRUE(b.has_value());
  EXPECT_EQ(*a, 1);
  EXPECT_EQ(*b, 2);
}

TEST(BoundedQueue, CloseUnblocksWaiters) {
  sift::BoundedQueue<int> q(1);
  std::atomic<bool> started{false};
  std::thread t([&] {
    started = true;
    auto v = q.pop();
    EXPECT_FALSE(v.has_value());
  });
  while (!started) {
    std::this_thread::yield();
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  q.close();
  t.join();
}

TEST(BoundedQueue, Backpressure) {
  sift::BoundedQueue<int> q(1);
  EXPECT_TRUE(q.push(1));
  std::atomic<bool> pushed{false};
  std::thread t([&] {
    EXPECT_TRUE(q.push(2));
    pushed = true;
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  EXPECT_FALSE(pushed.load());
  auto v = q.pop();
  ASSERT_TRUE(v);
  EXPECT_EQ(*v, 1);
  t.join();
  EXPECT_TRUE(pushed.load());
}
