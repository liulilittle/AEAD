#!/bin/bash
#
# Four SLH-DSA mutation red proofs, judged by the ACVP KAT (not by a round
# trip).  Each mutation is a single semantic change to src/soft/pq_slhdsa.c;
# the KAT must fail for every one of them, otherwise the KAT does not actually
# pin the algorithm.
#
# The mutations run on a private copy of the tree under .opencode/tmp/mut-slh
# so the real sources are never touched (the workspace is shared with other
# agents and is deliberately uncommitted).
#
# Usage: bash tests/pq/kat/mutate_slhdsa.sh
#
set -u
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
WORK="$ROOT/.opencode/tmp/mut-slh"
LOG="$WORK/log.txt"

mkdir -p "$WORK"
: > "$LOG"

pass=0
fail=0

# run_mutation <name> <python-patch-expression-description> <patch-script>
run_mutation() {
    local name="$1"
    local patch="$2"
    local dir="$WORK/$name"

    rm -rf "$dir"
    mkdir -p "$dir/src/soft" "$dir/src/core" "$dir/include" "$dir/tests/pq" \
             "$dir/tests/harness"

    cp "$ROOT/src/soft/pq_slhdsa.c" "$dir/src/soft/pq_slhdsa.c"
    cp "$ROOT/src/soft/pq_keccak.c" "$dir/src/soft/pq_keccak.c"
    cp "$ROOT/src/soft/sha256_soft.c" "$dir/src/soft/sha256_soft.c"
    cp "$ROOT/src/soft/sha512_soft.c" "$dir/src/soft/sha512_soft.c"
    cp "$ROOT/src/core/aead_core.c" "$dir/src/core/aead_core.c"
    cp "$ROOT/src/core/"*.h "$dir/src/core/"
    cp "$ROOT/include/aead/"*.h "$dir/include/"
    cp "$ROOT/tests/pq/kat_slhdsa.h" "$dir/tests/pq/kat_slhdsa.h"
    cp "$ROOT/tests/pq/kat/kat_probe.c" "$dir/tests/pq/kat_probe.c"
    cp "$ROOT/tests/harness/hexio.c" "$dir/tests/harness/hexio.c"
    cp "$ROOT/tests/harness/hexio.h" "$dir/tests/harness/hexio.h"

    # Local stubs: the probe links sha256_soft.c (which owns
    # aead_soft_selftest) but not the AES backends, so only the AES kernels
    # that selftest references need stand-ins.
    cat > "$dir/tests/pq/stub_local.c" <<'STUB'
#include "aead_soft_internal.h"

int aead_backend_available(aead_backend backend) { (void)backend; return 0; }
aead_backend aead_cpu_forced_get(void) { return AEAD_BACKEND_AUTO; }
void aead_aes_expand_key(uint8_t *rk, const uint8_t *key, size_t key_len,
                         unsigned *rounds)
{
    (void)rk; (void)key; (void)key_len; *rounds = 0u;
}
void aead_aes_encrypt_block_soft(uint8_t *out, const uint8_t *in,
                                 const uint8_t *rk, unsigned rounds)
{
    (void)out; (void)in; (void)rk; (void)rounds;
}
void aead_aes_decrypt_block_soft(uint8_t *out, const uint8_t *in,
                                 const uint8_t *rk, unsigned rounds)
{
    (void)out; (void)in; (void)rk; (void)rounds;
}
STUB

    ( cd "$dir" && python3 "$patch" ) || {
        echo "MUTATION $name: patch failed" | tee -a "$LOG"
        fail=$((fail + 1))
        return
    }

    if ! gcc -std=c99 -O2 -Iinclude -Isrc/core -Itests/harness \
            -o "$dir/kat_probe" \
            "$dir/tests/pq/kat_probe.c" "$dir/tests/pq/stub_local.c" \
            "$dir/tests/harness/hexio.c" \
            "$dir/src/soft/pq_slhdsa.c" "$dir/src/soft/pq_keccak.c" \
            "$dir/src/soft/sha256_soft.c" "$dir/src/soft/sha512_soft.c" \
            "$dir/src/core/aead_core.c" > "$dir/build.log" 2>&1; then
        echo "MUTATION $name: BUILD FAILED (counts as red)" | tee -a "$LOG"
        pass=$((pass + 1))
        return
    fi

    if "$dir/kat_probe" > "$dir/run.log" 2>&1; then
        echo "MUTATION $name: KAT PASSED  <-- KAT DID NOT CATCH IT" | tee -a "$LOG"
        fail=$((fail + 1))
    else
        echo "MUTATION $name: KAT FAILED (red proof ok)" | tee -a "$LOG"
        grep -m2 -E 'MISMATCH|FAIL|fail' "$dir/run.log" | sed 's/^/    /' | tee -a "$LOG"
        pass=$((pass + 1))
    fi
}

