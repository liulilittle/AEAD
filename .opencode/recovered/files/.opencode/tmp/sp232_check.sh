#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
files=(
  scripts/perf-floor-gate.sh
  scripts/verify-s390x-gate.sh
  scripts/ed25519/ct_negative_control.sh
  scripts/ed25519/interop.sh
  scripts/ed25519/redgreen.sh
)
fail=0
for f in "${files[@]}"; do
  if bash -n "$f"; then
    echo "OK   $f"
  else
    echo "FAIL $f"; fail=1
  fi
done
echo "--- residual /tmp in scripts (excluding comments):"
grep -rn '/tmp' scripts --include='*.sh' --include='*.py' | grep -v '^\s*#' | grep -vE '#.*(/tmp)' || echo "  none"
exit $fail

