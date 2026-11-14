#!/bin/bash
set -e
cd /mnt/f/AEAD
LOG=/mnt/f/AEAD/.opencode/tmp/sp240-perfgate.log
echo "=== perf-floor-gate start $(date -Iseconds) ==="
scripts/perf-floor-gate.sh --build-dir build/wsl-release-native --suites all --primitives all 2>&1 | tail -40
RC=${PIPESTATUS[0]}
echo "=== gate rc=$RC ==="
head -25 build/perf-floor-gate/REPORT.md

