#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp275-final.log"
: > "$LOG"

echo "=== check-doc-args.py (real tree) ===" >> "$LOG"
python3 scripts/check-doc-args.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp275_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== check-cxx-matrix.sh arg handling ===" >> "$LOG"
bash scripts/check-cxx-matrix.sh --bogus >> "$LOG" 2>&1
echo "  bogus rc=$?" >> "$LOG"

grep -E '^(===|  rc|RESULT|SELFTEST)' "$LOG" | tail -12

