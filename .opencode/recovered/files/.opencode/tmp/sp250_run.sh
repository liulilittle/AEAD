#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp250-run.log"
: > "$LOG"

echo "=== build-wsl.sh usage (accepts release native?) ===" >> "$LOG"
bash scripts/build-wsl.sh --help >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== check-cxx-matrix.sh --help ===" >> "$LOG"
bash scripts/check-cxx-matrix.sh --help >> "$LOG" 2>&1 | head -6
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== check-cxx-overhead.sh --help ===" >> "$LOG"
bash scripts/check-cxx-overhead.sh --help >> "$LOG" 2>&1 | head -6
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== check-doc-snippets.sh --help ===" >> "$LOG"
bash scripts/check-doc-snippets.sh --help >> "$LOG" 2>&1 | head -6
echo "  rc=$?" >> "$LOG"

cat "$LOG"

