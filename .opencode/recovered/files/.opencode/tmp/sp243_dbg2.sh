#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-dbg2.log
: > "$LOG"

# Reproduce the selftest's exact steps and inspect state.
fix="/mnt/f/AEAD/.opencode/tmp/perf-floor-gate-tier-dbg2"
rm -rf "$fix"; mkdir -p "$fix"
printf '75: dispatch: SHA-512     -> avx2\n' \
       '76: dispatch: SHA3-256    -> bmi\n' \
       '77: dispatch: BLAKE2b     -> soft\n' \
       > "$fix/ctest-digest_dispatch.log"

echo "=== fixture ===" >> "$LOG"
ls -la "$fix" >> "$LOG"
cat "$fix/ctest-digest_dispatch.log" >> "$LOG"

echo >> "$LOG"
echo "=== with OUT set, function called in a subshell ===" >> "$LOG"
OUT="$fix" bash -c '
eval "$(sed -n "/^digest_tier_from_dispatch_log() {/,/^}/p" /mnt/f/AEAD/scripts/perf-floor-gate.sh)"
for a in SHA-512 SHA3-256 BLAKE2b; do
  printf "  %s -> [%s]\n" "$a" "$(digest_tier_from_dispatch_log "$a")"
done
' >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== is the file readable line-by-line? ===" >> "$LOG"
awk "{ printf \"  [%s]\n\", \$0 }" "$fix/ctest-digest_dispatch.log" >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

