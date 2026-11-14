#!/bin/bash
# A/B the branch-free fq_add/fq_sub against the ternary (cmov) form.
# Both variants are compiled from scratch copies; the real tree is untouched.
set -e
cd /mnt/f/AEAD
W=/tmp/ab
rm -rf "$W"; mkdir -p "$W"

cp src/soft/pq_mlkem.c "$W/ternary.c"
python3 - "$W/ternary.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old_add = """    uint32_t r = (uint32_t)a + (uint32_t)b;
    uint32_t ge = 0u - (r >= MLKEM_Q ? 1u : 0u);

    return (uint16_t)(((r - MLKEM_Q) & ge) | (r & ~ge));"""
new_add = """    uint32_t r = (uint32_t)a + (uint32_t)b;

    return (uint16_t)(r >= MLKEM_Q ? r - MLKEM_Q : r);"""
old_sub = """    uint32_t r = (uint32_t)a + (uint32_t)MLKEM_Q - (uint32_t)b;
    uint32_t ge = 0u - (a >= b ? 1u : 0u);

    return (uint16_t)((((uint32_t)a - (uint32_t)b) & ge) | (r & ~ge));"""
new_sub = """    return (uint16_t)(a >= b ? (uint32_t)a - (uint32_t)b
                             : (uint32_t)a + MLKEM_Q - (uint32_t)b);"""
assert old_add in s and old_sub in s
s = s.replace(old_add, new_add, 1).replace(old_sub, new_sub, 1)
open(p, "w").write(s)
PY

CFLAGS="-std=c99 -O3 -DNDEBUG -Iinclude -Isrc/core -Itests/harness"
for v in mask ternary; do
    src="src/soft/pq_mlkem.c"
    [ "$v" = ternary ] && src="$W/ternary.c"
    gcc $CFLAGS -o "$W/bench_$v" \
        tests/pq/bench_mlkem.c tests/harness/hexio.c \
        src/soft/pq_keccak.c "$src" src/core/aead_core.c \
        tests/pq/pq_stubs.c 2>/dev/null
done

for v in mask ternary; do
    echo "== $v (min of 10 runs)"
    bash tests/pq/kat/bench_min.sh 10 "$W/bench_$v"
done
