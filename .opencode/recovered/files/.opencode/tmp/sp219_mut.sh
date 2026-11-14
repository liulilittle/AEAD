#!/usr/bin/env bash
# SP219 mutation test: each fix must be load bearing.
#
# For every repair, undo it, rebuild ONLY the affected object, and require the
# build to fail; restore and require it to succeed.  Object-level rebuilds keep
# this fast (a full clang build is ~4 minutes).
set -u
cd /mnt/f/AEAD || exit 1

CLANG=build/wsl-release-native-clang
GCC=build-deliver
bad=0

obj() { # tree, source basename
    echo "CMakeFiles/aead.dir/src/x86/$2.o"
}

mutate() {
    # name, file, old, new, tree, object-source
    name="$1"; file="$2"; old="$3"; new="$4"; tree="$5"; src="$6"
    python3 - "$file" "$old" "$new" <<'PY'
import io, sys
p, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
s = io.open(p, encoding='utf-8', newline='').read()
if old not in s:
    print('ANCHOR MISSING'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
PY
    if [ $? -ne 0 ]; then echo "SKIP $name (anchor)"; bad=$((bad+1)); return; fi
    o=$(obj "$tree" "$src")
    if ninja -C "$tree" "$o" >".opencode/tmp/sp219-mut-$name.log" 2>&1; then
        echo "SURVIVED $name  <-- the fix is not load bearing"
        bad=$((bad+1))
    else
        echo "RED      $name  $(grep -cE 'error:|FAILED' ".opencode/tmp/sp219-mut-$name.log") diagnostic line(s)"
    fi
    cp ".opencode/backups/sp219/$(basename "$file").sp219-after" "$file" 2>/dev/null
}

# (a) the CAM_SLLI16 macro: the unsigned spelling breaks GCC.
mutate 'camellia-gcc-signconv' src/x86/camellia_gfni512.c \
    '    __m512i slli = CAM_SLLI16(x, n);
    __m512i srli = CAM_SRLI16(x, 8u - n);' \
    '    __m512i slli = _mm512_slli_epi16(x, n);
    __m512i srli = _mm512_srli_epi16(x, 8u - n);' \
    "$GCC" camellia_gfni512.c

# (b) missing trailing newline breaks clang.
mutate 'idea-no-newline' src/x86/idea_avx2.c \
    '}
' '}' \
    "$CLANG" idea_avx2.c

# (c) the unused-function annotation.
mutate 'seed-unused-attr' src/x86/aesni_seed.c \
    'static inline __m128i SEED_MAYBE_UNUSED seed_s0(__m128i x)' \
    'static inline __m128i seed_s0(__m128i x)' \
    "$CLANG" aesni_seed.c

# (d) the RC2 immediate: a variable lane index must not compile.
mutate 'rc2-variable-immediate' src/x86/rc2_body.inc \
    '    v = _mm512_inserti32x4(v, part[1][w], 1);' \
    '    v = _mm512_inserti32x4(v, part[w], (unsigned)w);' \
    "$CLANG" rc2_avx512.c

echo "--- green after restore"
for spec in "$GCC:camellia_gfni512.c" "$CLANG:idea_avx2.c" \
            "$CLANG:aesni_seed.c" "$CLANG:rc2_avx512.c"; do
    t=${spec%%:*}; s=${spec##*:}
    if ninja -C "$t" "$(obj "$t" "$s")" >>".opencode/tmp/sp219-mut-green.log" 2>&1; then
        echo "GREEN    $t $s"
    else
        echo "STILL RED $t $s"; bad=$((bad+1))
    fi
done
echo "MUTATION RESULT: $([ "$bad" -eq 0 ] && echo PASS || echo "FAIL ($bad)")"
exit "$bad"

