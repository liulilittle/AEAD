#!/usr/bin/env bash
# SP272: header self-containment gate.
#
# Every public header in include/aead/ must:
#   1. compile standalone as C99 (an include guard alone is not enough -- the
#      header must pull in everything it uses);
#   2. compile standalone as C++11 (the headers are a C/C++ contract);
#   3. survive a double include (the guard must actually prevent redefinition).
#
# The probe writes one translation unit per header and compiles it with -Werror,
# so a header that only works when included after another one fails here.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
# The selftest runs this script from a fixture tree; allow the root to be
# overridden so the fixture is actually exercised (otherwise the script
# always audits the real tree and the fixture proves nothing).
ROOT="${1:-$(pwd)}"
OUT="$ROOT/.opencode/tmp/header-self-containment"
rm -rf "$OUT"
mkdir -p "$OUT"

CC="${CC:-gcc}"
CXX="${CXX:-g++}"

fail=0
total=0

for h in "$ROOT"/include/aead/*.h; do
  name=$(basename "$h")
  total=$((total + 1))

  # 1. C99 standalone
  printf '#include "aead/%s"\nint main(void) { return 0; }\n' "$name" > "$OUT/$name.c"
  if ! "$CC" -std=c99 -Wall -Wextra -Werror -I"$ROOT/include" -c "$OUT/$name.c" -o "$OUT/$name.o" \
       > "$OUT/$name.c.log" 2>&1; then
    fail=$((fail + 1))
    echo "FAIL (C99): $name"
    head -8 "$OUT/$name.c.log"
  fi

  # 2. C++11 standalone
  printf '#include "aead/%s"\nint main() { return 0; }\n' "$name" > "$OUT/$name.cpp"
  if ! "$CXX" -std=c++11 -Wall -Wextra -Werror -I"$ROOT/include" -c "$OUT/$name.cpp" -o "$OUT/$name.o" \
       > "$OUT/$name.cpp.log" 2>&1; then
    fail=$((fail + 1))
    echo "FAIL (C++11): $name"
    head -8 "$OUT/$name.cpp.log"
  fi

  # 3. double include
  printf '#include "aead/%s"\n#include "aead/%s"\nint main(void) { return 0; }\n' "$name" "$name" > "$OUT/dbl_$name.c"
  if ! "$CC" -std=c99 -Wall -Wextra -Werror -I"$ROOT/include" -c "$OUT/dbl_$name.c" -o "$OUT/dbl_$name.o" \
       > "$OUT/dbl_$name.c.log" 2>&1; then
    fail=$((fail + 1))
    echo "FAIL (double include): $name"
    head -8 "$OUT/dbl_$name.c.log"
  fi
done

echo
echo "=== headers: $total, failing: $fail ==="
if [ "$fail" -ne 0 ]; then
  echo "RESULT: FAIL -- $fail header check(s) failed"
  exit 1
fi
echo "RESULT: PASS -- every public header is self-contained (C99, C++11, double-include)"
