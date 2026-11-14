#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=build/wsl-release-native/tests/aead/test_aead_openssl_diff
[ -x "$BIN" ] || { echo "missing $BIN"; exit 1; }
: > build/sp236-qemu-diff-sweep.log
for cpu in qemu64 Nehalem Westmere Haswell Skylake-Client Skylake-Server max; do
  start=$(date +%s)
  AEAD_FORCE_BACKEND=soft timeout 900 qemu-x86_64 -cpu "$cpu" "$BIN" > /mnt/f/AEAD/build/sp236-qd-$cpu.log 2>&1
  rc=$?
  end=$(date +%s)
  echo "$cpu rc=$rc elapsed=$((end-start))s" >> build/sp236-qemu-diff-sweep.log
done
cat build/sp236-qemu-diff-sweep.log

