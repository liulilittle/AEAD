#!/usr/bin/env bash
# SP236: prove the new SLOW rule is what makes test_aead_openssl_diff pass the
# matrix.  Remove the rule -> the case must TIMEOUT and the run must FAIL.
set -u
cd /mnt/f/AEAD || exit 1
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp236-expect-mut.log
: > "$LOG"
cp tests/qemu-matrix.expect "$BK/qemu-matrix.expect.$TS.sp236"

echo "=== run only test_aead_openssl_diff, with the rule present" >> "$LOG"
timeout 900 bash scripts/qemu-matrix.sh --only 'test_aead_openssl_diff' \
    --backends soft --timeout 120 > build/sp236-em-with.log 2>&1
echo "  EXIT=$? (want 0)" >> "$LOG"
grep -E 'SLOW|TIMEOUT|RESULT' build/sp236-em-with.log | tail -4 >> "$LOG"

echo "=== remove the rule and rerun the same cell" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='tests/qemu-matrix.expect'
s=io.open(p,encoding='utf-8',newline='').read()
old='test_aead_openssl_diff  qemu64,Nehalem,Westmere,Haswell,Skylake-Client,Skylake-Server,max  SLOW\n'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,''))
print('rule removed')
PY
timeout 900 bash scripts/qemu-matrix.sh --only 'test_aead_openssl_diff' \
    --backends soft --timeout 120 > build/sp236-em-without.log 2>&1
echo "  EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'SLOW|TIMEOUT|RESULT|failed' build/sp236-em-without.log | tail -5 >> "$LOG"

echo "=== restore the rule" >> "$LOG"
cp "$BK/qemu-matrix.expect.$TS.sp236" tests/qemu-matrix.expect
grep -c 'test_aead_openssl_diff' tests/qemu-matrix.expect >> "$LOG"
echo "=== DONE" >> "$LOG"

