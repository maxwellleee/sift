#pragma once

#include <filesystem>
#include <string>

namespace sift {

struct Config {
  std::filesystem::path data_dir;
  std::filesystem::path db_path;
  std::string bind_host = "127.0.0.1";
  int bind_port = 7438;
  std::string ollama_url = "http://127.0.0.1:11434";
  std::string embed_model = "nomic-embed-text";
  std::size_t workers = 4;

  static Config defaults();
  static Config from_env();
};

std::filesystem::path default_data_dir();

}  // namespace sift
