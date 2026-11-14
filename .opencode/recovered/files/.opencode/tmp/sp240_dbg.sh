#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
FIX=.opencode/tmp/tree-coverage-fixture
echo "=== current fixture contents ==="
ls -la "$FIX" 2>/dev/null
echo "=== per-tree: registered vs recorded ==="
for d in "$FIX"/build-*; do
  [ -d "$d" ] || continue
  n=$(grep -c '^add_test' "$d/CTestTestfile.cmake" 2>/dev/null || echo 0)
  r=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$d/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)
  echo "  $(basename "$d"): registered=$n recorded=$r"
done
echo "=== run gate on it ==="
bash scripts/check-tree-coverage.sh --root "$FIX" 2>&1 | tail -6

