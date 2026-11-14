#!/usr/bin/env bash
# Read-only: does /home/jay hold a complete AEAD source tree we can restore from?
# NO restore, NO delete.
set +e

echo "===== candidate roots ====="
for r in /home/jay/sp6b /home/jay/native-ctrl /home/jay/aead-verify /home/jay/audit-a-build; do
  echo; echo "--- $r ---"
  ls -la "$r" 2>/dev/null | head -25
  for f in CMakeLists.txt src/soft/sha256_soft.c src/arm/sve2_kernels.c tests/arm/test_arm_sve2_chacha20.c include/aead/aead.h; do
    [ -e "$r/$f" ] && echo "  HAVE: $f"
  done
done

echo; echo "===== signature marker across ALL of /home/jay (bounded depth 6) ====="
find /home/jay -maxdepth 6 -name 'sve2_kernels.c' 2>/dev/null | head -30

echo; echo "===== dirs named AEAD-ish under /home/jay ====="
find /home/jay -maxdepth 3 -type d -iname '*aead*' 2>/dev/null | head -40

echo "== done =="

