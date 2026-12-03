# Sift — interview prep

Plain-language walkthroughs for defending the project.

## Elevator pitch (30s)

“Sift is a local search engine for my course notes and code. It indexes files into SQLite with keyword search, embeds chunks with a local Ollama model, and merges the two rankings so I can ask natural-language questions without uploading anything. It’s a small C++ service meant to stay running in the background and also expose search to AI agents over HTTP/MCP.”

## Architecture walkthrough (2–3 min)

1. **Crawl / watch** folders; ignore VCS and dependency trees.
2. **Hash file contents**; skip unchanged files; delete removed paths from the DB.
3. **Worker threads** extract text (including PDF via poppler), chunk it, optionally embed via Ollama.
4. **One DB writer** commits file metadata + chunks + embedding blobs in WAL mode; FTS5 indexes text.
5. **Query path:** FTS5 keyword list + in-memory brute-force cosine list → **RRF fuse** → path, snippet, score (PDF page when known).

## Why these choices?

### Why C++?
Idle RSS and predictable latency matter for a always-on indexer. C++ lets me own the thread pool, queues, and memory layout without a heavy runtime. It’s also a stack many systems interviews expect.

### Why bounded queues / thread pool?
Indexing is a classic pipeline (read → extract → chunk → embed → write). Threads overlap IO/CPU/HTTP embed calls. Backpressure prevents unbounded memory growth if embedding is slow.

### Why a single DB writer?
SQLite allows one writer at a time. Funneling writes through one locked path avoids `SQLITE_BUSY` storms and keeps transactions simple and correct.

### Why brute-force cosine first?
At tens–low hundreds of thousands of 768-d vectors, multithreaded brute force is often fast enough and has zero recall loss. ANN (hnswlib) adds build complexity and approximate recall — worth it when p99 interactive latency blows the budget. Measured: ~20ms p50 at 100K chunks on this bench machine.

### Why content hash change detection?
mtime changes on copy/touch/restore without content changing. Hashing avoids redundant embed work (the expensive part).

### Why RRF instead of weighted score mix?
Keyword BM25 and cosine live on different scales. RRF only needs ranks, so you don’t hand-tune incompatible score ranges.

### Why Ollama instead of shipping a model?
Keeps the binary small; users already running local LLMs get embeddings for free; keyword mode still works offline if Ollama is down.

## Likely Q&A

**Q: What breaks at scale?**  
A: Embedding throughput (HTTP to Ollama), SQLite write amplification on huge churn, and brute-force semantic latency past hundreds of thousands of chunks. Next levers: embed batching/connection reuse, ANN index, shard-by-folder.

**Q: How do you test concurrency?**  
A: GoogleTest for queue backpressure/close and thread pool futures; TSan CI build; single-writer invariant around SQLite.

**Q: Security model?**  
A: Localhost-only HTTP by default; no auth because it’s not exposed. Agents talk to loopback. Don’t bind `0.0.0.0` without an auth layer.

**Q: Why not Elasticsearch / Typesense?**  
A: Wrong weight class for personal notes; higher RAM; ops overhead. Sift optimizes for private laptop use.

**Q: PDF quality?**  
A: poppler text extraction; we stamp `---page N---` so snippets can cite pages. Scanned PDFs without a text layer won’t embed usefully until OCR is added (future work).

## Scale next steps (say this out loud)

1. Persistent HNSW with incremental inserts on file change.  
2. True multi-stage bounded queues between extract/embed/write with metrics.  
3. FSEvents full wiring on macOS to cut polling lag.  
4. OCR path for image-only PDFs.  
5. Optional on-disk mmap of embeddings to cut reload time.

## Resume / team-match language (measured)

See `WRITEUPS.md` — bullets and blurbs are derived from the committed `bench/results/RESULTS.md` numbers only.
