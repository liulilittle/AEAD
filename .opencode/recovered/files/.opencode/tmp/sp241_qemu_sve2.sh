#!/bin/bash
BIN=/mnt/f/AEAD/build-deliver-aarch64/tests/arm/test_arm_sve2_chacha20
for cpu in max cortex-a710 cortex-a53; do
  echo "== QEMU_CPU=$cpu =="
  QEMU_CPU="$cpu" "$BIN" 2>&1 | grep -E "HWCAP2|block group|sve2_available|FAILED|passed|failed" | head -4
done