# 1. ADRS field offset: move the keypair address 1 byte earlier.
cat > "$WORK/mut_adrs.py" <<'EOF'
p = 'src/soft/pq_slhdsa.c'
s = open(p, encoding='utf-8').read()
old = '#define SLH_SHA2_OFF_KP      10u'
new = '#define SLH_SHA2_OFF_KP      9u'
assert old in s
open(p, 'w', encoding='utf-8').write(s.replace(old, new))
EOF

# 2. WOTS+ chain length: stop every chain one step early (w = 16 -> 15 hash
#    steps per chain).  This is the chain-length parameter of FIPS-205
#    Algorithm 6, not a loop-guard change: slh_gen_chain's `i < 16` bound is
#    never reached because start + steps == 15 by construction, so mutating
#    that guard would be a no-op and would prove nothing.
cat > "$WORK/mut_chain.py" <<'EOF'
p = 'src/soft/pq_slhdsa.c'
s = open(p, encoding='utf-8').read()
old = """            if (k == 15u) {
                break;
            }"""
new = """            if (k == 14u) {
                break;
            }"""
assert old in s
open(p, 'w', encoding='utf-8').write(s.replace(old, new))
EOF

# 3. FORS tree height: index one FORS tree one level higher.
cat > "$WORK/mut_fors.py" <<'EOF'
p = 'src/soft/pq_slhdsa.c'
s = open(p, encoding='utf-8').read()
old = """        slh_treehash(&roots[(size_t)i * p->n], sig, c, indices[i],
                     idx_offset, p->a, slh_fors_leaf, &info, &tree_addr);"""
new = """        slh_treehash(&roots[(size_t)i * p->n], sig, c, indices[i],
                     idx_offset, p->a - 1u, slh_fors_leaf, &info, &tree_addr);"""
assert old in s
open(p, 'w', encoding='utf-8').write(s.replace(old, new))
EOF

# 4. Domain separation: change the pure-SLH-DSA domain prefix from 0x00 to 0x01.
cat > "$WORK/mut_domain.py" <<'EOF'
p = 'src/soft/pq_slhdsa.c'
s = open(p, encoding='utf-8').read()
old = """    prefix[0] = 0x00u;
    prefix[1] = (uint8_t)ctx_len;

    if (p->sha2 != 0u) {
        if (p->sha512 != 0u) {
            slh_sha512 inner;"""
new = """    prefix[0] = 0x01u;
    prefix[1] = (uint8_t)ctx_len;

    if (p->sha2 != 0u) {
        if (p->sha512 != 0u) {
            slh_sha512 inner;"""
assert old in s
open(p, 'w', encoding='utf-8').write(s.replace(old, new))
EOF

run_mutation adrs_offset   "$WORK/mut_adrs.py"
run_mutation wots_chain    "$WORK/mut_chain.py"
run_mutation fors_height   "$WORK/mut_fors.py"
run_mutation domain_prefix "$WORK/mut_domain.py"

echo "----"
echo "red proofs: $pass caught, $fail missed"
[ "$fail" -eq 0 ]
