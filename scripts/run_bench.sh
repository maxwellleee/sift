#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/sift_bench"
if [[ ! -x "$BIN" ]]; then
  cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release -DSIFT_BUILD_BENCH=ON \
    -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
  cmake --build "$ROOT/build" -j"$(nproc)" --target sift_bench
fi
mkdir -p "$ROOT/bench/results"
"$BIN" "$ROOT/bench/results"
