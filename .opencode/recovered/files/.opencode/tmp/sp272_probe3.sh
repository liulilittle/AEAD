#!/usr/bin/env bash
# SP272b: header guards + double-include safety.
set -u
ROOT=/mnt/f/AEAD
OUT="$ROOT/.opencode/tmp/sp272"
mkdir -p "$OUT"

echo "=== headers without an include guard ==="
for h in "$ROOT"/include/aead/*.h; do
  name=$(basename "$h")
  if ! grep -qE '^\s*#\s*(if|ifndef)\s' "$h"; then
    echo "  $name"
  fi
done

echo
echo "=== double-include compile (guard must prevent redefinition) ==="
fail=0
total=0
for h in "$ROOT"/include/aead/*.h; do
  name=$(basename "$h")
  total=$((total + 1))
  src="$OUT/dbl_$name.c"
  obj="$OUT/dbl_$name.o"
  printf '#include "aead/%s"\n#include "aead/%s"\nint main(void) { return 0; }\n' "$name" "$name" > "$src"
  if gcc -std=c99 -Wall -Wextra -Werror -I"$ROOT/include" -c "$src" -o "$obj" > "$OUT/dbl_$name.log" 2>&1; then
    :
  else
    fail=$((fail + 1))
    echo "=== FAIL: $name ==="
    head -6 "$OUT/dbl_$name.log"
  fi
done
echo "=== double-include: $total headers, $fail failing ==="

