#include "sift/chunk.hpp"

#include <cctype>
#include <regex>

namespace sift {
namespace {

int page_for_offset(const std::string& text, std::size_t offset, bool from_pdf) {
  if (!from_pdf) {
    return 0;
  }
  static const std::regex kPage(R"(---page\s+(\d+)---)");
  int page = 0;
  // Include markers that begin at `offset` (e.g. chunk starts on "---page 1---").
  const std::size_t end_pos = std::min(text.size(), offset + 32);
  auto begin = std::sregex_iterator(text.begin(),
                                    text.begin() + static_cast<std::ptrdiff_t>(end_pos), kPage);
  auto end = std::sregex_iterator();
  for (auto it = begin; it != end; ++it) {
    if (static_cast<std::size_t>(it->position()) <= offset) {
      page = std::stoi((*it)[1].str());
    }
  }
  return page;
}

std::size_t find_break(const std::string& text, std::size_t start, std::size_t soft_end) {
  if (soft_end >= text.size()) {
    return text.size();
  }
  // Prefer paragraph, then sentence, then whitespace near soft_end.
  std::size_t window_start = start + (soft_end - start) / 2;
  for (std::size_t i = soft_end; i > window_start; --i) {
    if (text[i - 1] == '\n' && i < text.size() && text[i] == '\n') {
      return i;
    }
  }
  for (std::size_t i = soft_end; i > window_start; --i) {
    if (text[i - 1] == '.' || text[i - 1] == '!' || text[i - 1] == '?') {
      if (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
        return i;
      }
    }
  }
  for (std::size_t i = soft_end; i > window_start; --i) {
    if (std::isspace(static_cast<unsigned char>(text[i - 1]))) {
      return i;
    }
  }
  return soft_end;
}

}  // namespace

std::vector<Chunk> chunk_text(const ExtractedText& extracted, std::size_t chunk_chars,
                              std::size_t overlap) {
  std::vector<Chunk> chunks;
  const std::string& text = extracted.text;
  if (text.empty() || chunk_chars == 0) {
    return chunks;
  }
  if (overlap >= chunk_chars) {
    overlap = chunk_chars / 4;
  }

  std::size_t start = 0;
  int index = 0;
  while (start < text.size()) {
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
      ++start;
    }
    if (start >= text.size()) {
      break;
    }
    std::size_t soft_end = std::min(text.size(), start + chunk_chars);
    std::size_t end = find_break(text, start, soft_end);
    if (end <= start) {
      end = soft_end;
    }
    Chunk c;
    c.path = extracted.path;
    c.chunk_index = index++;
    c.text = text.substr(start, end - start);
    c.page = page_for_offset(text, start, extracted.from_pdf);
    if (!c.text.empty()) {
      chunks.push_back(std::move(c));
    }
    if (end >= text.size()) {
      break;
    }
    start = end > overlap ? end - overlap : end;
  }
  return chunks;
}

}  // namespace sift
