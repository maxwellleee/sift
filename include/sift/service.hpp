#pragma once

#include <string>
#include <vector>

#include "sift/config.hpp"
#include "sift/types.hpp"

namespace sift {

// High-level helpers used by the CLI (can talk to a running server or local DB).
std::string http_get(const std::string& url);
std::string http_post_json(const std::string& url, const std::string& body);

bool ping_server(const Config& cfg);
IndexStats fetch_status(const Config& cfg);
std::vector<SearchHit> fetch_search(const Config& cfg, const std::string& query, int limit = 10,
                                    const std::string& mode = "hybrid");
bool add_folder_remote(const Config& cfg, const std::string& path);
bool reindex_remote(const Config& cfg);

}  // namespace sift
