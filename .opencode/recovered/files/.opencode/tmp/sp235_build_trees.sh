#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp235-build-trees.log
: > "$LOG"
echo "### build-wsl.sh release native --no-tests" >> "$LOG"
timeout 1200 ./scripts/build-wsl.sh release native --no-tests >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### build-wsl.sh release aarch64" >> "$LOG"
timeout 1200 ./scripts/build-wsl.sh release aarch64 >> "$LOG" 2>&1
echo "  EXIT=$?" >> "$LOG"
echo "### libraries:" >> "$LOG"
ls -la build/wsl-release-native-shipped/libaead.a build/wsl-release-aarch64/libaead.a \
       build-deliver-arm32/libaead.a >> "$LOG" 2>&1
echo "### ALL-DONE" >> "$LOG"

