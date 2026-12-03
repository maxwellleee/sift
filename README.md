# Sift

Private, local hybrid search for course notes, lecture PDFs, and code.

> I have years of course notes, lecture PDFs, and code on my laptop, and I can only find things by exact filename or keyword, never by what they're about. Cloud AI search tools upload my files, and local ones are heavy apps using lots of memory. I wanted something private and fast enough to leave running all the time, which AI agents could search too.

![Sift demo](demo/demo.gif)

## Features

- **Keyword** search via SQLite FTS5
- **Semantic** search via local Ollama embeddings (`nomic-embed-text`)
- **Hybrid** ranking with Reciprocal Rank Fusion (RRF)
- Multithreaded index pipeline with content-hash change detection
- Localhost HTTP JSON API + CLI + Python MCP shim
- PDF text extraction (poppler) with page citations
- Works **keyword-only** if Ollama is down

## Architecture

```mermaid
flowchart LR
  FS[Folders] --> Scan[Scanner / Watcher]
  Scan --> Hash[SHA-256 change detection]
  Hash -->|changed| Pool[Thread pool]
  Pool --> Extract[Extract + chunk]
  Extract --> Embed[Ollama embeddings]
  Extract --> DB[(SQLite WAL + FTS5)]
  Embed --> DB
  Q[Query] --> KW[FTS5 keyword]
  Q --> SEM[Brute-force cosine]
  DB --> KW
  DB --> SEM
  KW --> RRF[RRF fuse]
  SEM --> RRF
  RRF --> Out[path / snippet / score]
  CLI[CLI / MCP] --> HTTP[localhost HTTP]
  HTTP --> Q
```

## Quick start (macOS / Linux)

### Dependencies

**macOS (Homebrew):**

```bash
brew install cmake sqlite curl nlohmann-json poppler openssl pkg-config
# Optional but recommended for semantic search:
brew install ollama
ollama serve   # separate terminal
ollama pull nomic-embed-text
```

**Ubuntu/Debian:**

```bash
sudo apt-get install -y build-essential cmake pkg-config \
  libsqlite3-dev libcurl4-openssl-dev libssl-dev \
  nlohmann-json3-dev libpoppler-cpp-dev
# Install Ollama from https://ollama.com , then:
ollama pull nomic-embed-text
```

### Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
cmake --build build -j
# binary: ./build/sift
```

### Run

```bash
# terminal 1 — daemon (indexes + HTTP on 127.0.0.1:7438)
./build/sift serve

# terminal 2
./build/sift add-folder ~/Documents/notes
./build/sift search "which notes talk about picking the next process to run"
./build/sift status
```

One-shot without daemon:

```bash
./build/sift index ~/Documents/notes --data ~/.sift
./build/sift search "eigenvalues" --data ~/.sift --mode hybrid
```

### MCP (agents)

```bash
pip install -r mcp/requirements.txt
python mcp/sift_mcp.py   # expects sift serve on localhost
```

## CLI

| Command | Meaning |
|---------|---------|
| `sift serve` | Start indexer + HTTP API |
| `sift add-folder <path>` | Register + index a folder |
| `sift search <query> [--mode hybrid\|keyword\|semantic]` | Search |
| `sift status` | Files / chunks / Ollama / folders |
| `sift reindex` | Incremental re-index of all folders |
| `sift index <path>` | Offline one-shot index |

Env: `SIFT_DATA_DIR`, `SIFT_HOST`, `SIFT_PORT`, `SIFT_OLLAMA_URL`, `SIFT_EMBED_MODEL`, `SIFT_WORKERS`.

## Tests & sanitizers

```bash
cmake --build build -j
ctest --test-dir build --output-on-failure
make asan
make tsan
```

## Benchmarks (measured)

From `bench/results/RESULTS.md` (run `make bench` to regenerate; **do not invent numbers**).

### Indexing throughput (embeddings off)

| threads | files/s | chunks/s |
|--------:|--------:|---------:|
| 1 | 5115.8 | 9942.03 |
| 2 | 5276 | 10253.4 |
| 4 | 5602.34 | 10887.6 |
| 8 | 5192.96 | 10092 |

Bottleneck: extract/chunk CPU + single-writer SQLite; with Ollama on, embed HTTP dominates past ~2–4 workers.

### Incremental vs full (212 files / 412 chunks)

| scenario | files_indexed | seconds |
|----------|--------------:|--------:|
| initial full | 212 | 0.051 |
| after 1 file edit | 1 | 0.0043 |
| full re-index (fresh db) | 212 | 0.044 |

### Query latency (corpus embedded)

| mode | p50 ms | p99 ms |
|------|-------:|-------:|
| keyword | 0.049 | 0.073 |
| semantic | 18.4 | 40.4 |
| hybrid | 18.3 | 31.3 |

### Brute-force semantic scaling (768-d)

| chunks | p50 ms | p99 ms |
|-------:|-------:|-------:|
| 10K | 2.0 | 6.2 |
| 50K | 9.5 | 16.6 |
| 100K | 19.8 | 24.0 |

Idle RSS (bench process after semantic microbench): **~21 MB**.

## Demo

```bash
# requires vhs (https://github.com/charmbracelet/vhs), ttyd, ffmpeg, Ollama
make demo
# writes demo/demo.mp4 and demo/demo.gif
```

## Limitations

- Scanned image-only PDFs need OCR (not implemented).
- Semantic latency grows linearly with chunk count until ANN is added.
- Folder watcher uses polling on Linux; FSEvents on macOS is interface-ready but polling works as fallback.
- Localhost API has no auth — do not expose beyond loopback.
- Embeddings require a running Ollama (keyword mode still works without it).

## Future work

- hnswlib (or similar) when interactive p99 exceeds ~20–30ms
- Full FSEvents wiring on Apple Silicon Macs
- OCR pipeline for image PDFs
- Stronger embed batching / connection reuse
- Optional mmap for large embedding sets

## Docs

- [DESIGN.md](DESIGN.md) — decision records
- [INTERVIEW_PREP.md](INTERVIEW_PREP.md) — defend-the-design notes
- [WRITEUPS.md](WRITEUPS.md) — resume / team-match blurbs from measured numbers
- [mcp/README.md](mcp/README.md) — agent integration

## License

MIT (see [`LICENSE`](LICENSE)) if present; otherwise all rights reserved by the repository owner until a license file is added.
