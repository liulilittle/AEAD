#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-restore3.log"
: > "$LOG"

run() {
  echo "--- $1 ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 560 bash $2 > $3 2>&1; echo EXIT=\$? >> $3" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched: $2" >> "$LOG"
}

run sp5b-asio     "scripts/test-tls-asio.sh"  "build/sp246-sp5basio.log"
run tsan          "scripts/thread-safety.sh"  "build/sp246-tsan.log"
echo "=== launched (sp5b-asio-off has no dedicated gate; see next) ===" >> "$LOG"
cat "$LOG"

