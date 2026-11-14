#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp287-final.log"
grep -E "rc=|enums scanned" "$LOG" | head -8

