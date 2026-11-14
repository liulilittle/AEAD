#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-helper.log
: > "$LOG"

# Source just the helper from the gate script and exercise it against the log
# the previous gate run wrote.
OUT=build/perf-floor-gate
echo "=== dispatch log exists? ===" >> "$LOG"
ls -la "$OUT/ctest-digest_dispatch.log" >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== dispatch lines in it ===" >> "$LOG"
grep -E 'dispatch:' "$OUT/ctest-digest_dispatch.log" | head -8 >> "$LOG"

echo >> "$LOG"
echo "=== helper output per algorithm ===" >> "$LOG"
# extract the function body and run it
eval "$(sed -n '/^digest_tier_from_dispatch_log() {/,/^}/p' scripts/perf-floor-gate.sh)"
for a in SHA-512 SHA3-256 SHA3-512 BLAKE2b; do
  t=$(digest_tier_from_dispatch_log "$a")
  echo "  $a -> ${t:-(none)}" >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

