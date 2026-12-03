#include "sift/extract.hpp"

#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-page.h>

#include <cctype>
#include <fstream>
#include <memory>
#include <sstream>

namespace sift {
namespace {

std::optional<std::string> read_text_file(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) {
    return std::nullopt;
  }
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

std::optional<std::string> extract_pdf(const std::filesystem::path& path) {
  auto doc = poppler::document::load_from_file(path.string());
  if (!doc || doc->is_locked()) {
    return std::nullopt;
  }
  std::ostringstream oss;
  const int n = doc->pages();
  for (int i = 0; i < n; ++i) {
    std::unique_ptr<poppler::page> page(doc->create_page(i));
    if (!page) {
      continue;
    }
    oss << "---page " << (i + 1) << "---\n";
    const auto bytes = page->text().to_utf8();
    oss.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    oss << "\n";
  }
  return oss.str();
}

}  // namespace

std::optional<ExtractedText> extract_text(const std::filesystem::path& path) {
  ExtractedText out;
  out.path = path.string();
  const auto ext = path.extension().string();
  std::string lower_ext = ext;
  for (char& c : lower_ext) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }

  if (lower_ext == ".pdf") {
    auto text = extract_pdf(path);
    if (!text) {
      return std::nullopt;
    }
    out.text = std::move(*text);
    out.from_pdf = true;
    return out;
  }

  auto text = read_text_file(path);
  if (!text) {
    return std::nullopt;
  }
  out.text = std::move(*text);
  return out;
}

}  // namespace sift
