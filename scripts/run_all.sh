#!/usr/bin/env bash
# Reproduce every result: build, test, run the full sweep, record the machine,
# and draw the figures.   Usage: scripts/run_all.sh [small|medium|large]
set -euo pipefail
SCALE="${1:-medium}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/results/$(date +%Y-%m-%d)_$SCALE"
mkdir -p "$OUT"

cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/build" -j
"$ROOT/build/test_heaps"

{
  echo "date:     $(date -Iseconds)"
  echo "commit:   $(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo n/a)"
  echo "compiler: $(${CXX:-c++} --version | head -1)"
  echo "kernel:   $(uname -sr)"
  lscpu 2>/dev/null | grep -E "Model name|^CPU\(s\)|L1d|L2|L3" || sysctl -n machdep.cpu.brand_string
} > "$OUT/machine.txt"

"$ROOT/build/pqbench" sweep scale="$SCALE" out="$OUT/results.csv" | tee "$OUT/log.txt"
python3 "$ROOT/scripts/plot.py" "$OUT/results.csv"
echo "Results in $OUT"