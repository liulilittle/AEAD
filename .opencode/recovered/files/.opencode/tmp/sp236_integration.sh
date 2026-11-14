#!/usr/bin/env bash
# SP236: (a) prove check-tree-coverage.sh goes red on a GAP, (b) confirm the new
# build-all.sh stage is wired to it.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-integration.log
: > "$LOG"

# Pick a tree that currently has a LastTest.log.
TREE=build-eddsa
LOGF="$TREE/Testing/Temporary/LastTest.log"
if [ ! -f "$LOGF" ]; then
    echo "no LastTest.log in $TREE; aborting" >> "$LOG"
    exit 1
fi

echo "=== baseline gate" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp236-cov-base.log 2>&1
echo "  baseline EXIT=$? (want 0)" >> "$LOG"
tail -1 build/sp236-cov-base.log >> "$LOG"

echo "=== remove the tree's LastTest.log (inject GAP)" >> "$LOG"
mv "$LOGF" "$LOGF.sp236bak"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp236-cov-gap.log 2>&1
echo "  gap EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'GAP|RESULT|gap\(s\)' build/sp236-cov-gap.log | head -4 >> "$LOG"

echo "=== restore" >> "$LOG"
mv "$LOGF.sp236bak" "$LOGF"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp236-cov-restored.log 2>&1
echo "  restored EXIT=$? (want 0)" >> "$LOG"
tail -1 build/sp236-cov-restored.log >> "$LOG"

echo "=== wiring: build-all.sh stage 13 calls the gate" >> "$LOG"
grep -n 'check-tree-coverage' scripts/build-all.sh >> "$LOG"
echo "=== DONE" >> "$LOG"

