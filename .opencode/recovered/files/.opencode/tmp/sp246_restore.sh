#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-restore.log"
: > "$LOG"

# These six trees were clobbered by my own `ctest -N` probes.  Each has an
# owning gate that runs its suite; run those gates to restore the records.
run() {
  echo "--- $1 ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD && timeout 560 bash $2 > $3 2>&1; echo EXIT=\$? >> $3" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched: $2" >> "$LOG"
}

run async-usability "scripts/test-async-usability.sh" "build/sp246-async.log"
run sp5-tls         "scripts/sp5-tls-gate.sh"        "build/sp246-sp5tls.log"
run tls-legacy-fix  "scripts/tls-legacy-gate.sh"     "build/sp246-tlslegacy.log"
echo "=== launched 3 (sp5b-asio/sp5b-asio-off/tsan handled next) ===" >> "$LOG"
cat "$LOG"

