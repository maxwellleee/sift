#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "sift/config.hpp"
#include "sift/database.hpp"
#include "sift/embedder.hpp"
#include "sift/pipeline.hpp"
#include "sift/search.hpp"
#include "sift/server.hpp"
#include "sift/service.hpp"

namespace {

void print_usage() {
  std::cout <<
      R"(Sift — private local semantic + keyword search

Usage:
  sift serve [--host HOST] [--port PORT] [--data DIR] [--workers N]
  sift add-folder <path>
  sift search <query> [--limit N] [--mode hybrid|keyword|semantic]
  sift status
  sift reindex
  sift index <path>          # one-shot local index without daemon (writes to data dir)

Environment:
  SIFT_DATA_DIR  SIFT_HOST  SIFT_PORT  SIFT_OLLAMA_URL  SIFT_EMBED_MODEL  SIFT_WORKERS
)";
}

void print_hits(const std::vector<sift::SearchHit>& hits) {
  if (hits.empty()) {
    std::cout << "(no results)\n";
    return;
  }
  int i = 1;
  for (const auto& h : hits) {
    std::cout << i++ << ". " << h.path;
    if (h.page > 0) {
      std::cout << "  (page " << h.page << ")";
    }
    std::cout << "  score=" << h.score << "  [" << h.source << "]\n";
    std::cout << "   " << h.snippet << "\n\n";
  }
}

std::string arg_value(const std::vector<std::string>& args, const std::string& key,
                      const std::string& def = {}) {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == key) {
      return args[i + 1];
    }
  }
  return def;
}

