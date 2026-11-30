#!/usr/bin/env bash
# Download road networks from the 9th DIMACS Implementation Challenge.
# Usage: scripts/download_dimacs.sh NY BAY COL FLA ...   (default: NY)
set -euo pipefail
DIR="$(cd "$(dirname "$0")/.." && pwd)/data"
mkdir -p "$DIR"
BASE="http://www.diag.uniroma1.it/challenge9/data/USA-road-d"
for r in "${@:-NY}"; do
  f="USA-road-d.$r.gr"
  [ -f "$DIR/$f" ] || { curl -fL "$BASE/$f.gz" -o "$DIR/$f.gz" && gunzip "$DIR/$f.gz"; }
  echo "$DIR/$f  ->  build/pqbench dijkstra graph=dimacs file=$DIR/$f"
done