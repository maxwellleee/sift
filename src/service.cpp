#include "sift/service.hpp"

#include <curl/curl.h>

#include <nlohmann/json.hpp>

namespace sift {
namespace {

std::size_t write_cb(char* ptr, std::size_t size, std::size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  out->append(ptr, size * nmemb);
  return size * nmemb;
}

}  // namespace

std::string http_get(const std::string& url) {
  CURL* curl = curl_easy_init();
  if (!curl) {
    return {};
  }
  std::string response;
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 2L);
  const CURLcode rc = curl_easy_perform(curl);
  long code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
  curl_easy_cleanup(curl);
  if (rc != CURLE_OK || code < 200 || code >= 300) {
    return {};
  }
  return response;
}

std::string http_post_json(const std::string& url, const std::string& body) {
  CURL* curl = curl_easy_init();
  if (!curl) {
    return {};
  }
  std::string response;
  struct curl_slist* headers = nullptr;
  headers = curl_slist_append(headers, "Content-Type: application/json");
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 2L);
  const CURLcode rc = curl_easy_perform(curl);
  long code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);
  if (rc != CURLE_OK || code < 200 || code >= 300) {
    return {};
  }
  return response;
}

bool ping_server(const Config& cfg) {
  const auto url = "http://" + cfg.bind_host + ":" + std::to_string(cfg.bind_port) + "/health";
  return !http_get(url).empty();
}

IndexStats fetch_status(const Config& cfg) {
  IndexStats s;
  const auto url = "http://" + cfg.bind_host + ":" + std::to_string(cfg.bind_port) + "/status";
  const auto body = http_get(url);
  if (body.empty()) {
    return s;
  }
  try {
    auto j = nlohmann::json::parse(body);
    s.files = j.value("files", 0);
    s.chunks = j.value("chunks", 0);
    s.embedded_chunks = j.value("embedded_chunks", 0);
    s.ollama_available = j.value("ollama_available", false);
    if (j.contains("folders")) {
      for (const auto& f : j["folders"]) {
        s.folders.push_back(f.get<std::string>());
      }
    }
  } catch (...) {
  }
  return s;
}

std::vector<SearchHit> fetch_search(const Config& cfg, const std::string& query, int limit,
                                    const std::string& mode) {
  nlohmann::json req = {{"query", query}, {"limit", limit}, {"mode", mode}};
  const auto url = "http://" + cfg.bind_host + ":" + std::to_string(cfg.bind_port) + "/search";
  const auto body = http_post_json(url, req.dump());
  std::vector<SearchHit> hits;
  if (body.empty()) {
    return hits;
  }
  try {
    auto j = nlohmann::json::parse(body);
    for (const auto& item : j.at("results")) {
      SearchHit h;
      h.path = item.value("path", "");
      h.snippet = item.value("snippet", "");
      h.score = item.value("score", 0.0);
      h.page = item.value("page", 0);
      h.chunk_index = item.value("chunk_index", 0);
      h.source = item.value("source", "");
      hits.push_back(std::move(h));
    }
  } catch (...) {
  }
  return hits;
}

bool add_folder_remote(const Config& cfg, const std::string& path) {
  nlohmann::json req = {{"path", path}};
  const auto url = "http://" + cfg.bind_host + ":" + std::to_string(cfg.bind_port) + "/add-folder";
  return !http_post_json(url, req.dump()).empty();
}

bool reindex_remote(const Config& cfg) {
  const auto url = "http://" + cfg.bind_host + ":" + std::to_string(cfg.bind_port) + "/reindex";
  return !http_post_json(url, "{}").empty();
}

}  // namespace sift
