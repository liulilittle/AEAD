#!/usr/bin/env bash
# SP237: prove the gate still detects a PARTIAL tree after the re-runs.
# Trim one tree's LastTest.log to fewer records than it registers -> PARTIAL.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp237-partial-mut.log
: > "$LOG"
LOGF=build-eddsa/Testing/Temporary/LastTest.log
cp "$LOGF" /mnt/f/AEAD/build/sp237-logs/build-eddsa.LastTest.log.mutbak

echo "=== baseline: 0 partial ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp237-cov-base.log 2>&1
echo "  EXIT=$?" >> "$LOG"
tail -1 build/sp237-cov-base.log >> "$LOG"

echo "=== keep only the first 3 test records of build-eddsa ===" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io, re
p='build-eddsa/Testing/Temporary/LastTest.log'
s=io.open(p,encoding='utf-8',errors='replace').read()
# Keep the header up to the first test line, then only 3 test records.
lines=s.splitlines(True)
head=[]; recs=[]
in_rec=False; cur=''
for l in lines:
    if re.match(r'^\d+/\d+ Test:', l):
        if cur: recs.append(cur)
        cur=l; in_rec=True
    elif in_rec:
        cur+=l
    else:
        head.append(l)
if cur: recs.append(cur)
print('  records found: %d' % len(recs))
io.open(p,'w',encoding='utf-8',newline='').write(''.join(head)+''.join(recs[:3]))
PY
timeout 300 bash scripts/check-tree-coverage.sh > build/sp237-cov-partial.log 2>&1
echo "  EXIT=$? (want 0: PARTIAL does not fail the gate)" >> "$LOG"
grep -E 'PARTIAL|RESULT|partial' build/sp237-cov-partial.log | tail -3 >> "$LOG"

echo "=== restore ===" >> "$LOG"
cp /mnt/f/AEAD/build/sp237-logs/build-eddsa.LastTest.log.mutbak "$LOGF"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp237-cov-restored.log 2>&1
echo "  EXIT=$?" >> "$LOG"
tail -1 build/sp237-cov-restored.log >> "$LOG"
echo "=== DONE" >> "$LOG"

