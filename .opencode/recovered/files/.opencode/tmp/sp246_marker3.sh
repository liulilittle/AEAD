#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-marker3.log"
: > "$LOG"

# Re-run the async gate alone, then inspect marker + log together.
setsid nohup bash -c 'cd /mnt/f/AEAD && timeout 560 bash scripts/test-async-usability.sh > build/sp246-async3.log 2>&1; echo EXIT=$? >> build/sp246-async3.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched
cat "$LOG"

