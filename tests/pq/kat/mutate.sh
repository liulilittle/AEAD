#!/bin/bash
# Mutation red proofs for the ML-KEM KAT.
#
# Each mutation is applied to a scratch copy of the sources, the test is built
# against it, and the test must FAIL.  The real tree is never modified.
set -u
cd /mnt/f/AEAD

WORK=/tmp/mut
rm -rf "$WORK"
mkdir -p "$WORK"

run_mut() {
    local name="$1" file="$2" from="$3" to="$4"
    local src="$WORK/$name"
    mkdir -p "$src"
    cp -r include src tests "$src"/ 2>/dev/null
    rm -rf "$src"/src/x86 "$src"/src/arm
    python3 - "$src/$file" "$from" "$to" <<'PY'
import sys
path, frm, to = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(path).read()
assert frm in s, "pattern not found: " + frm
s = s.replace(frm, to, 1)
open(path, "w").write(s)
PY
    gcc -std=c99 -O2 -I"$src/include" -I"$src/src/core" -I"$src/tests" \
        -I"$src/tests/harness" -I"$src/tests/pq" \
        -o "$WORK/$name.bin" \
        "$src/tests/pq/test_mlkem.c" "$src/tests/pq/pq_stubs.c" \
        "$src/tests/harness/runner.c" "$src/tests/harness/hexio.c" \
        "$src/tests/harness/backend_log.c" \
        "$src/src/soft/pq_keccak.c" "$src/src/soft/pq_mlkem.c" \
        "$src/src/core/aead_core.c" 2>/dev/null
    if [ ! -x "$WORK/$name.bin" ]; then
        echo "$name: BUILD FAILED"
        return 1
    fi
    out=$("$WORK/$name.bin" 2>&1)
    rc=$?
    if [ $rc -ne 0 ]; then
        echo "$name: RED (exit $rc)"
        echo "$out" | grep -E '^\[  FAILED|failed check' | head -4
        return 0
    fi
    echo "$name: GREEN (mutation NOT detected)"
    return 1
}

fails=0
echo "== mutation 1: NTT zeta base changed 17 -> 18"
run_mut zeta src/soft/pq_mlkem.c \
    "      17, 3312, 2761,  568,  583, 2746, 2649,  680," \
    "      18, 3312, 2761,  568,  583, 2746, 2649,  680," || fails=$((fails+1))

echo "== mutation 2: Compress_d rounding term q/2 -> q/2 - 1"
run_mut round src/soft/pq_mlkem.c \
    "    uint32_t t = (((uint32_t)x << d) + (MLKEM_Q / 2u)) / MLKEM_Q;" \
    "    uint32_t t = (((uint32_t)x << d) + (MLKEM_Q / 2u) - 1u) / MLKEM_Q;" || fails=$((fails+1))

echo "== mutation 3: keygen domain separation byte k dropped (d || 0)"
run_mut domain src/soft/pq_mlkem.c \
    "    gin[MLKEM_SEED] = (uint8_t)p->k;" \
    "    gin[MLKEM_SEED] = 0u;" || fails=$((fails+1))

echo
if [ $fails -eq 0 ]; then
    echo "ALL MUTATIONS RED"
else
    echo "$fails MUTATION(S) NOT DETECTED"
fi
exit $fails
