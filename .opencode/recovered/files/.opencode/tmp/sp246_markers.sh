#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-markers.log"
: > "$LOG"

run() {
  echo "--- $1 ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 560 bash $2 > $3 2>&1; echo EXIT=\$? >> $3" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched: $2" >> "$LOG"
}

run sp5-tls        "scripts/sp5-tls-gate.sh"        "build/sp246-sp5tls2.log"
run tls-legacy     "scripts/tls-legacy-gate.sh"     "build/sp246-tlslegacy2.log"
run async-usability "scripts/test-async-usability.sh" "build/sp246-async2.log"
echo "=== DONE (async) ===" >> "$LOG"
cat "$LOG"

