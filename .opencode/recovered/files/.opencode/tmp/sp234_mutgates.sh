#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp234-mutation-gates.log
: > "$LOG"
echo "### digest-mutation.sh" >> "$LOG"
timeout 900 bash scripts/digest-mutation.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### aead-mutation.sh" >> "$LOG"
timeout 900 bash scripts/aead-mutation.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### ALL-DONE" >> "$LOG"

