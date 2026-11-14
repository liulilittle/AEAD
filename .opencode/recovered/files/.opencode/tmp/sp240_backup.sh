#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
TS=$(date +%Y%m%d-%H%M%S)
cp scripts/check-tree-coverage.sh ".opencode/backups/check-tree-coverage.sh.${TS}"
cp scripts/build-all.sh ".opencode/backups/build-all.sh.${TS}"
ls -la .opencode/backups/ | grep "${TS}"

