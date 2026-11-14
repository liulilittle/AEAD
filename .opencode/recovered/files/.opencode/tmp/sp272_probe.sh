#!/usr/bin/env bash
# SP272: self-containment probe -- can each public header compile alone?
set -u
ROOT=/mnt/f/AEAD
OUT="$ROOT/.opencode/tmp/sp272"
rm -rf "$OUT"
mkdir -p "$OUT"

fail=0
total=0
for h in "$ROOT"/include/aead/*.h; do
  name=$(basename "$h")
  total=$((total + 1))
  src="$OUT/$name.c"
  printf '#include "aead/%s"\nint main(void) { return 0; }\n' "$name" > "$src"
  if gcc -std=c99 -Wall -Wextra -I"$ROOT/include" -fsyntax-only "$src" > "$OUT/$name.log" 2>&1; then
    :
  else
    fail=$((fail + 1))
    echo "=== FAIL: $name ==="
    head -6 "$OUT/$name.log"
  fi
done
echo
echo "=== headers: $total, failing self-containment: $fail ==="

