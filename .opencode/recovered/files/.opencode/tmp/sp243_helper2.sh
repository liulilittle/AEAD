#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-helper2.log
: > "$LOG"

# The helper reads "$OUT/ctest-digest_dispatch.log"; in the real gate OUT is
# set, but my eval harness did not set it.  Set it explicitly.
export OUT=build/perf-floor-gate
eval "$(sed -n '/^digest_tier_from_dispatch_log() {/,/^}/p' scripts/perf-floor-gate.sh)"

echo "=== OUT=$OUT ===" >> "$LOG"
echo "=== helper output ===" >> "$LOG"
for a in SHA-512 SHA3-256 SHA3-512 BLAKE2b; do
  t=$(digest_tier_from_dispatch_log "$a")
  echo "  $a -> ${t:-(none)}" >> "$LOG"
done

echo >> "$LOG"
echo "=== negative: an algorithm with no dispatch line ===" >> "$LOG"
t=$(digest_tier_from_dispatch_log "SHA-1")
echo "  SHA-1 -> ${t:-(none)} (empty is correct: not a gate primitive)" >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

