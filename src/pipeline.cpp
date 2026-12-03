#include "sift/pipeline.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <unordered_set>

#include "sift/change_detection.hpp"
#include "sift/chunk.hpp"
#include "sift/extract.hpp"
#include "sift/scanner.hpp"
#include "sift/thread_pool.hpp"

namespace sift {

IndexPipeline::IndexPipeline(Database& db, Embedder& embedder, PipelineConfig cfg)
    : db_(db), embedder_(embedder), cfg_(cfg) {}

PipelineStats IndexPipeline::index_folder(const std::string& folder) {
  using clock = std::chrono::steady_clock;
  const auto t0 = clock::now();

  db_.add_folder(folder);
  auto previous = db_.load_file_meta();
  // Restrict previous to files under this folder for delete detection within folder.
  std::unordered_map<std::string, FileMeta> prev_in_folder;
  for (const auto& [path, meta] : previous) {
    if (path.rfind(folder, 0) == 0) {
      prev_in_folder.emplace(path, meta);
    }
  }

  auto scanned = scan_folder(folder);
  auto changes = detect_changes(scanned, prev_in_folder);

  PipelineStats stats;
  stats.files_seen = static_cast<std::int64_t>(scanned.size());

  std::vector<FileMeta> to_index;
  for (const auto& ch : changes) {
    if (ch.kind == ChangeKind::Deleted) {
      db_.delete_file(ch.current.path);
      ++stats.files_deleted;
    } else if (ch.kind == ChangeKind::Added || ch.kind == ChangeKind::Modified) {
      to_index.push_back(ch.current);
    } else {
      ++stats.files_skipped;
    }
  }

  const bool can_embed = cfg_.embed && embedder_.available();
  const std::size_t workers = std::max<std::size_t>(1, cfg_.num_workers);

  // Producer-consumer: workers extract→chunk→embed; single DB writer via Database mutex.
  std::atomic<std::int64_t> indexed{0};
  std::atomic<std::int64_t> chunks_written{0};

  {
    ThreadPool pool(workers);
    std::vector<std::future<void>> futs;
    futs.reserve(to_index.size());
    for (const auto& meta : to_index) {
      futs.push_back(pool.submit([&, meta] {
        auto extracted = extract_text(meta.path);
        if (!extracted) {
          return;
        }
        auto chunks = chunk_text(*extracted, cfg_.chunk_chars, cfg_.chunk_overlap);
        std::vector<std::optional<Embedding>> embeddings;
        if (can_embed && !chunks.empty()) {
          std::vector<std::string> texts;
          texts.reserve(chunks.size());
          for (const auto& c : chunks) {
            texts.push_back(c.text);
          }
          embeddings = embedder_.embed_batch(texts);
        } else {
          embeddings.resize(chunks.size());
        }
        db_.write_file_chunks(meta, chunks, embeddings);
        indexed.fetch_add(1);
        chunks_written.fetch_add(static_cast<std::int64_t>(chunks.size()));
      }));
    }
    for (auto& f : futs) {
      f.get();
    }
  }

  stats.files_indexed = indexed.load();
  stats.chunks_written = chunks_written.load();
  stats.seconds = std::chrono::duration<double>(clock::now() - t0).count();
  return stats;
}

PipelineStats IndexPipeline::index_all() {
  PipelineStats total;
  for (const auto& folder : db_.list_folders()) {
    auto s = index_folder(folder);
    total.files_seen += s.files_seen;
    total.files_indexed += s.files_indexed;
    total.files_skipped += s.files_skipped;
    total.files_deleted += s.files_deleted;
    total.chunks_written += s.chunks_written;
    total.seconds += s.seconds;
  }
  return total;
}

}  // namespace sift
