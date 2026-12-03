// Custom arena allocator notes
// Bump allocation is fast for ephemeral objects with identical lifetime.
// Fragmentation appears when objects have mixed sizes and long lifetimes.
// A free-list recycles blocks; compaction is harder without a moving GC.
#include <cstddef>
#include <vector>

struct Arena {
  std::vector<char> buf;
  std::size_t off = 0;
  void* alloc(std::size_t n) {
    if (off + n > buf.size()) return nullptr;
    void* p = buf.data() + off;
    off += n;
    return p;
  }
};