bool has_flag(const std::vector<std::string>& args, const std::string& key) {
  for (const auto& a : args) {
    if (a == key) {
      return true;
    }
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string> args;
  for (int i = 1; i < argc; ++i) {
    args.emplace_back(argv[i]);
  }
  if (args.empty() || args[0] == "-h" || args[0] == "--help") {
    print_usage();
    return args.empty() ? 1 : 0;
  }

  sift::Config cfg = sift::Config::from_env();
  if (auto v = arg_value(args, "--host"); !v.empty()) {
    cfg.bind_host = v;
  }
  if (auto v = arg_value(args, "--port"); !v.empty()) {
    cfg.bind_port = std::stoi(v);
  }
  if (auto v = arg_value(args, "--data"); !v.empty()) {
    cfg.data_dir = v;
    cfg.db_path = cfg.data_dir / "index.db";
  }
  if (auto v = arg_value(args, "--workers"); !v.empty()) {
    cfg.workers = static_cast<std::size_t>(std::stoul(v));
  }

  const std::string cmd = args[0];

  if (cmd == "serve") {
    std::filesystem::create_directories(cfg.data_dir);
    sift::SiftServer server(cfg);
    server.start();
    while (server.running()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return 0;
  }

  if (cmd == "add-folder") {
    if (args.size() < 2) {
      std::cerr << "add-folder requires a path\n";
      return 1;
    }
    const std::string path = std::filesystem::absolute(args[1]).string();
    if (sift::ping_server(cfg)) {
      if (!sift::add_folder_remote(cfg, path)) {
        std::cerr << "failed to add folder via server\n";
        return 1;
      }
      std::cout << "Indexed " << path << " via " << cfg.bind_host << ":" << cfg.bind_port << "\n";
      return 0;
    }
    // Offline one-shot
    std::filesystem::create_directories(cfg.data_dir);
    sift::Database db(cfg.db_path.string());
    sift::Embedder emb(cfg.ollama_url, cfg.embed_model);
    sift::PipelineConfig pcfg;
    pcfg.num_workers = cfg.workers;
    sift::IndexPipeline pipe(db, emb, pcfg);
    auto st = pipe.index_folder(path);
    std::cout << "Indexed " << st.files_indexed << " files, " << st.chunks_written << " chunks in "
              << st.seconds << "s\n";
    return 0;
  }

  if (cmd == "index") {
    if (args.size() < 2) {
      std::cerr << "index requires a path\n";
      return 1;
    }
    const std::string path = std::filesystem::absolute(args[1]).string();
    std::filesystem::create_directories(cfg.data_dir);
    sift::Database db(cfg.db_path.string());
    sift::Embedder emb(cfg.ollama_url, cfg.embed_model);
    sift::PipelineConfig pcfg;
    pcfg.num_workers = cfg.workers;
    pcfg.embed = !has_flag(args, "--no-embed");
    sift::IndexPipeline pipe(db, emb, pcfg);
    auto st = pipe.index_folder(path);
    std::cout << "files_seen=" << st.files_seen << " indexed=" << st.files_indexed
              << " skipped=" << st.files_skipped << " deleted=" << st.files_deleted
              << " chunks=" << st.chunks_written << " seconds=" << st.seconds << "\n";
    return 0;
  }

  if (cmd == "search") {
    if (args.size() < 2) {
      std::cerr << "search requires a query\n";
      return 1;
    }
    // Collect query tokens until next flag.
    std::string query;
    for (std::size_t i = 1; i < args.size(); ++i) {
      if (args[i].rfind("--", 0) == 0) {
        break;
      }
      if (!query.empty()) {
        query.push_back(' ');
      }
      query += args[i];
    }
    const int limit = std::stoi(arg_value(args, "--limit", "10"));
    const std::string mode = arg_value(args, "--mode", "hybrid");

    if (sift::ping_server(cfg)) {
      print_hits(sift::fetch_search(cfg, query, limit, mode));
      return 0;
    }
    std::filesystem::create_directories(cfg.data_dir);
    sift::Database db(cfg.db_path.string());
    sift::Embedder emb(cfg.ollama_url, cfg.embed_model);
    sift::SearchEngine engine(db, emb);
    engine.reload();
    print_hits(engine.search(query, limit, mode));
    return 0;
  }

  if (cmd == "status") {
    if (sift::ping_server(cfg)) {
      auto st = sift::fetch_status(cfg);
      std::cout << "server: up\nfiles: " << st.files << "\nchunks: " << st.chunks
                << "\nembedded: " << st.embedded_chunks
                << "\nollama: " << (st.ollama_available ? "yes" : "no") << "\nfolders:\n";
      for (const auto& f : st.folders) {
        std::cout << "  " << f << "\n";
      }
      return 0;
    }
    if (!std::filesystem::exists(cfg.db_path)) {
      std::cout << "server: down\nno local index at " << cfg.db_path << "\n";
      return 0;
    }
    sift::Database db(cfg.db_path.string());
    sift::Embedder emb(cfg.ollama_url, cfg.embed_model);
    auto st = db.stats();
    st.ollama_available = emb.available();
    std::cout << "server: down (local db)\nfiles: " << st.files << "\nchunks: " << st.chunks
              << "\nembedded: " << st.embedded_chunks
              << "\nollama: " << (st.ollama_available ? "yes" : "no") << "\nfolders:\n";
    for (const auto& f : st.folders) {
      std::cout << "  " << f << "\n";
    }
    return 0;
  }

  if (cmd == "reindex") {
    if (sift::ping_server(cfg)) {
      if (!sift::reindex_remote(cfg)) {
        std::cerr << "reindex failed\n";
        return 1;
      }
      std::cout << "reindex complete\n";
      return 0;
    }
    std::filesystem::create_directories(cfg.data_dir);
    sift::Database db(cfg.db_path.string());
    sift::Embedder emb(cfg.ollama_url, cfg.embed_model);
    sift::PipelineConfig pcfg;
    pcfg.num_workers = cfg.workers;
    sift::IndexPipeline pipe(db, emb, pcfg);
    auto st = pipe.index_all();
    std::cout << "indexed=" << st.files_indexed << " chunks=" << st.chunks_written
              << " seconds=" << st.seconds << "\n";
    return 0;
  }

  std::cerr << "unknown command: " << cmd << "\n";
  print_usage();
  return 1;
}
