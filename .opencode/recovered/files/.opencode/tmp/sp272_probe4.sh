#!/usr/bin/env bash
# SP272c: C++ compilation of each header (headers must be C and C++ safe).
set -u
ROOT=/mnt/f/AEAD
OUT="$ROOT/.opencode/tmp/sp272"
mkdir -p "$OUT"

fail=0
total=0
for h in "$ROOT"/include/aead/*.h; do
  name=$(basename "$h")
  total=$((total + 1))
  src="$OUT/cpp_$name.cpp"
  obj="$OUT/cpp_$name.o"
  printf '#include "aead/%s"\nint main() { return 0; }\n' "$name" > "$src"
  if g++ -std=c++11 -Wall -Wextra -Werror -I"$ROOT/include" -c "$src" -o "$obj" > "$OUT/cpp_$name.log" 2>&1; then
    :
  else
    fail=$((fail + 1))
    echo "=== FAIL (C++): $name ==="
    head -8 "$OUT/cpp_$name.log"
  fi
done
echo
echo "=== C++ compile: $total headers, $fail failing ==="

