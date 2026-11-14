#!/bin/bash
# oracle-selfcheck.sh -- run N random cases for every algorithm the oracle knows
# and verify that each one either succeeds (with the mandatory internal
# round-trip self-check) or is reported as a documented "unsupported" feature of
# the local OpenSSL build.
#
# Usage: scripts/oracle-selfcheck.sh [N] [seed]
set -u
cd "$(dirname "$0")/../tests/oracle" || exit 2
N=${1:-200}
SEED=${2:-12345}
fail=0

for a in $(./ossl_oracle --list); do
  out=$(./ossl_oracle --repeat "$N" --seed "$SEED" --algo "$a")
  total=$(printf '%s\n' "$out" | wc -l)
  ok=$(printf '%s\n' "$out" | grep -c '^OK ')
  unsup=$(printf '%s\n' "$out" | grep -c '^ERR unsupported')
  err=$((total - ok - unsup))
  sc=$(printf '%s\n' "$out" | grep -c 'selfcheck')
  if [ "$unsup" -eq "$total" ] && [ "$total" -gt 0 ]; then
    status="UNSUPPORTED"
  elif [ "$err" -eq 0 ] && [ "$sc" -eq 0 ]; then
    status="PASS"
  else
    status="FAIL"
    fail=1
  fi
  printf '%-20s %-12s total=%-5s ok=%-5s unsupported=%-5s other_err=%-4s selfcheck=%s\n' \
    "$a" "$status" "$total" "$ok" "$unsup" "$err" "$sc"
  if [ "$err" -ne 0 ] || [ "$sc" -ne 0 ]; then
    printf '%s\n' "$out" | grep '^ERR ' | grep -v '^ERR unsupported' | sort | uniq -c | head -5
  fi
done
echo "FAIL=$fail"
exit "$fail"
