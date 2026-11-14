#!/bin/bash
#
# Verify the seed-length contract documented in include/aead/aead_pq_slhdsa.h.
#
# Two ASan runs:
#   short192  must report a heap-buffer-overflow (the header says a 16-byte
#             buffer for a 192-bit set is an out-of-bounds read; this proves it)
#   contract  must be clean for every parameter set when each seed buffer is
#             exactly n bytes (proves MAX_SEED_BYTES and the documented
#             contract are right)
#
# Usage: bash tests/pq/kat/seed_contract_probe.sh
#
set -u
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
B="$ROOT/.opencode/tmp/b-seed-contract"
mkdir -p "$B"

CFLAGS="-std=c99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"

cat > "$B/stub_local.c" <<'STUB'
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

echo "== build"
gcc $CFLAGS -I"$ROOT/include" -I"$ROOT/src/core" \
    -o "$B/probe" \
    "$ROOT/tests/pq/kat/seed_contract_probe.c" "$B/stub_local.c" \
    "$ROOT/src/soft/pq_slhdsa.c" "$ROOT/src/soft/pq_keccak.c" \
    "$ROOT/src/soft/sha256_soft.c" "$ROOT/src/soft/sha512_soft.c" \
    "$ROOT/src/core/aead_core.c" || exit 3

rc_fail=0

echo "== case A: 16-byte seeds for a 192-bit set (must be caught by ASan)"
out_a=$(ASAN_OPTIONS=detect_leaks=0:abort_on_error=0 \
        "$B/probe" short192 2>&1)
rc_a=$?
if printf '%s' "$out_a" | grep -q 'heap-buffer-overflow'; then
    echo "   RED PROOF OK: ASan reported heap-buffer-overflow"
    printf '%s\n' "$out_a" | grep -m1 -E 'READ of size|heap-buffer-overflow' \
        | sed 's/^/   /'
else
    echo "   UNEXPECTED: no heap-buffer-overflow report (rc=$rc_a)"
    printf '%s\n' "$out_a" | head -12 | sed 's/^/   /'
    rc_fail=1
fi

echo "== case B: n-byte seeds for all 12 sets (must be clean)"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 UBSAN_OPTIONS=print_stacktrace=1 \
    "$B/probe" contract
rc_b=$?
if [ "$rc_b" -eq 0 ]; then
    echo "   CLEAN: every set accepted n-byte seeds under ASan+UBSan"
else
    echo "   FAILED: rc=$rc_b"
    rc_fail=1
fi

echo "----"
if [ "$rc_fail" -eq 0 ]; then
    echo "seed contract: verified (header claim reproduced, contract clean)"
else
    echo "seed contract: FAILED"
fi
exit "$rc_fail"
