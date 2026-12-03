#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "sift/config.hpp"
#include "sift/database.hpp"
#include "sift/embedder.hpp"
#include "sift/pipeline.hpp"
#include "sift/search.hpp"
#include "sift/watcher.hpp"

namespace sift {

class SiftServer {
 public:
  explicit SiftServer(Config cfg);
  ~SiftServer();

  void start();
  void stop();
  bool running() const { return running_.load(); }

  Database& db() { return *db_; }
  SearchEngine& search() { return *search_; }
  Embedder& embedder() { return *embedder_; }
  IndexPipeline& pipeline() { return *pipeline_; }

  std::string base_url() const;

 private:
  Config cfg_;
  std::unique_ptr<Database> db_;
  std::unique_ptr<Embedder> embedder_;
  std::unique_ptr<SearchEngine> search_;
  std::unique_ptr<IndexPipeline> pipeline_;
  std::unique_ptr<FolderWatcher> watcher_;
  std::atomic<bool> running_{false};
  std::thread http_thread_;
  void* http_server_ = nullptr;  // httplib::Server*
};

}  // namespace sift
