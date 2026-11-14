#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
G=scripts/check-tree-coverage.sh
LOG=build/sp240-mutation.log
: > "$LOG"
cp "$G" .opencode/tmp/sp240-gate-orig.sh

echo "=== GREEN baseline ===" >> "$LOG"
timeout 300 bash "$G" --selftest > .opencode/tmp/sp240-green.log 2>&1
echo "  rc=$? (expect 0)" >> "$LOG"
tail -1 .opencode/tmp/sp240-green.log >> "$LOG"

echo "=== MUTANT 1: partial no longer fails ===" >> "$LOG"
sed -i 's/^    echo "RESULT: FAIL -- \$partial tree(s)/    echo "RESULT: PASS (mutant) -- $partial tree(s)/' "$G"
grep -c 'RESULT: PASS (mutant)' "$G" >> "$LOG"
timeout 300 bash "$G" --selftest > .opencode/tmp/sp240-mut1.log 2>&1
echo "  mutant selftest rc=$? (expect non-zero)" >> "$LOG"
tail -2 .opencode/tmp/sp240-mut1.log >> "$LOG"
cp .opencode/tmp/sp240-gate-orig.sh "$G"

echo "=== MUTANT 2: --warn-partial waives everything, including GAPs ===" >> "$LOG"
sed -i 's/^    if \[ "\$WARN_PARTIAL" -eq 1 \] && \[ "\$gaps" -eq 0 \]; then/    if [ "$WARN_PARTIAL" -eq 1 ]; then/' "$G"
grep -c 'if \[ "\$WARN_PARTIAL" -eq 1 \]; then' "$G" >> "$LOG"
timeout 300 bash "$G" --selftest > .opencode/tmp/sp240-mut2.log 2>&1
echo "  mutant selftest rc=$? (expect non-zero)" >> "$LOG"
tail -2 .opencode/tmp/sp240-mut2.log >> "$LOG"
cp .opencode/tmp/sp240-gate-orig.sh "$G"

echo "=== MUTANT 3: PARTIAL branch removed (partial counted as OK) ===" >> "$LOG"
sed -i 's/^        partial=\$((partial + 1))/        : # mutant: partial swallowed/' "$G"
grep -c 'mutant: partial swallowed' "$G" >> "$LOG"
timeout 300 bash "$G" --selftest > .opencode/tmp/sp240-mut3.log 2>&1
echo "  mutant selftest rc=$? (expect non-zero)" >> "$LOG"
tail -2 .opencode/tmp/sp240-mut3.log >> "$LOG"
cp .opencode/tmp/sp240-gate-orig.sh "$G"

echo "=== GREEN: restored gate selftest ===" >> "$LOG"
timeout 300 bash "$G" --selftest > .opencode/tmp/sp240-green2.log 2>&1
echo "  rc=$? (expect 0)" >> "$LOG"
tail -1 .opencode/tmp/sp240-green2.log >> "$LOG"

echo "=== byte-identical restore check ===" >> "$LOG"
sha256sum "$G" .opencode/tmp/sp240-gate-orig.sh >> "$LOG"
echo "=== DONE ===" >> "$LOG"

