#!/usr/bin/env bash
# SP235 mutation test for cross-arch-identity.sh: mutate a SHA-256 round
# constant, rebuild ONLY the x86 shipped tree, and require the gate to report
# DIFFERS.  Restore and require PASS.
set -u
cd /mnt/f/AEAD || exit 1
SRC=src/soft/sha256_soft.c
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp235-crossarch-mut.log
: > "$LOG"

cp "$SRC" "$BK/sha256_soft.c.$TS.sp235"

echo "=== baseline" >> "$LOG"
timeout 900 bash scripts/cross-arch-identity.sh > build/sp235-ca-base.log 2>&1
echo "  baseline EXIT=$? (want 0)" >> "$LOG"
grep -E 'IDENTICAL|DIFFERS|RESULT' build/sp235-ca-base.log >> "$LOG"

echo "=== mutate SHA-256 K[0] and rebuild the x86 shipped tree" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='src/soft/sha256_soft.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,'
new='    0x428a2f99u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('mutated')
PY
timeout 1200 ./scripts/build-wsl.sh release native --no-tests >> "$LOG" 2>&1
echo "  rebuild EXIT=$?" >> "$LOG"

timeout 900 bash scripts/cross-arch-identity.sh > build/sp235-ca-mut.log 2>&1
echo "  mutated EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'IDENTICAL|DIFFERS|RESULT' build/sp235-ca-mut.log >> "$LOG"

echo "=== restore" >> "$LOG"
cp "$BK/sha256_soft.c.$TS.sp235" "$SRC"
timeout 1200 ./scripts/build-wsl.sh release native --no-tests >> "$LOG" 2>&1
echo "  rebuild EXIT=$?" >> "$LOG"
timeout 900 bash scripts/cross-arch-identity.sh > build/sp235-ca-restored.log 2>&1
echo "  restored EXIT=$? (want 0)" >> "$LOG"
grep -E 'IDENTICAL|DIFFERS|RESULT' build/sp235-ca-restored.log >> "$LOG"
echo "=== DONE" >> "$LOG"

