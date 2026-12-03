#include "sift/watcher.hpp"

#include <chrono>
#include <unordered_map>

#ifdef __APPLE__
#include <CoreServices/CoreServices.h>
#endif

namespace sift {

FolderWatcher::FolderWatcher() = default;

FolderWatcher::~FolderWatcher() {
  stop();
}

void FolderWatcher::add_folder(const std::filesystem::path& path) {
  folders_.push_back(path);
}

void FolderWatcher::start(Callback on_change) {
  if (running_.exchange(true)) {
    return;
  }
  callback_ = std::move(on_change);

#ifdef __APPLE__
  // FSEvents path for macOS — kept behind interface; polling still works as fallback.
  // Full FSEvents wiring requires linking CoreServices; polling remains the portable path.
#endif
  thread_ = std::thread([this] { poll_loop(); });
}

void FolderWatcher::stop() {
  if (!running_.exchange(false)) {
    return;
  }
  if (thread_.joinable()) {
    thread_.join();
  }
}

void FolderWatcher::poll_loop() {
  // Simple mtime snapshot poll — good enough for Linux CI and as FSEvents fallback.
  std::unordered_map<std::string, std::filesystem::file_time_type> last;
  namespace fs = std::filesystem;
  while (running_.load()) {
    for (const auto& root : folders_) {
      std::error_code ec;
      if (!fs::exists(root, ec)) {
        continue;
      }
      for (fs::recursive_directory_iterator
               it(root, fs::directory_options::skip_permission_denied, ec),
           end;
           it != end; it.increment(ec)) {
        if (ec) {
          ec.clear();
          continue;
        }
        if (!it->is_regular_file(ec)) {
          continue;
        }
        const auto p = it->path().string();
        const auto ft = it->last_write_time(ec);
        if (ec) {
          ec.clear();
          continue;
        }
        auto found = last.find(p);
        if (found == last.end()) {
          last.emplace(p, ft);
        } else if (found->second != ft) {
          found->second = ft;
          if (callback_) {
            callback_(p);
          }
        }
      }
    }
    for (int i = 0; i < poll_ms_ / 50 && running_.load(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }
}

}  // namespace sift
