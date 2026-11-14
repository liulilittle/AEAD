#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-restore4.log"
: > "$LOG"

# tsan and sp5b-asio-off have no dedicated gate that runs ctest; run their full
# suites directly (a full run leaves a COMPLETE record).
for d in build/tsan build/sp5b-asio-off; do
  echo "--- $d ---" >> "$LOG"
  setsid nohup bash -c "cd /mnt/f/AEAD/$d && ctest -j4 > /mnt/f/AEAD/build/sp246-$(basename $d).log 2>&1; echo EXIT=\$? >> /mnt/f/AEAD/build/sp246-$(basename $d).log" > /dev/null 2>&1 < /dev/null &
  sleep 2
  echo "  launched" >> "$LOG"
done
echo "=== DONE (async) ===" >> "$LOG"
cat "$LOG"

