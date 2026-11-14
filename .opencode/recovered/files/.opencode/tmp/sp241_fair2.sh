#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-fairness2.log
: > "$LOG"

# Rebuild the doc-era harness and run it, to confirm it reproduces the doc's
# "slower" numbers on this machine -- then the difference is purely the
# placement of the OpenSSL context build, not a code change.
echo "=== build the doc-era harness (bench_phase10.c) ===" >> "$LOG"
gcc -std=c99 -O3 -Iinclude .opencode/tmp/bench_phase10.c \
    build/wsl-release-native/libaead.a -lcrypto -o "$OUT/phase10" > "$OUT/p10cc.log" 2>&1
echo "  cc rc=$?" >> "$LOG"
head -5 "$OUT/p10cc.log" >> "$LOG"

if [ -x "$OUT/phase10" ]; then
  echo "=== run it (doc-era harness) ===" >> "$LOG"
  timeout 300 "$OUT/phase10" > build/sp241-phase10.log 2>&1
  echo "  run rc=$?" >> "$LOG"
  grep -E 'Camellia|ARIA|3DES|SEED|RC2|byte-exact|MISMATCH|ours|openssl' build/sp241-phase10.log | head -30 >> "$LOG"
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

