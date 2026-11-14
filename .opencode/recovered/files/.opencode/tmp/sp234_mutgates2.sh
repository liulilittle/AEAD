#!/usr/bin/env bash
# SP234: re-run both mutation gates after the two fixes.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp234-mutgates2.log
: > "$LOG"
echo "### digest-mutation.sh" >> "$LOG"
timeout 900 bash scripts/digest-mutation.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### aead-mutation.sh" >> "$LOG"
timeout 900 bash scripts/aead-mutation.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### ALL-DONE" >> "$LOG"

