#!/usr/bin/env bash
# Mutation red proofs: each mutation must make the KAT fail.
#
# Round trips only prove self-consistency: an ML-KEM zeta mutation survived
# 20000 round trips.  The official KAT vectors are the only authority that
# catches a wrong constant, so every mutation here is judged by KAT bytes.
#
# The harness is tests/pq/kat_mldsa_mutate.c, which covers pure and pre-hash
# vectors so that the OID and message-formatting mutations are observable.
#
# Exit 0 when every mutation is red (KAT fails).  A surviving mutation prints
# "SURVIVED" and makes the script exit 1.
set -u
cd /mnt/f/AEAD || exit 1

SRC=src/soft/pq_mldsa.c
HARNESS=tests/pq/kat_mldsa_mutate.c
OUT=build/mut
mkdir -p "$OUT"

mutate() {
    local name="$1" from="$2" to="$3"
    local file="$OUT/pq_mldsa_$name.c"
    local exe="$OUT/kat_$name"

    cp "$SRC" "$file"
    if ! grep -qF -- "$from" "$file"; then
        echo "MUTATION $name: pattern not found, mutation is void"
        return 3
    fi
    python3 - "$file" "$from" "$to" <<'PY'
import sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(path).read()
assert s.count(old) == 1, "pattern is not unique: %d" % s.count(old)
open(path, "w").write(s.replace(old, new))
PY
    if ! gcc -std=c99 -O2 -Iinclude -Isrc/core -Itests/pq -o "$exe" \
            "$HARNESS" "$file" src/soft/pq_keccak.c src/core/aead_core.c \
            tests/pq/pq_stubs.c; then
        echo "MUTATION $name: BUILD FAILED"
        return 2
    fi
    "$exe" > "$OUT/$name.log" 2>&1
    local rc=$?
    if [ "$rc" = "0" ]; then
        echo "MUTATION $name: SURVIVED (KAT still passes) -- red proof FAILED"
        return 1
    fi
    echo "MUTATION $name: RED (KAT fails, exit $rc)"
    grep -m2 '^FAIL' "$OUT/$name.log" | sed 's/^/    /'
    return 0
}

status=0

# 1. NTT twiddle factor: zetas[1] off by two.
mutate ntt_twiddle \
    '    0, 25847, -2608894, -518909, 237124, -777960, -876248, 466468,' \
    '    0, 25849, -2608894, -518909, 237124, -777960, -876248, 466468,' \
    || status=1

# 2. Eta acceptance set: eta = 2 must accept half-bytes < 15, not < 14.
mutate eta_accept_set \
    '    if (eta == 2u) {
        if (z < 15u) {' \
    '    if (eta == 2u) {
        if (z < 14u) {' \
    || status=1

# 3. gamma1 bit width in the ML-DSA-44 parameter row (18 -> 19 bits).
mutate gamma1_bitwidth \
    '      32u, 3u, 18u, 6u, 1312u,  2560u,  2420u },' \
    '      32u, 3u, 19u, 6u, 1312u,  2560u,  2420u },' \
    || status=1

# 4. Challenge weight tau: SampleInBall places tau-1 nonzeros.
mutate challenge_tau \
    '    for (i = MLDSA_N - tau; i < MLDSA_N; i++) {' \
    '    for (i = MLDSA_N - tau + 1u; i < MLDSA_N; i++) {' \
    || status=1

# 5. HashML-DSA OID: SHA-256's OID replaced by SHA-384's.  Invisible to the
#    pure KAT and to every round trip; only the hashed KAT can see it.
mutate prehash_oid \
    '    0x65u, 0x03u, 0x04u, 0x02u, 0x01u
};' \
    '    0x65u, 0x03u, 0x04u, 0x02u, 0x02u
};' \
    || status=1

# 6. Hint encoding: store the index in the wrong slot (omega+i -> i).
mutate hint_layout \
    '        out[p->omega + i] = (uint8_t)index;' \
    '        out[i] = (uint8_t)index;' \
    || status=1

exit $status
