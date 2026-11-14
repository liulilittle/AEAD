#!/usr/bin/env bash
# Run the ASan/UBSan ML-DSA suite with a configurable stress round count and
# report any sanitizer diagnostic.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/mldsa_san.log
MLDSA_STRESS_ROUNDS="${1:-6000}" bash tests/pq/build_mldsa_sanitize.sh >"$LOG" 2>&1
rc=$?
echo "exit=$rc"
echo "--- sanitizer diagnostics (empty means clean) ---"
grep -E 'ERROR: (AddressSanitizer|LeakSanitizer)|runtime error|SUMMARY:' "$LOG" || true
echo "--- results ---"
grep -E 'failures|harness:' "$LOG" || true
exit $rc
