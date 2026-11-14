#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-gap.log"
: > "$LOG"

echo "=== the coverage gate glob ===" >> "$LOG"
grep -n 'for d in' scripts/check-tree-coverage.sh | head -2 >> "$LOG"

echo >> "$LOG"
echo "=== scratch trees the gate cannot see ===" >> "$LOG"
for d in build/sp5-tls build/tls-legacy-fix build/async-usability build/sp5b-asio build/install-consume; do
  [ -f "$d/CMakeCache.txt" ] || continue
  reg=$(cd "$d" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
  rec=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$d/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)
  echo "  $d: registered=$reg recorded=$rec" >> "$LOG"
done

echo >> "$LOG"
echo "=== does the gate's glob match build/<name>? ===" >> "$LOG"
echo "  pattern: \"\${ROOT}\"/build-*/  and  \"\${ROOT}\"/build/wsl-*/" >> "$LOG"
for d in build/sp5-tls build/wsl-release-native build/async-usability; do
  case "$d" in
    */build-*/|*/build/wsl-*/) echo "  $d -> MATCHED" >> "$LOG" ;;
    *) echo "  $d -> NOT MATCHED" >> "$LOG" ;;
  esac
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

