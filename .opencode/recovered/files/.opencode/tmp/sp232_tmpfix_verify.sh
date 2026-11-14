#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=/mnt/f/AEAD/build/sp232-tmpfix-verify.log
: > "$OUT"

echo "### perf-floor-gate.sh --selftest" >> "$OUT"
timeout 600 bash scripts/perf-floor-gate.sh --selftest >> "$OUT" 2>&1
echo "  EXIT=$?" >> "$OUT"

echo "### ed25519 ct_negative_control.sh" >> "$OUT"
timeout 300 bash scripts/ed25519/ct_negative_control.sh >> "$OUT" 2>&1
echo "  EXIT=$?" >> "$OUT"

echo "### verify-s390x-gate.sh (preflight only: does it find WORK?)" >> "$OUT"
timeout 60 bash -c 'ROOT=/mnt/f/AEAD; mkdir -p "$ROOT/.opencode/tmp"; d=$(mktemp -d "$ROOT/.opencode/tmp/aead-s390x-gate.XXXXXX") && echo "  mktemp OK: $d"' >> "$OUT" 2>&1
echo "  EXIT=$?" >> "$OUT"

echo "### ALL-DONE" >> "$OUT"

