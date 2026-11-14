#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp250-final.log"
: > "$LOG"

echo "=== documented-command gate ===" >> "$LOG"
python3 scripts/check-doc-commands.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp250_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== all four documented scripts run --help ===" >> "$LOG"
for s in build-wsl.sh check-cxx-matrix.sh check-cxx-overhead.sh check-doc-snippets.sh; do
  bash "scripts/$s" --help >/dev/null 2>&1
  echo "  scripts/$s rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== all documented ctest dirs exist ===" >> "$LOG"
for d in build/wsl-release-native build/wsl-release-aarch64; do
  [ -d "$d" ] && echo "  $d OK" >> "$LOG" || echo "  $d MISSING" >> "$LOG"
done

cat "$LOG"

