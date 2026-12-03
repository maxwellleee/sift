#pragma once

#include <filesystem>
#include <optional>

#include "sift/types.hpp"

namespace sift {

// Extract plain text from markdown/text/code/PDF. Returns nullopt on failure.
std::optional<ExtractedText> extract_text(const std::filesystem::path& path);

}  // namespace sift
