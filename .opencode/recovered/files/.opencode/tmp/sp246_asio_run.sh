#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-asio-run.log"
: > "$LOG"
setsid nohup bash -c 'cd /mnt/f/AEAD && timeout 560 bash scripts/test-tls-asio.sh > build/sp246-asio-gate.log 2>&1; echo EXIT=$? >> build/sp246-asio-gate.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched

