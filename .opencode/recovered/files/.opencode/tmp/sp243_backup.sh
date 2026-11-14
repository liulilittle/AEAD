#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
TS=$(date +%Y%m%d-%H%M%S)
cp scripts/perf-floor-gate.sh ".opencode/backups/perf-floor-gate.sh.${TS}"
ls -la .opencode/backups/ | grep "${TS}"

