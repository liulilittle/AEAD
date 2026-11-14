#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp284-final.log"
: > "$LOG"

echo "=== check-doc-api-comments.py (real tree) ===" >> "$LOG"
python3 scripts/check-doc-api-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp284_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E '^(===|  rc|RESULT|SELFTEST|AEAD_API decl|detached|no header|undocumented)' "$LOG" | tail -12

