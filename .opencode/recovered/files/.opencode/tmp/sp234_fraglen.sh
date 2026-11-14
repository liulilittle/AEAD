#!/usr/bin/env bash
# SP234: prove that aead_fragment_consistency's 1024-byte ceiling is why the
# gcm-fragment-fold mutation is invisible, and that extending it catches the defect.
set -u
cd /mnt/f/AEAD || exit 1
BUILD=build/wsl-release-native
EXE=$BUILD/tests/aead/test_aead_fragment_consistency
SRC=src/x86/gcm_vaes512.c
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp234-fraglen.log
: > "$LOG"

cp tests/aead/test_aead_fragment_consistency.c "$BK/test_aead_fragment_consistency.c.$TS.sp234"
cp "$SRC" "$BK/gcm_vaes512.c.$TS.sp234"

echo "=== 1. extend g_lens with 3584/4096/8192 (the fused tailed threshold)" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='tests/aead/test_aead_fragment_consistency.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='    1u, 16u, 17u, 32u, 63u, 64u, 65u, 160u, 256u, 511u, 512u, 1024u'
new='    1u, 16u, 17u, 32u, 63u, 64u, 65u, 160u, 256u, 511u, 512u, 1024u,\n    3584u, 4096u, 8192u'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('extended')
PY
cmake --build "$BUILD" --target test_aead_fragment_consistency >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"
"$EXE" > "$LOG.base" 2>&1
echo "  baseline (no mutation) EXIT=$? (want 0)" >> "$LOG"

echo "=== 2. apply the gcm-fragment-fold mutation" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='src/x86/gcm_vaes512.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='            p0 = aead_gv_rev512(b0);'
new=old+'\n            p0 = _mm512_xor_si512(p0, _mm512_set1_epi32(1));'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('mutated')
PY
cmake --build "$BUILD" --target test_aead_fragment_consistency >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"
"$EXE" > "$LOG.mut" 2>&1
echo "  mutated EXIT=$? (want non-zero)" >> "$LOG"
tail -3 "$LOG.mut" >> "$LOG"

echo "=== 3. restore the mutation" >> "$LOG"
cp "$BK/gcm_vaes512.c.$TS.sp234" "$SRC"
cmake --build "$BUILD" --target test_aead_fragment_consistency >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"
"$EXE" > "$LOG.restored" 2>&1
echo "  restored EXIT=$? (want 0)" >> "$LOG"
echo "=== DONE" >> "$LOG"

