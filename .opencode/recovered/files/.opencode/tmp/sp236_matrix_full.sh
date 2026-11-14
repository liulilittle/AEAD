#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-matrix-full.log
: > "$LOG"
timeout 3000 bash scripts/qemu-matrix.sh --backends soft,auto > "$LOG" 2>&1
echo "EXIT=$?" >> "$LOG"

