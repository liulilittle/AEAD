#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-fairness.log
: > "$LOG"

# Which harness does the doc's section 9 actually tell the reader to run?
echo "=== what docs/performance.md section 9.3 tells the reader to run ===" >> "$LOG"
grep -n -A6 '9.3 Reproduce' docs/performance.md >> "$LOG"

echo >> "$LOG"
echo "=== bench_p10.sh: does it use the same harness as bench_phase10.c? ===" >> "$LOG"
grep -n 'bench_phase10\|bench_new\|ossl_ecb\|EVP_CIPHER_CTX_new' .opencode/tmp/bench_p10.sh 2>/dev/null | head -10 >> "$LOG"

echo >> "$LOG"
echo "=== the doc-era harness's OpenSSL callback (timed region) ===" >> "$LOG"
sed -n '169,183p' .opencode/tmp/bench_phase10.c >> "$LOG"

echo >> "$LOG"
echo "=== the current script's OpenSSL preparation (outside timer) ===" >> "$LOG"
sed -n '72,95p' .opencode/tmp/bench_ratio.sh >> "$LOG"

echo >> "$LOG"
echo "=== conclusion ===" >> "$LOG"
echo "The two harnesses differ in WHERE the OpenSSL context is built:" >> "$LOG"
echo "  bench_phase10.c (doc-era):  inside the timed region (new+init+update+final+free)" >> "$LOG"
echo "  bench_ratio.sh (current):   outside the timer (pre-built, only update timed)" >> "$LOG"
echo "The doc's section 9 numbers came from the former; the doc's own 9.3" >> "$LOG"
echo "Reproduce command points at the latter, so the two cannot be compared." >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

