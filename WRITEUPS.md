# Resume & portfolio write-ups (measured)

Source of truth: `bench/results/RESULTS.md` from `sift_bench` on the build machine.

## Three resume bullets

- Built **Sift**, a C++20 local hybrid search service (SQLite FTS5 + Ollama embeddings + RRF) with a multithreaded index pipeline, localhost HTTP/CLI, and MCP shim for agent search over private notes/PDFs/code.
- Measured indexing at **~5.1–5.6K files/s** (keyword path) and showed **incremental re-index of 1 edited file in ~4ms** vs **~44–51ms** full rebuild on a 212-file / 412-chunk corpus; hybrid query **p50 ≈ 18ms**.
- Profiled brute-force semantic search to **~20ms p50 / ~24ms p99 at 100K×768-d vectors**, documented the hnswlib crossover, and kept idle RSS of the bench process around **~21 MB** while shipping ASan/TSan CI.

## Google team-match (2–3 sentences)

I like systems problems where correctness under concurrency meets measurable performance. Sift is a small search engine I built end-to-end in C++: bounded worker parallelism, a single SQLite writer, content-hash change detection, and hybrid retrieval that stays useful when the local embedder is down. I care about publishing real benchmark tables—and knowing when a simple design (brute-force cosine) should give way to ANN.

## Portfolio card

**Sift** — Private hybrid search for a laptop full of notes.  
C++20 service: crawl → hash → chunk → (optional) Ollama embed → SQLite FTS5 + in-memory cosine, fused with RRF. CLI + localhost JSON + MCP.  
Highlights: ~5K files/s keyword indexing, ~4ms incremental update after a one-file edit, ~18ms hybrid p50 on a 412-chunk corpus, ~20ms semantic p50 at 100K vectors. Demo GIF in `demo/demo.gif`.
