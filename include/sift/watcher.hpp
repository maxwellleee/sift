#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace sift {

// Cross-platform folder watcher interface.
// macOS: FSEvents behind #ifdef __APPLE__
// Linux/CI: polling fallback
class FolderWatcher {
 public:
  using Callback = std::function<void(const std::string& path)>;

  FolderWatcher();
  ~FolderWatcher();

  void add_folder(const std::filesystem::path& path);
  void start(Callback on_change);
  void stop();

 private:
  void poll_loop();

  std::vector<std::filesystem::path> folders_;
  Callback callback_;
  std::atomic<bool> running_{false};
  std::thread thread_;
  int poll_ms_ = 2000;

#ifdef __APPLE__
  void* stream_ = nullptr;  // FSEventStreamRef
#endif
};

}  // namespace sift
