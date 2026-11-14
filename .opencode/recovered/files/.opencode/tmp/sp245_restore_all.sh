#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-restore-all.log"
: > "$LOG"

# Restore the three cross trees by running the cross suite (one full ctest each,
# which leaves a COMPLETE record -- qemu-cross-suite does not use -N/-R).
for a in riscv64 arm32 aarch64; do
  echo "--- $a ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 500 bash scripts/qemu-cross-suite.sh --build-dir build-deliver-$a --log build/qemu-suite-$a.log > build/sp245-${a}b.log 2>&1; echo EXIT=\$? >> build/sp245-${a}b.log" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched" >> "$LOG"
done
echo "=== DONE (async) ===" >> "$LOG"
cat "$LOG"

