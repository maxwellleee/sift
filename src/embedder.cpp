#include "sift/embedder.hpp"

#include <curl/curl.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace sift {
namespace {

std::size_t write_cb(char* ptr, std::size_t size, std::size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  out->append(ptr, size * nmemb);
  return size * nmemb;
}

std::optional<std::string> http_post(const std::string& url, const std::string& body) {
  CURL* curl = curl_easy_init();
  if (!curl) {
    return std::nullopt;
  }
  std::string response;
  struct curl_slist* headers = nullptr;
  headers = curl_slist_append(headers, "Content-Type: application/json");
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 2L);
  const CURLcode rc = curl_easy_perform(curl);
  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);
  if (rc != CURLE_OK || http_code < 200 || http_code >= 300) {
    return std::nullopt;
  }
  return response;
}

std::optional<std::string> http_get(const std::string& url) {
  CURL* curl = curl_easy_init();
  if (!curl) {
    return std::nullopt;
  }
  std::string response;
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 3L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 1L);
  const CURLcode rc = curl_easy_perform(curl);
  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
  curl_easy_cleanup(curl);
  if (rc != CURLE_OK || http_code < 200 || http_code >= 300) {
    return std::nullopt;
  }
  return response;
}

}  // namespace

Embedder::Embedder(std::string base_url, std::string model)
    : base_url_(std::move(base_url)), model_(std::move(model)) {}

bool Embedder::available() const {
  auto resp = http_get(base_url_ + "/api/tags");
  return resp.has_value();
}

std::optional<Embedding> Embedder::embed(const std::string& text) const {
  nlohmann::json req = {{"model", model_}, {"prompt", text}};
  auto resp = http_post(base_url_ + "/api/embeddings", req.dump());
  if (!resp) {
    return std::nullopt;
  }
  try {
    auto j = nlohmann::json::parse(*resp);
    if (!j.contains("embedding") || !j["embedding"].is_array()) {
      return std::nullopt;
    }
    Embedding e;
    e.values.reserve(j["embedding"].size());
    for (const auto& v : j["embedding"]) {
      e.values.push_back(v.get<float>());
    }
    if (!e.values.empty()) {
      dims_ = static_cast<int>(e.values.size());
    }
    return e;
  } catch (...) {
    return std::nullopt;
  }
}

std::vector<std::optional<Embedding>> Embedder::embed_batch(
    const std::vector<std::string>& texts) const {
  std::vector<std::optional<Embedding>> out;
  out.reserve(texts.size());
  for (const auto& t : texts) {
    out.push_back(embed(t));
  }
  return out;
}

double cosine_similarity(const std::vector<float>& a, const std::vector<float>& b) {
  if (a.empty() || a.size() != b.size()) {
    return 0.0;
  }
  double dot = 0.0;
  double na = 0.0;
  double nb = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    dot += static_cast<double>(a[i]) * static_cast<double>(b[i]);
    na += static_cast<double>(a[i]) * static_cast<double>(a[i]);
    nb += static_cast<double>(b[i]) * static_cast<double>(b[i]);
  }
  if (na <= 0.0 || nb <= 0.0) {
    return 0.0;
  }
  return dot / (std::sqrt(na) * std::sqrt(nb));
}

}  // namespace sift
