#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
for f in scripts/ed25519/ct_negative_control.sh scripts/ed25519/interop.sh scripts/ed25519/redgreen.sh; do
  if bash -n "$f"; then echo "OK   $f"; else echo "FAIL $f"; fi
done
echo "### run ct_negative_control.sh with the corrected default"
timeout 300 bash scripts/ed25519/ct_negative_control.sh > /mnt/f/AEAD/build/sp232-ed-leaky.log 2>&1
echo "  EXIT=$?"
tail -12 /mnt/f/AEAD/build/sp232-ed-leaky.log

