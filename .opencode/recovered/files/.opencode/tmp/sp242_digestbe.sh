#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp242-digestbe.log
: > "$LOG"
BIN=./build/wsl-release-native/tests/digest/bench_digest

echo "=== bench_digest: default (auto) ===" >> "$LOG"
[ -x "$BIN" ] || { echo "  MISSING BINARY"; cat "$LOG"; exit 1; }
timeout 200 "$BIN" > build/sp242-digest-auto.log 2>&1
echo "  rc=$?" >> "$LOG"
grep -E 'SHA-256|SHA-512|BLAKE2b|MD5' build/sp242-digest-auto.log | head -5 >> "$LOG"

echo >> "$LOG"
echo "=== AEAD_DIGEST_BACKEND=soft ===" >> "$LOG"
AEAD_DIGEST_BACKEND=soft timeout 200 "$BIN" > build/sp242-digest-soft.log 2>&1
echo "  rc=$?" >> "$LOG"
grep -E 'SHA-256|SHA-512|BLAKE2b|MD5' build/sp242-digest-soft.log | head -5 >> "$LOG"

echo >> "$LOG"
echo "=== do the numbers differ? ===" >> "$LOG"
if diff -q <(grep -E 'SHA-256|SHA-512' build/sp242-digest-auto.log) \
           <(grep -E 'SHA-256|SHA-512' build/sp242-digest-soft.log) >/dev/null; then
  echo "  IDENTICAL -- the flag is a no-op (doc claim would be false)" >> "$LOG"
else
  echo "  DIFFER -- the flag really switches the measured path" >> "$LOG"
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

