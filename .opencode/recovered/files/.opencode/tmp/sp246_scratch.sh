#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-scratch.log"
: > "$LOG"

echo "=== scratch trees (used by -R gates) ===" >> "$LOG"
for d in build/sp5-tls build/tls-legacy-fix build/async-usability build/sp5b-asio build/sp26-des build/install-consume; do
  if [ -d "$d" ]; then
    if [ -f "$d/CMakeCache.txt" ]; then
      n=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$d/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)
      echo "  $d: configured, recorded=$n" >> "$LOG"
    else
      echo "  $d: dir exists, no CMakeCache" >> "$LOG"
    fi
  else
    echo "  $d: (absent)" >> "$LOG"
  fi
done

echo >> "$LOG"
echo "=== are any of them matched by the coverage gate glob? ===" >> "$LOG"
for d in build/sp5-tls build/tls-legacy-fix build/async-usability build/sp5b-asio; do
  case "$d" in
    build/*/ ) echo "  $d -> MATCHES */build-*/ ? $([ -d "$d" ] && echo yes || echo no)" >> "$LOG" ;;
    * ) echo "  $d -> not matched by build-*/ (needs build-NAME form)" >> "$LOG" ;;
  esac
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

