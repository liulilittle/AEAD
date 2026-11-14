#!/usr/bin/env bash
# SP233 mutation testing: break a key determination in each generator and
# confirm the corresponding gate goes RED, then restore and confirm GREEN.
set -u
cd /mnt/f/AEAD || exit 1
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp233-mutation.log
: > "$LOG"

cp scripts/gen_tls10_vectors.py "$BK/gen_tls10_vectors.py.$TS.sp233"
cp scripts/gen_sp5_tls_vectors.py "$BK/gen_sp5_tls_vectors.py.$TS.sp233"

echo "=== baseline: both composition headers byte-match" >> "$LOG"
python3 scripts/gen_tls10_vectors.py | diff -q - tests/api/tls_legacy_vectors.h >> "$LOG" 2>&1
echo "  tls10 baseline diff rc=$?" >> "$LOG"
python3 scripts/gen_sp5_tls_vectors.py | diff -q - tests/api/sp5_tls_vectors.h >> "$LOG" 2>&1
echo "  sp5  baseline diff rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== MUTATION A: gen_tls10_vectors.py PRF secret split -> no split" >> "$LOG"
python3 - <<'PY'
import io
p='scripts/gen_tls10_vectors.py'
s=io.open(p,encoding='utf-8',newline='').read()
old='    half = (len(secret) + 1) // 2'
new='    half = len(secret)  # MUTATION: no split'
assert s.count(old)==1
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('  mutated')
PY
python3 scripts/gen_tls10_vectors.py | diff -q - tests/api/tls_legacy_vectors.h >> "$LOG" 2>&1
echo "  tls10 mutated diff rc=$? (want non-zero)" >> "$LOG"
timeout 900 bash scripts/tls-legacy-gate.sh > build/sp233-mutA-gate.log 2>&1
echo "  legacy gate EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'GATE FAIL|composition vectors' build/sp233-mutA-gate.log | tail -2 >> "$LOG"
cp "$BK/gen_tls10_vectors.py.$TS.sp233" scripts/gen_tls10_vectors.py
echo "  restored" >> "$LOG"

echo >> "$LOG"
echo "=== MUTATION B: gen_sp5_tls_vectors.py exporter label -> wrong label" >> "$LOG"
python3 - <<'PY'
import io
p='scripts/gen_sp5_tls_vectors.py'
s=io.open(p,encoding='utf-8',newline='').read()
old='LABEL = b"tctp-data-v1"'
new='LABEL = b"tctp-data-v2"  # MUTATION'
assert s.count(old)==1
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('  mutated')
PY
python3 scripts/gen_sp5_tls_vectors.py | diff -q - tests/api/sp5_tls_vectors.h >> "$LOG" 2>&1
echo "  sp5 mutated diff rc=$? (want non-zero)" >> "$LOG"
timeout 900 bash scripts/sp5-tls-gate.sh > build/sp233-mutB-gate.log 2>&1
echo "  sp5 gate EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'GATE FAIL|composition vectors' build/sp233-mutB-gate.log | tail -2 >> "$LOG"
cp "$BK/gen_sp5_tls_vectors.py.$TS.sp233" scripts/gen_sp5_tls_vectors.py
echo "  restored" >> "$LOG"

echo >> "$LOG"
echo "=== RESTORED: both gates must pass" >> "$LOG"
python3 scripts/gen_tls10_vectors.py | diff -q - tests/api/tls_legacy_vectors.h >> "$LOG" 2>&1
echo "  tls10 diff rc=$?" >> "$LOG"
python3 scripts/gen_sp5_tls_vectors.py | diff -q - tests/api/sp5_tls_vectors.h >> "$LOG" 2>&1
echo "  sp5  diff rc=$?" >> "$LOG"
timeout 900 bash scripts/tls-legacy-gate.sh > build/sp233-restored-legacy.log 2>&1
echo "  legacy gate EXIT=$?" >> "$LOG"
timeout 900 bash scripts/sp5-tls-gate.sh > build/sp233-restored-sp5.log 2>&1
echo "  sp5 gate EXIT=$?" >> "$LOG"
echo "=== DONE" >> "$LOG"

