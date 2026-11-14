#!/usr/bin/env bash
# SP272: self-containment probe -- full compile (not just syntax) to an object.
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
  obj="$OUT/$name.o"
  printf '#include "aead/%s"\nint main(void) { return 0; }\n' "$name" > "$src"
  if gcc -std=c99 -Wall -Wextra -Werror -I"$ROOT/include" -c "$src" -o "$obj" > "$OUT/$name.log" 2>&1; then
    :
  else
    fail=$((fail + 1))
    echo "=== FAIL: $name ==="
    head -8 "$OUT/$name.log"
  fi
done
echo
echo "=== headers: $total, failing full compile: $fail ==="

