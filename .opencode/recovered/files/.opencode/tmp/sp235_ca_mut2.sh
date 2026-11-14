#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
SRC=src/core/aead_ascon_internal.h
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp235-ca-mut2.log
: > "$LOG"
cp "$SRC" "$BK/aead_ascon_internal.h.$TS.sp235"

echo "=== mutate Ascon round constant 0xf0 -> 0xf1, rebuild x86 shipped" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='src/core/aead_ascon_internal.h'
s=io.open(p,encoding='utf-8',newline='').read()
old='        0xf0ull, 0xe1ull, 0xd2ull, 0xc3ull, 0xb4ull, 0xa5ull,'
new='        0xf1ull, 0xe1ull, 0xd2ull, 0xc3ull, 0xb4ull, 0xa5ull,'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('mutated')
PY
timeout 1200 ./scripts/build-wsl.sh release native --no-tests >> "$LOG" 2>&1
echo "  rebuild EXIT=$?" >> "$LOG"
timeout 900 bash scripts/cross-arch-identity.sh > build/sp235-ca-mut2-run.log 2>&1
echo "  mutated gate EXIT=$? (want non-zero)" >> "$LOG"
grep -E 'IDENTICAL|DIFFERS|RESULT' build/sp235-ca-mut2-run.log >> "$LOG"

echo "=== restore" >> "$LOG"
cp "$BK/aead_ascon_internal.h.$TS.sp235" "$SRC"
timeout 1200 ./scripts/build-wsl.sh release native --no-tests >> "$LOG" 2>&1
echo "  rebuild EXIT=$?" >> "$LOG"
timeout 900 bash scripts/cross-arch-identity.sh > build/sp235-ca-mut2-restore.log 2>&1
echo "  restored gate EXIT=$? (want 0)" >> "$LOG"
grep -E 'IDENTICAL|DIFFERS|RESULT' build/sp235-ca-mut2-restore.log >> "$LOG"
echo "=== DONE" >> "$LOG"

