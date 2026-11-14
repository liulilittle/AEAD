#!/bin/bash
cd /mnt/f/AEAD/.opencode/tmp
aarch64-linux-gnu-gcc -o sp241_hwcaps sp241_hwcaps.c || exit 1
for cpu in max neoverse-n1 cortex-a710 cortex-a72; do
  echo "== $cpu =="
  qemu-aarch64 -cpu "$cpu" -L /usr/aarch64-linux-gnu ./sp241_hwcaps 2>&1
done

