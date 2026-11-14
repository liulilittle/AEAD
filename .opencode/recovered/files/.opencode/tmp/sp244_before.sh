#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
T=build/wsl-release-native
LT="$T/Testing/Temporary/LastTest.log"
echo "BEFORE recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT")"
sha256sum "$LT"
setsid nohup bash -c 'cd /mnt/f/AEAD && timeout 580 bash scripts/perf-floor-gate.sh --build-dir build/wsl-release-native --allow-known-gap > /mnt/f/AEAD/build/sp244-gate2.log 2>&1; echo EXIT=$? >> /mnt/f/AEAD/build/sp244-gate2.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched

