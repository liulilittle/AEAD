#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp240-final.log
: > "$LOG"

echo "=== bash -n on every changed script ===" >> "$LOG"
for f in scripts/check-tree-coverage.sh scripts/build-all.sh \
         scripts/tls12-interop.sh scripts/tls13-interop.sh scripts/tls12-resume-interop.sh; do
  bash -n "$f" && echo "  OK  $f" >> "$LOG" || echo "  FAIL $f" >> "$LOG"
done

echo "=== tree-coverage selftest ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh --selftest > build/sp240-st.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp240-st.log >> "$LOG"

echo "=== real tree coverage ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp240-real.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -2 build/sp240-real.log >> "$LOG"

echo "=== --warn-partial on a complete tree set (must still pass) ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh --warn-partial > build/sp240-warn.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp240-warn.log >> "$LOG"

echo "=== no `local rc=$?` left ===" >> "$LOG"
grep -rn 'local rc=\$' scripts/ >> "$LOG" 2>&1 || echo "  none" >> "$LOG"

echo "=== DONE ===" >> "$LOG"
cat "$LOG"

