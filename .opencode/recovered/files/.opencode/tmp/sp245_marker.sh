#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-marker.log"
: > "$LOG"

# Re-run one arch to generate the exclusion marker, then check the gate.
setsid nohup bash -c 'cd /mnt/f/AEAD && timeout 500 bash scripts/qemu-cross-suite.sh --build-dir build-deliver-riscv64 --log build/qemu-suite-riscv64.log > build/sp245-marker-run.log 2>&1; echo EXIT=$? >> build/sp245-marker-run.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched
cat "$LOG"

