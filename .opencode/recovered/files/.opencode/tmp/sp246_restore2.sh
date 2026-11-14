#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-restore2.log"
: > "$LOG"

# sp5b-asio / sp5b-asio-off: built by test-tls-asio.sh (its BUILD_DIR default is
# build/sp5b-asio); tsan: built by build-wsl.sh-style configure.  Identify the
# producers from the scripts.
echo "=== which script builds each? ===" >> "$LOG"
grep -rn 'sp5b-asio' scripts/*.sh 2>/dev/null | head -5 >> "$LOG"
grep -rn 'tsan' scripts/build-wsl.sh scripts/*.sh 2>/dev/null | grep -iE 'BUILD_DIR=|build/' | head -5 >> "$LOG"

echo >> "$LOG"
echo "=== their CMakeCache toolchain/type ===" >> "$LOG"
for d in build/sp5b-asio build/sp5b-asio-off build/tsan; do
  echo "  $d:" >> "$LOG"
  grep -m2 -E 'CMAKE_BUILD_TYPE|CMAKE_C_COMPILER:|AEAD_BUILD_TESTS' "$d/CMakeCache.txt" 2>/dev/null | sed 's/^/    /' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

