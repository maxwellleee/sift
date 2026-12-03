#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PATH="$ROOT/build:$ROOT/.bin:${PATH:-}"
export SIFT_DATA_DIR="${SIFT_DATA_DIR:-$ROOT/.sift-demo}"
export SIFT_PORT="${SIFT_PORT:-7438}"

if [[ ! -x "$ROOT/build/sift" ]]; then
  cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
  cmake --build "$ROOT/build" -j"$(nproc)" --target sift
fi

rm -rf "$SIFT_DATA_DIR"
mkdir -p "$SIFT_DATA_DIR"
"$ROOT/build/sift" index "$ROOT/demo/corpus" --data "$SIFT_DATA_DIR"

# Prefer recording against a live server so `sift status` looks realistic.
pkill -f "[s]ift serve" >/dev/null 2>&1 || true
"$ROOT/build/sift" serve --data "$SIFT_DATA_DIR" --port "$SIFT_PORT" >/tmp/sift-demo-serve.log 2>&1 &
SERVE_PID=$!
cleanup() { kill "$SERVE_PID" >/dev/null 2>&1 || true; }
trap cleanup EXIT

for _ in $(seq 1 50); do
  if "$ROOT/build/sift" status --port "$SIFT_PORT" | grep -q "server: up"; then
    break
  fi
  sleep 0.1
done

cd "$ROOT/demo"
if command -v vhs >/dev/null 2>&1; then
  vhs search.tape
else
  echo "vhs not installed; skipping tape render" >&2
  exit 1
fi

echo "Demo artifacts: $ROOT/demo/demo.mp4 $ROOT/demo/demo.gif"
