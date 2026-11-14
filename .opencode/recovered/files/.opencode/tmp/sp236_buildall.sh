#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-buildall-quick.log
: > "$LOG"
timeout 1800 bash scripts/build-all.sh --quick --no-msvc >> "$LOG" 2>&1
echo "EXIT=$?" >> "$LOG"

