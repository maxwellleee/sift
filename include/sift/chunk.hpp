#pragma once

#include <cstddef>
#include <vector>

#include "sift/types.hpp"

namespace sift {

std::vector<Chunk> chunk_text(const ExtractedText& extracted,
                              std::size_t chunk_chars = kDefaultChunkChars,
                              std::size_t overlap = kDefaultChunkOverlap);

}  // namespace sift
