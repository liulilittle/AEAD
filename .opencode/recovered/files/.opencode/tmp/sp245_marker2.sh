#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-marker2.log"
: > "$LOG"
for a in arm32 aarch64; do
  echo "--- $a ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 500 bash scripts/qemu-cross-suite.sh --build-dir build-deliver-$a --log build/qemu-suite-$a.log > build/sp245-marker-$a.log 2>&1; echo EXIT=\$? >> build/sp245-marker-$a.log" > /dev/null 2>&1 < /dev/null &
  sleep 2
done
echo launched
cat "$LOG"

