#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp245-recover.log
: > "$LOG"

echo "=== my probe ran ctest -N in each tree at 00:26-00:27 ===" >> "$LOG"
echo "=== the cross trees need a full re-run to restore their record ===" >> "$LOG"
echo >> "$LOG"

# The trees' full-suite evidence lives in build/qemu-suite-*.log (SP218), so
# re-running the cross suite restores both the record and the evidence.
for arch in riscv64 arm32 aarch64; do
  echo "--- $arch ---" >> "$LOG"
  if [ ! -f "build-deliver-$arch/CMakeCache.txt" ]; then
    echo "  (not configured)" >> "$LOG"
    continue
  fi
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 500 bash scripts/qemu-cross-suite.sh --build-dir build-deliver-$arch --log build/qemu-suite-$arch.log > build/sp245-$arch.log 2>&1; echo EXIT=\$? >> build/sp245-$arch.log" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched" >> "$LOG"
done
echo "=== DONE (async) ===" >> "$LOG"
cat "$LOG"

