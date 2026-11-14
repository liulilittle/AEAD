#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
python3 .opencode/tmp/sp240_fixrc_all.py
for f in scripts/tls12-interop.sh scripts/tls13-interop.sh scripts/tls12-resume-interop.sh; do
  bash -n "$f" && echo "  $f bash -n OK"
done
echo "--- verify no `local rc=` remains:"
grep -rn 'local rc=' scripts/ || echo "  none"

