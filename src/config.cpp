#include "sift/config.hpp"

#include <cstdlib>

namespace sift {

std::filesystem::path default_data_dir() {
  if (const char* home = std::getenv("HOME")) {
    return std::filesystem::path(home) / ".sift";
  }
  return std::filesystem::path(".sift");
}

Config Config::defaults() {
  Config c;
  c.data_dir = default_data_dir();
  c.db_path = c.data_dir / "index.db";
  return c;
}

Config Config::from_env() {
  Config c = defaults();
  if (const char* p = std::getenv("SIFT_DATA_DIR")) {
    c.data_dir = p;
    c.db_path = c.data_dir / "index.db";
  }
  if (const char* p = std::getenv("SIFT_DB")) {
    c.db_path = p;
  }
  if (const char* p = std::getenv("SIFT_HOST")) {
    c.bind_host = p;
  }
  if (const char* p = std::getenv("SIFT_PORT")) {
    c.bind_port = std::atoi(p);
  }
  if (const char* p = std::getenv("SIFT_OLLAMA_URL")) {
    c.ollama_url = p;
  }
  if (const char* p = std::getenv("SIFT_EMBED_MODEL")) {
    c.embed_model = p;
  }
  if (const char* p = std::getenv("SIFT_WORKERS")) {
    c.workers = static_cast<std::size_t>(std::atoi(p));
  }
  return c;
}

}  // namespace sift
