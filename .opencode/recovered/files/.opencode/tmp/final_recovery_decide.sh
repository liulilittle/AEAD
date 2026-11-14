#!/usr/bin/env bash
# Read-only: (a) is F:/AEAD back NOW? (b) can a /home/jay snapshot stand in as
# a restorable tree?  NO writes, NO delete.
set +e
echo "================= (a) /mnt/f/AEAD right now ================="
ls -la /mnt/f/AEAD 2>&1
echo "-- src/tests/include/CMake present? --"
for p in src tests include CMakeLists.txt; do
  [ -e "/mnt/f/AEAD/$p" ] && echo "HAVE  $p" || echo "MISS  $p"
done

echo
echo "================= (b) /home/jay snapshots as restore candidates ================="
for d in aead-verify aead-final native-ctrl; do
  r=/home/jay/$d
  echo "--- $r ---"
  for p in CMakeLists.txt src tests include src/soft/sha256_soft.c src/core/aead_core.c scripts/isa-dead-kernel.py; do
    [ -e "$r/$p" ] && echo "  HAVE  $p" || echo "  MISS  $p"
  done
  nfiles=$(find "$r" -type f 2>/dev/null | wc -l)
  newsve=$(find "$r/src" -path '*/arm/sve*' 2>/dev/null)
  echo "  total files=$nfiles  sve2-kernel=$([ -n "$newsve" ] && echo yes || echo NO)"
done

echo
echo "================= (c) any NEWER, complete restore on /home/jay or /mnt/f ================="
find /home/jay /mnt/f -maxdepth 3 -name 'sve2_kernels.c' 2>/dev/null
echo "(blank = the Nov-11 SVE2 tree is NOT anywhere on disk; only old snapshots exist)"

