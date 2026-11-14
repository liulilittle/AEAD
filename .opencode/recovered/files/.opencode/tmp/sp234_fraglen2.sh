#!/usr/bin/env bash
# SP234: with FRAG_MAX raised, does the extended test pass clean and catch the
# gcm-fragment-fold mutation?
set -u
cd /mnt/f/AEAD || exit 1
BUILD=build/wsl-release-native
EXE=$BUILD/tests/aead/test_aead_fragment_consistency
SRC=src/x86/gcm_vaes512.c
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp234-fraglen2.log
: > "$LOG"

echo "=== raise FRAG_MAX 1024 -> 8192" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='tests/aead/test_aead_fragment_consistency.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='#define FRAG_MAX 1024'
new='#define FRAG_MAX 8192'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,new))
print('FRAG_MAX raised')
PY
cmake --build "$BUILD" --target test_aead_fragment_consistency >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"
"$EXE" > "$LOG.base" 2>&1
echo "  baseline EXIT=$? (want 0)" >> "$LOG"
tail -2 "$LOG.base" >> "$LOG"

echo "=== apply the gcm-fragment-fold mutation" >> "$LOG"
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
grep -E 'FAIL|mismatch|failed at' "$LOG.mut" | head -4 >> "$LOG"

echo "=== restore the mutation" >> "$LOG"
cp .opencode/backups/gcm_vaes512.c.$TS.sp234 "$SRC" 2>/dev/null || \
  cp "$(ls -t .opencode/backups/gcm_vaes512.c.*.sp234 | head -1)" "$SRC"
cmake --build "$BUILD" --target test_aead_fragment_consistency >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"
"$EXE" > "$LOG.restored" 2>&1
echo "  restored EXIT=$? (want 0)" >> "$LOG"
tail -2 "$LOG.restored" >> "$LOG"
echo "=== DONE" >> "$LOG"

