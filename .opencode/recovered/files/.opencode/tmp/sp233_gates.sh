#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
for f in scripts/tls-legacy-gate.sh scripts/sp5-tls-gate.sh; do
  if bash -n "$f"; then echo "OK   $f"; else echo "FAIL $f"; fi
done
echo "--- system openssl:"
openssl version 2>&1 | head -1
echo "--- legacy gate:"
timeout 900 bash scripts/tls-legacy-gate.sh > /mnt/f/AEAD/build/sp233-legacy-gate.log 2>&1
echo "  EXIT=$?"
tail -12 /mnt/f/AEAD/build/sp233-legacy-gate.log
echo "--- sp5 gate:"
timeout 900 bash scripts/sp5-tls-gate.sh > /mnt/f/AEAD/build/sp233-sp5-gate.log 2>&1
echo "  EXIT=$?"
tail -12 /mnt/f/AEAD/build/sp233-sp5-gate.log
echo "--- ALL-DONE"

