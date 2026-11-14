#!/usr/bin/env bash
# SP232: run every TLS interop / legacy gate end to end and record the verdict.
set -u
cd /mnt/f/AEAD || exit 1
OUT=/mnt/f/AEAD/build/sp232-tls-gates.log
: > "$OUT"

gates=(
  scripts/tls12-interop.sh
  scripts/tls13-interop.sh
  scripts/tls12-psk-interop.sh
  scripts/tls12-resume-interop.sh
  scripts/ssl3-interop.sh
  scripts/tls-legacy-gate.sh
  scripts/sp5-tls-gate.sh
  scripts/test-tls-asio.sh
)

for g in "${gates[@]}"; do
  echo "########## $(date -u +%H:%M:%S) $g" >> "$OUT"
  if [ ! -x "$g" ]; then
    echo "  SKIP (not executable or missing)" >> "$OUT"
    continue
  fi
  timeout 900 bash "$g" >> "$OUT" 2>&1
  rc=$?
  echo "  EXIT=$rc" >> "$OUT"
done
echo "########## ALL-DONE $(date -u +%H:%M:%S)" >> "$OUT"

