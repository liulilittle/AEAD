#!/bin/bash
#
# Standalone ASan+UBSan run of the SLH-DSA KAT probe.
#
# The probe replays all 120 keyGen, 24 sigGen and 24 sigVer ACVP vectors, so it
# exercises every parameter set's address arithmetic, tree hashing and buffer
# indexing -- which is where an out-of-range index would live.
#
# Build (from the repository root):
#   bash tests/pq/build_slhdsa_sanitize.sh
#
set -eu
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
B="$ROOT/.opencode/tmp/b-slh-san"
mkdir -p "$B"

CFLAGS="-std=c99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"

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

echo "== build (asan+ubsan)"
gcc $CFLAGS -I"$ROOT/include" -I"$ROOT/src/core" -I"$ROOT/tests/harness" \
    -I"$ROOT/tests/pq" \
    -o "$B/kat_probe_san" \
    "$ROOT/tests/pq/kat/kat_probe.c" "$B/stub_local.c" \
    "$ROOT/tests/harness/hexio.c" \
    "$ROOT/src/soft/pq_slhdsa.c" "$ROOT/src/soft/pq_keccak.c" \
    "$ROOT/src/soft/sha256_soft.c" "$ROOT/src/soft/sha512_soft.c" \
    "$ROOT/src/core/aead_core.c"

echo "== run keygen (120 vectors)"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 UBSAN_OPTIONS=print_stacktrace=1 \
    "$B/kat_probe_san" keygen

echo "== run siggen (24 vectors)"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 UBSAN_OPTIONS=print_stacktrace=1 \
    "$B/kat_probe_san" siggen

echo "== run sigver (24 vectors)"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 UBSAN_OPTIONS=print_stacktrace=1 \
    "$B/kat_probe_san" sigver

echo "== ASan/UBSan: clean"
