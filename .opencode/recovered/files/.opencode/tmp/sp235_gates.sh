#!/usr/bin/env bash
# SP235: run the three remaining never-executed verification gates.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp235-gates.log
: > "$LOG"

echo "########## $(date -u +%H:%M:%S) cross-arch-identity.sh" >> "$LOG"
timeout 1500 bash scripts/cross-arch-identity.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"

echo "########## $(date -u +%H:%M:%S) build-perf-usability.sh" >> "$LOG"
timeout 1200 bash scripts/build-perf-usability.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"

echo "########## $(date -u +%H:%M:%S) test-async-usability.sh" >> "$LOG"
timeout 1800 bash scripts/test-async-usability.sh >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"

echo "########## ALL-DONE $(date -u +%H:%M:%S)" >> "$LOG"

