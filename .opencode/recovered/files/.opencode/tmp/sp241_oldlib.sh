#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-oldlib.log
: > "$LOG"

# The doc's numbers are dated 2026-10-22.  The oldest library available is
# 2026-10-21.  Re-run the fair probe against it: if it reproduces "slower",
# the doc's table is a stale measurement of a superseded library.
LIBS="
.opencode/tmp/b-cxx/inst/lib/libaead.a
.opencode/tmp/b-cxx/build/libaead.a
.opencode/tmp/extra/ship/libaead.a
.opencode/tmp/b-audit-seed-san/lib/libaead.a
.opencode/tmp/install/lib/libaead.a
build/wsl-release-native/libaead.a
"
for lib in $LIBS; do
  [ -f "$lib" ] || { echo "  SKIP (missing): $lib" >> "$LOG"; continue; }
  d=$(stat -c %y "$lib" | cut -d' ' -f1)
  gcc -std=c99 -O3 -Iinclude "$OUT/fair.c" "$lib" -lcrypto -o "$OUT/fair_old" > "$OUT/cc_old.log" 2>&1
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "  $d  $lib  cc FAILED" >> "$LOG"
    head -2 "$OUT/cc_old.log" >> "$LOG"
    continue
  fi
  echo "=== $d  $lib ===" >> "$LOG"
  timeout 200 "$OUT/fair_old" 2>&1 | grep -E 'Camellia|ARIA|3DES|SEED|RC2|MISMATCH' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

