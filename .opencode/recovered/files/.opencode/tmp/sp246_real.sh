#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-real.log"
: > "$LOG"

# Distinguish "never run" from "clobbered by my ctest -N probes": the ctest -N
# wrapper leaves an empty Start/End shell, whereas a never-run tree has no log
# at all (or one from an older real run).
for d in build/async-usability build/sp5-tls build/sp5b-asio-off build/sp5b-asio build/tls-legacy-fix build/tsan; do
  [ -d "$d" ] || { echo "  $d: absent" >> "$LOG"; continue; }
  LT="$d/Testing/Temporary/LastTest.log"
  if [ ! -f "$LT" ]; then
    echo "  $d: NO LOG AT ALL (never run, or cleaned)" >> "$LOG"
    continue
  fi
  bytes=$(stat -c %s "$LT")
  rec=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)
  echo "  $d: bytes=$bytes recorded=$rec mtime=$(stat -c %y "$LT" | cut -d. -f1)" >> "$LOG"
done

echo >> "$LOG"
echo "=== build/*.log evidence (SP218/SP231 style) ===" >> "$LOG"
ls -la build/*.log 2>/dev/null | grep -iE 'async|sp5|tls-legacy|tsan' | head -8 >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

