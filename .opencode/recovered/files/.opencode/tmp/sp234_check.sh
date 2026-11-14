#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
files=(
  scripts/aead-mutation.sh
  scripts/digest-mutation.sh
  scripts/gen-vectors.sh
  scripts/oracle-diff.sh
  scripts/qemu-matrix.sh
  scripts/qemu-smoke.sh
  scripts/ssl3-interop.sh
  scripts/tls12-resume-interop.sh
)
fail=0
for f in "${files[@]}"; do
  if bash -n "$f"; then echo "OK   $f"; else echo "FAIL $f"; fail=1; fi
done
echo "--- residual mktemp not under .opencode/tmp:"
python3 .opencode/tmp/sp234_mktemp.py
exit $fail

