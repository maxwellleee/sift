#include "sift/server.hpp"

#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>
#include <utility>

#include "httplib.h"

namespace sift {

namespace {

nlohmann::json hits_to_json(const std::vector<SearchHit>& hits) {
  nlohmann::json arr = nlohmann::json::array();
  for (const auto& h : hits) {
    arr.push_back({{"path", h.path},
                   {"snippet", h.snippet},
                   {"score", h.score},
                   {"page", h.page},
                   {"chunk_index", h.chunk_index},
                   {"source", h.source}});
  }
  return arr;
}

}  // namespace

SiftServer::SiftServer(Config cfg) : cfg_(std::move(cfg)) {
  std::filesystem::create_directories(cfg_.data_dir);
  db_ = std::make_unique<Database>(cfg_.db_path.string());
  embedder_ = std::make_unique<Embedder>(cfg_.ollama_url, cfg_.embed_model);
  search_ = std::make_unique<SearchEngine>(*db_, *embedder_);
  PipelineConfig pcfg;
  pcfg.num_workers = cfg_.workers;
  pipeline_ = std::make_unique<IndexPipeline>(*db_, *embedder_, pcfg);
  watcher_ = std::make_unique<FolderWatcher>();
  search_->reload();
}

SiftServer::~SiftServer() {
  stop();
}

std::string SiftServer::base_url() const {
  return "http://" + cfg_.bind_host + ":" + std::to_string(cfg_.bind_port);
}

void SiftServer::start() {
  if (running_.exchange(true)) {
    return;
  }

  auto* svr = new httplib::Server();
  http_server_ = svr;

  svr->Get("/health", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(R"({"ok":true})", "application/json");
  });

  svr->Get("/status", [this](const httplib::Request&, httplib::Response& res) {
    auto st = db_->stats();
    st.ollama_available = embedder_->available();
    nlohmann::json j = {{"files", st.files},
                        {"chunks", st.chunks},
                        {"embedded_chunks", st.embedded_chunks},
                        {"ollama_available", st.ollama_available},
                        {"folders", st.folders},
                        {"embeddings_loaded", search_->embedding_count()}};
    res.set_content(j.dump(2), "application/json");
  });

  svr->Post("/search", [this](const httplib::Request& req, httplib::Response& res) {
    try {
      auto j = nlohmann::json::parse(req.body.empty() ? "{}" : req.body);
      const std::string query = j.value("query", "");
      const int limit = j.value("limit", 10);
      const std::string mode = j.value("mode", "hybrid");
      auto hits = search_->search(query, limit, mode);
      nlohmann::json out = {{"results", hits_to_json(hits)}};
      res.set_content(out.dump(2), "application/json");
    } catch (const std::exception& e) {
      res.status = 400;
      res.set_content(nlohmann::json({{"error", e.what()}}).dump(), "application/json");
    }
  });

  svr->Post("/add-folder", [this](const httplib::Request& req, httplib::Response& res) {
    try {
      auto j = nlohmann::json::parse(req.body.empty() ? "{}" : req.body);
      const std::string path = j.value("path", "");
      if (path.empty()) {
        res.status = 400;
        res.set_content(R"({"error":"path required"})", "application/json");
        return;
      }
      const auto abs = std::filesystem::absolute(path).string();
      auto stats = pipeline_->index_folder(abs);
      search_->reload();
      watcher_->add_folder(abs);
      nlohmann::json out = {{"ok", true},
                            {"path", abs},
                            {"files_indexed", stats.files_indexed},
                            {"chunks_written", stats.chunks_written},
                            {"seconds", stats.seconds}};
      res.set_content(out.dump(2), "application/json");
    } catch (const std::exception& e) {
      res.status = 500;
      res.set_content(nlohmann::json({{"error", e.what()}}).dump(), "application/json");
    }
  });

  svr->Post("/reindex", [this](const httplib::Request&, httplib::Response& res) {
    try {
      auto stats = pipeline_->index_all();
      search_->reload();
      nlohmann::json out = {{"ok", true},
                            {"files_indexed", stats.files_indexed},
                            {"chunks_written", stats.chunks_written},
                            {"seconds", stats.seconds}};
      res.set_content(out.dump(2), "application/json");
    } catch (const std::exception& e) {
      res.status = 500;
      res.set_content(nlohmann::json({{"error", e.what()}}).dump(), "application/json");
    }
  });

  svr->Get("/snippet", [this](const httplib::Request& req, httplib::Response& res) {
    if (!req.has_param("path")) {
      res.status = 400;
      res.set_content(R"({"error":"path required"})", "application/json");
      return;
    }
    const std::string path = req.get_param_value("path");
    int chunk_index = 0;
    if (req.has_param("chunk_index")) {
      chunk_index = std::stoi(req.get_param_value("chunk_index"));
    }
    auto chunks = db_->load_all_chunks();
    for (const auto& c : chunks) {
      if (c.path == path && c.chunk_index == chunk_index) {
        nlohmann::json j = {
            {"path", c.path}, {"chunk_index", c.chunk_index}, {"page", c.page}, {"text", c.text}};
        res.set_content(j.dump(2), "application/json");
        return;
      }
    }
    res.status = 404;
    res.set_content(R"({"error":"not found"})", "application/json");
  });

  for (const auto& f : db_->list_folders()) {
    watcher_->add_folder(f);
  }
  watcher_->start([this](const std::string&) {
    try {
      pipeline_->index_all();
      search_->reload();
    } catch (const std::exception& e) {
      std::cerr << "watcher reindex error: " << e.what() << "\n";
    }
  });

  http_thread_ = std::thread([this, svr] {
    std::cout << "Sift listening on " << base_url() << "\n";
    if (!svr->listen(cfg_.bind_host, cfg_.bind_port)) {
      std::cerr << "failed to bind " << base_url() << "\n";
      running_ = false;
    }
  });
}

void SiftServer::stop() {
  if (!running_.exchange(false)) {
    // Still clean up if partially started
  }
  if (watcher_) {
    watcher_->stop();
  }
  if (http_server_) {
    auto* svr = static_cast<httplib::Server*>(http_server_);
    svr->stop();
  }
  if (http_thread_.joinable()) {
    http_thread_.join();
  }
  if (http_server_) {
    delete static_cast<httplib::Server*>(http_server_);
    http_server_ = nullptr;
  }
}

}  // namespace sift
