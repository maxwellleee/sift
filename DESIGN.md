# Sift — design decisions

Decisions made while building; no separate approval gate.

## Product

- **Name:** Sift (CLI `sift`). Local-first private search over notes/PDFs/code.
- **Problem framing:** filename/keyword search fails for “what it’s about”; cloud AI uploads files; heavy local apps waste RAM. Sift stays small, private, and agent-accessible.

## Language & build

- **C++20 + CMake:** low idle RSS, explicit control over threads/queues/memory; mainstream and interview-defendable.
- **g++ in CI/Linux:** clang/`c++` on some images failed to link `libstdc++`; pin `CMAKE_CXX_COMPILER=g++`.
- **GoogleTest via FetchContent:** reproducible CI without distro package path issues.
- **Vendored cpp-httplib** (`third_party/httplib.h`): single-header localhost HTTP, no extra package.
- **System deps:** SQLite3, libcurl, OpenSSL (SHA-256), nlohmann_json, poppler-cpp.

## Pipeline

1. **Scanner** walks trees, skips `.git` / `node_modules` / build dirs, filters by extension.
2. **Change detection** uses **content SHA-256**; mtime is recorded but hash match ⇒ skip (mtime-only would false-positive on touch/copy).
3. **Thread pool + futures** for extract → chunk → embed; **`Database` mutex** enforces a **single writer** (SQLite-friendly, avoids writer contention bugs).
4. **Bounded queues** exist as a reusable primitive (`BoundedQueue`) with backpressure; the index path currently uses the pool + DB lock (same backpressure idea: workers block on submit/DB).
5. **Chunking:** ~800 chars, ~100 overlap, break on paragraph/sentence/whitespace; PDF page markers preserved.

## Storage

- **SQLite WAL**, `synchronous=NORMAL`, batched per-file transactions.
- **FTS5** external-content table + triggers for keyword search (`bm25`).
- Embeddings stored as **float32 BLOBs** on `chunks`; loaded into memory for semantic search.

## Embeddings & search

- **Ollama** `nomic-embed-text` over HTTP (768-d). If Ollama is down, indexing and search continue **keyword-only**.
- **Brute-force multithreaded cosine** for semantic retrieval — correct, simple, easy to explain; benchmarks document when to switch to **hnswlib** (~interactive p99 > 20–30ms, often past a few hundred thousand chunks).
- **RRF (k=60)** merges keyword + semantic rank lists for hybrid mode.

## Watcher

- Interface with **polling fallback** on Linux/CI.
- **FSEvents** path reserved behind `#ifdef __APPLE__` for Mac; polling remains valid fallback so CI stays green without Apple frameworks.

## PDF

- **poppler-cpp** for text extraction (practical C++ dependency, page-aware). Documented alternative would be PDFium; poppler is easier to package on apt/Homebrew.

## Interfaces

- **HTTP JSON** on `127.0.0.1:7438` (`/health`, `/status`, `/search`, `/add-folder`, `/reindex`, `/snippet`).
- **CLI** talks to the daemon when up, else opens the local DB directly.
- **Python MCP shim** calls HTTP (`search_files`, `read_file_snippet`).

## Quality

- Unit tests: queues, thread pool, change detection, ranking, chunking, ignore, hash, FTS integration.
- CI: Release tests + ASan + TSan + clang-format dry-run.
- Benchmarks and demo use **measured** numbers/artifacts only — never invented.
