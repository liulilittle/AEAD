#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
sleep 300
LOG="$ROOT/build/sp246-wait5.log"
: > "$LOG"
for f in sp5tls2 tlslegacy2 async2; do
  echo "--- $f:"
  tail -2 "build/sp246-$f.log" 2>/dev/null
done >> "$LOG"
echo "=== markers ===" >> "$LOG"
for d in build/sp5-tls build/tls-legacy-fix build/async-usability; do
  M="$d/Testing/Temporary/excluded-tests.txt"
  if [ -f "$M" ]; then
    echo "  $d: [$(sed -n 's/^excluded=//p' "$M" | cut -c1-60)]"
  else
    echo "  $d: (no marker)"
  fi
done >> "$LOG"
echo "=== coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp246-tc3.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp246-tc3.log >> "$LOG"
grep -E '^GAP|^PARTIAL' build/tree-coverage.log | sed 's/^/  /' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

