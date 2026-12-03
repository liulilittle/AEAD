/*
 * loongarch64.c -- LoongArch 64 hardware acceleration kernels.
 *
 * AES uses LSX vector rounds when the extension is available; a one-time
 * SIGILL probe falls back permanently to portable kernels on CPUs without LSX.
 * GHASH and Poly1305 remain portable: LoongArch has no carry-less multiply.
 *
 * Endianness: LoongArch targets in this tree are little-endian; AES state and
 * round keys are used in memory order with no byte reversal.
 *
 * Copyright waived (CC0-1.0).
 */
#define _GNU_SOURCE
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"
#include "../core/aead_atomic.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__loongarch__) && (__loongarch_grlen == 64)

#include <stdbool.h>
#include <setjmp.h>
#include <signal.h>

typedef uint8_t loongarch_lsx_v16u8 __attribute__((vector_size(16)));

/* Probe state machine.  A plain `volatile` flag is not enough: two threads can
 * both observe "not probed yet" and then race on `jmp`, on the SIGILL handler,
 * and on the cached answer.  The symptom is a SIGSEGV when one thread restores
 * the handler while the other is inside the faulting window (verified with
 * `-cpu la464,lsx=off` and 16 concurrent first callers).  Same three-state
 * CAS protocol aead_cpu.c uses for its own one-time detection. */
#define LOONGARCH_LSX_UNINIT 0u
#define LOONGARCH_LSX_BUSY   1u
#define LOONGARCH_LSX_READY  2u
#define LOONGARCH_LSX_ABSENT 3u

typedef struct {
    sigjmp_buf jmp;
} loongarch_lsx_probe_t;

static loongarch_lsx_probe_t loongarch_lsx_probe;
static uint32_t loongarch_lsx_state = LOONGARCH_LSX_UNINIT;
static loongarch_lsx_v16u8 loongarch_lsx_xtime(loongarch_lsx_v16u8 x);

static void loongarch_lsx_sigill_handler(int signo)
{
    (void)signo;
    siglongjmp(loongarch_lsx_probe.jmp, 1);
}

/* Probe kernel: one real LSX instruction.  This is deliberately NOT built from
 * the portable vector expressions used elsewhere in this file: with constant
 * input those fold to plain integer math at -O2, the probe executes no LSX at
 * all, and a CPU without LSX would pass the "test" and then fault on the first
 * real AES block.  The asm is volatile and its result is consumed through a
 * volatile sink, so the instruction is always emitted.
 *
 * What this probe does and does not establish.  It proves the core accepts and
 * executes the LSX encoding (qemu with `-cpu la464,lsx=off` raises SIGILL, and
 * so does a CPU without LSX).  It does NOT prove the result is correct: the
 * return value is unconditional, so a core that silently ignored the encoding
 * would still be reported as LSX-capable.  mips64.c verifies the shuffle result
 * because that silently-ignoring behaviour is observed on real MIPS64R2 cores;
 * no equivalent report exists for LoongArch, and adding a result check here
 * cannot be falsified in this environment, so it is not added.  See
 * discover.md D-probe-scope-loongarch. */
static int loongarch_lsx_probe_insn(void)
{
    loongarch_lsx_v16u8 a = {0x80u, 0x7fu, 0xffu, 0x01u, 0u, 0u, 0u, 0u,
                             0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    loongarch_lsx_v16u8 b = {0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu,
                             0x1bu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                             0x00u, 0x00u};
    loongarch_lsx_v16u8 out;
    volatile uint8_t sink;

    __asm__ volatile("vshuf.b %0, %1, %2, %3"
                     : "=f"(out) : "f"(a), "f"(b), "f"(b)
                     : "memory");
    /* Consume one byte: keeps the asm (and therefore the LSX encoding) alive. */
    sink = ((const uint8_t *)&out)[0];
    (void)sink;
    return 1;
}

/* Runs the probe exactly once protocol-wise; only the CAS winner installs the
 * SIGILL handler and touches `jmp`. */
static int loongarch_lsx_run_probe(void)
{
    void (*old_handler)(int);
    volatile int ok = 0;
    int faulted;

    old_handler = signal(SIGILL, loongarch_lsx_sigill_handler);
    faulted = sigsetjmp(loongarch_lsx_probe.jmp, 1) != 0;
    if (!faulted) {
        ok = loongarch_lsx_probe_insn();
    }
    (void)signal(SIGILL, old_handler);
    return ok != 0;
}

static int loongarch_lsx_available(void)
{
    uint32_t state = aead_atomic_load_u32(&loongarch_lsx_state);
    int ok;

    if (state == LOONGARCH_LSX_READY) {
        return 1;
    }
    if (state == LOONGARCH_LSX_ABSENT) {
        return 0;
    }
    if (aead_atomic_cas_u32(&loongarch_lsx_state, LOONGARCH_LSX_UNINIT,
                            LOONGARCH_LSX_BUSY)) {
        ok = loongarch_lsx_run_probe();
        aead_atomic_store_u32(&loongarch_lsx_state,
                              ok ? LOONGARCH_LSX_READY : LOONGARCH_LSX_ABSENT);
        return ok;
    }
    /* Another thread is probing: it publishes READY/ABSENT before returning,
     * and the window is a handful of instructions, so a bounded spin is enough
     * and needs no lock (same rationale as aead_cpu_init()). */
    do {
        state = aead_atomic_load_u32(&loongarch_lsx_state);
    } while (state == LOONGARCH_LSX_BUSY);
    return state == LOONGARCH_LSX_READY;
}

static loongarch_lsx_v16u8 loongarch_lsx_load(const uint8_t *p)
{
    loongarch_lsx_v16u8 v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static void loongarch_lsx_store(uint8_t *p, loongarch_lsx_v16u8 v)
{
    memcpy(p, &v, sizeof(v));
}

static loongarch_lsx_v16u8 loongarch_lsx_shuffle(
    loongarch_lsx_v16u8 v, loongarch_lsx_v16u8 index)
{
    loongarch_lsx_v16u8 zero = {0};
    loongarch_lsx_v16u8 out;

    __asm__ volatile("vshuf.b %0, %1, %2, %3"
                     : "=f"(out) : "f"(zero), "f"(v), "f"(index)
                     : "memory");
    return out;
}

static loongarch_lsx_v16u8 loongarch_lsx_xtime(loongarch_lsx_v16u8 x)
{
    static const loongarch_lsx_v16u8 polynomial = {
        0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu,
        0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu
    };
    loongarch_lsx_v16u8 high = x >> 7;
    loongarch_lsx_v16u8 reduce = (loongarch_lsx_v16u8){0} - high;

    return (x << 1) ^ (reduce & polynomial);
}

static loongarch_lsx_v16u8 loongarch_lsx_gf_mul(
    loongarch_lsx_v16u8 a, loongarch_lsx_v16u8 b)
{
    loongarch_lsx_v16u8 acc = {0};
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        loongarch_lsx_v16u8 bit = b & (loongarch_lsx_v16u8){1u, 1u, 1u, 1u,
            1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
        loongarch_lsx_v16u8 select = (loongarch_lsx_v16u8){0} - bit;

        acc ^= a & select;
        a = loongarch_lsx_xtime(a);
        b >>= 1;
    }
    return acc;
}

static loongarch_lsx_v16u8 loongarch_lsx_gf_inverse(loongarch_lsx_v16u8 x)
{
    loongarch_lsx_v16u8 x2 = loongarch_lsx_gf_mul(x, x);
    loongarch_lsx_v16u8 x4 = loongarch_lsx_gf_mul(x2, x2);
    loongarch_lsx_v16u8 x8 = loongarch_lsx_gf_mul(x4, x4);
    loongarch_lsx_v16u8 x16 = loongarch_lsx_gf_mul(x8, x8);
    loongarch_lsx_v16u8 x32 = loongarch_lsx_gf_mul(x16, x16);
    loongarch_lsx_v16u8 x64 = loongarch_lsx_gf_mul(x32, x32);
    loongarch_lsx_v16u8 x128 = loongarch_lsx_gf_mul(x64, x64);
    loongarch_lsx_v16u8 lo = loongarch_lsx_gf_mul(x2, x4);
    loongarch_lsx_v16u8 mid = loongarch_lsx_gf_mul(x8, x16);
    loongarch_lsx_v16u8 hi = loongarch_lsx_gf_mul(x32, x64);
    loongarch_lsx_v16u8 p1 = loongarch_lsx_gf_mul(lo, mid);
    loongarch_lsx_v16u8 p2 = loongarch_lsx_gf_mul(hi, x128);
    return loongarch_lsx_gf_mul(p1, p2);
}

static loongarch_lsx_v16u8 loongarch_lsx_sbox(loongarch_lsx_v16u8 x)
{
    static const loongarch_lsx_v16u8 affine = {
        0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u,
        0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u
    };
    loongarch_lsx_v16u8 inv = loongarch_lsx_gf_inverse(x);
    loongarch_lsx_v16u8 r1 = (inv << 1) | (inv >> 7);
    loongarch_lsx_v16u8 r2 = (inv << 2) | (inv >> 6);
    loongarch_lsx_v16u8 r3 = (inv << 3) | (inv >> 5);
    loongarch_lsx_v16u8 r4 = (inv << 4) | (inv >> 4);

    return inv ^ r1 ^ r2 ^ r3 ^ r4 ^ affine;
}

static loongarch_lsx_v16u8 loongarch_lsx_shift_rows(
    loongarch_lsx_v16u8 state)
{
    static const loongarch_lsx_v16u8 index = {
        0u, 5u, 10u, 15u, 4u, 9u, 14u, 3u,
        8u, 13u, 2u, 7u, 12u, 1u, 6u, 11u
    };

    return loongarch_lsx_shuffle(state, index);
}

static loongarch_lsx_v16u8 loongarch_lsx_mix_columns(
    loongarch_lsx_v16u8 state)
{
    static const loongarch_lsx_v16u8 r1_index = {
        1u, 2u, 3u, 0u, 5u, 6u, 7u, 4u,
        9u, 10u, 11u, 8u, 13u, 14u, 15u, 12u
    };
    static const loongarch_lsx_v16u8 r2_index = {
        2u, 3u, 0u, 1u, 6u, 7u, 4u, 5u,
        10u, 11u, 8u, 9u, 14u, 15u, 12u, 13u
    };
    static const loongarch_lsx_v16u8 r3_index = {
        3u, 0u, 1u, 2u, 7u, 4u, 5u, 6u,
        11u, 8u, 9u, 10u, 15u, 12u, 13u, 14u
    };
    loongarch_lsx_v16u8 r1 = loongarch_lsx_shuffle(state, r1_index);
    loongarch_lsx_v16u8 r2 = loongarch_lsx_shuffle(state, r2_index);
    loongarch_lsx_v16u8 r3 = loongarch_lsx_shuffle(state, r3_index);
    loongarch_lsx_v16u8 all = state ^ r1 ^ r2 ^ r3;

    return state ^ all ^ loongarch_lsx_xtime(state ^ r1);
}

static loongarch_lsx_v16u8 loongarch_lsx_inv_sbox(
    loongarch_lsx_v16u8 x)
{
    static const loongarch_lsx_v16u8 affine = {
        0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u,
        0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u
    };
    loongarch_lsx_v16u8 y = ((x << 1) | (x >> 7)) ^
        ((x << 3) | (x >> 5)) ^ ((x << 6) | (x >> 2)) ^ affine;

    return loongarch_lsx_gf_inverse(y);
}

static loongarch_lsx_v16u8 loongarch_lsx_inv_shift_rows(
    loongarch_lsx_v16u8 state)
{
    static const loongarch_lsx_v16u8 index = {
        0u, 13u, 10u, 7u, 4u, 1u, 14u, 11u,
        8u, 5u, 2u, 15u, 12u, 9u, 6u, 3u
    };

    return loongarch_lsx_shuffle(state, index);
}

static loongarch_lsx_v16u8 loongarch_lsx_inv_mix_columns(
    loongarch_lsx_v16u8 state)
{
    static const loongarch_lsx_v16u8 r1_index = {
        1u, 2u, 3u, 0u, 5u, 6u, 7u, 4u,
        9u, 10u, 11u, 8u, 13u, 14u, 15u, 12u
    };
    static const loongarch_lsx_v16u8 r2_index = {
        2u, 3u, 0u, 1u, 6u, 7u, 4u, 5u,
        10u, 11u, 8u, 9u, 14u, 15u, 12u, 13u
    };
    static const loongarch_lsx_v16u8 r3_index = {
        3u, 0u, 1u, 2u, 7u, 4u, 5u, 6u,
        11u, 8u, 9u, 10u, 15u, 12u, 13u, 14u
    };
    loongarch_lsx_v16u8 a0 = state;
    loongarch_lsx_v16u8 a1 = loongarch_lsx_shuffle(state, r1_index);
    loongarch_lsx_v16u8 a2 = loongarch_lsx_shuffle(state, r2_index);
    loongarch_lsx_v16u8 a3 = loongarch_lsx_shuffle(state, r3_index);
    loongarch_lsx_v16u8 x2_0 = loongarch_lsx_xtime(a0);
    loongarch_lsx_v16u8 x2_1 = loongarch_lsx_xtime(a1);
    loongarch_lsx_v16u8 x2_2 = loongarch_lsx_xtime(a2);
    loongarch_lsx_v16u8 x2_3 = loongarch_lsx_xtime(a3);
    loongarch_lsx_v16u8 x4_0 = loongarch_lsx_xtime(x2_0);
    loongarch_lsx_v16u8 x4_1 = loongarch_lsx_xtime(x2_1);
    loongarch_lsx_v16u8 x4_2 = loongarch_lsx_xtime(x2_2);
    loongarch_lsx_v16u8 x4_3 = loongarch_lsx_xtime(x2_3);
    loongarch_lsx_v16u8 x8_0 = loongarch_lsx_xtime(x4_0);
    loongarch_lsx_v16u8 x8_1 = loongarch_lsx_xtime(x4_1);
    loongarch_lsx_v16u8 x8_2 = loongarch_lsx_xtime(x4_2);
    loongarch_lsx_v16u8 x8_3 = loongarch_lsx_xtime(x4_3);

    return (x8_0 ^ x4_0 ^ x2_0) ^ (x8_1 ^ x2_1 ^ a1) ^
           (x8_2 ^ x4_2 ^ a2) ^ (x8_3 ^ a3);
}

static int loongarch_lsx_valid_rounds(unsigned rounds)
{
    return rounds == 10u || rounds == 12u || rounds == 14u;
}

static void loongarch_lsx_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                        const uint8_t *rk, unsigned rounds)
{
    loongarch_lsx_v16u8 state = loongarch_lsx_load(in);
    unsigned round;

    state ^= loongarch_lsx_load(rk);
    for (round = 1u; round < rounds; round++) {
        state = loongarch_lsx_sbox(state);
        state = loongarch_lsx_shift_rows(state);
        state = loongarch_lsx_mix_columns(state);
        state ^= loongarch_lsx_load(rk + 16u * round);
    }
    state = loongarch_lsx_sbox(state);
    state = loongarch_lsx_shift_rows(state);
    state ^= loongarch_lsx_load(rk + 16u * rounds);
    loongarch_lsx_store(out, state);
}

static void loongarch_lsx_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                        const uint8_t *rk, unsigned rounds)
{
    loongarch_lsx_v16u8 state = loongarch_lsx_load(in);
    unsigned round;

    state ^= loongarch_lsx_load(rk + 16u * rounds);
    for (round = rounds - 1u; round > 0u; round--) {
        state = loongarch_lsx_inv_shift_rows(state);
        state = loongarch_lsx_inv_sbox(state);
        state ^= loongarch_lsx_load(rk + 16u * round);
        state = loongarch_lsx_inv_mix_columns(state);
    }
    state = loongarch_lsx_inv_shift_rows(state);
    state = loongarch_lsx_inv_sbox(state);
    state ^= loongarch_lsx_load(rk);
    loongarch_lsx_store(out, state);
}

/* ------------------------------------------------------------------ */
/* AES (LSX byte-vector rounds, standard FIPS round-key layout)       */
/* ------------------------------------------------------------------ */

void aead_loongarch_aes_encrypt_block(uint8_t out[16],
                                      const uint8_t in[16],
                                      const uint8_t *rk,
                                      unsigned rounds)
{
    if (!loongarch_lsx_available() || !loongarch_lsx_valid_rounds(rounds)) {
        aead_sp4_aes_encrypt_block(out, in, rk, rounds);
        return;
    }
    loongarch_lsx_encrypt_block(out, in, rk, rounds);
}

void aead_loongarch_aes_decrypt_block(uint8_t out[16],
                                      const uint8_t in[16],
                                      const uint8_t *rk,
                                      unsigned rounds)
{
    if (!loongarch_lsx_available() || !loongarch_lsx_valid_rounds(rounds)) {
        aead_sp4_aes_decrypt_block(out, in, rk, rounds);
        return;
    }
    loongarch_lsx_decrypt_block(out, in, rk, rounds);
}

void aead_loongarch_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t ctr[16], const uint8_t *rk,
                            unsigned rounds)
{
    size_t off = 0u;
    uint8_t ks[16];
    unsigned i;

    if (!loongarch_lsx_available() || !loongarch_lsx_valid_rounds(rounds)) {
        aead_sp4_aes_ctr(out, in, len, ctr, rk, rounds);
        return;
    }
    while (off < len) {
        size_t n = len - off;
        if (n > 16u) {
            n = 16u;
        }
        loongarch_lsx_encrypt_block(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
    }
    aead_secure_zero(ks, sizeof(ks));
}

void aead_loongarch_aes_cbc_encrypt(uint8_t *out, const uint8_t *in,
                                    size_t len, uint8_t iv[16],
                                    const uint8_t *rk, unsigned rounds)
{
    size_t off = 0u;
    unsigned i;

    if (!loongarch_lsx_available() || !loongarch_lsx_valid_rounds(rounds)) {
        aead_sp4_aes_cbc_encrypt(out, in, len, iv, rk, rounds);
        return;
    }
    while (off + 16u <= len) {
        uint8_t block[16];
        for (i = 0u; i < 16u; i++) {
            block[i] = (uint8_t)(in[off + i] ^ iv[i]);
        }
        loongarch_lsx_encrypt_block(out + off, block, rk, rounds);
        memcpy(iv, out + off, 16u);
        off += 16u;
    }
}

void aead_loongarch_aes_cbc_decrypt(uint8_t *out, const uint8_t *in,
                                    size_t len, uint8_t iv[16],
                                    const uint8_t *rk, unsigned rounds)
{
    size_t off = 0u;
    unsigned i;

    if (!loongarch_lsx_available() || !loongarch_lsx_valid_rounds(rounds)) {
        aead_sp4_aes_cbc_decrypt(out, in, len, iv, rk, rounds);
        return;
    }
    while (off + 16u <= len) {
        uint8_t ct[16];
        memcpy(ct, in + off, sizeof(ct));
        loongarch_lsx_decrypt_block(out + off, ct, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(out[off + i] ^ iv[i]);
        }
        memcpy(iv, ct, sizeof(ct));
        off += 16u;
    }
}

/* ------------------------------------------------------------------ */
/*
 * GHASH / GCM
 *
 * Portable passthrough, deliberately.  LoongArch (LSX, the vector extension
 * the AES kernels above use) has no carry-less multiply: the target has no
 * clmul-shaped builtin, and a bit-serial GF(2) multiply compiled at -O2 with
 * -mlsx produces no vector instructions at all.  vshuf.b moves bytes; it does
 * not multiply in GF(2).  There is no instruction to emit.
 */
/* ------------------------------------------------------------------ */

void aead_loongarch_ghash(uint8_t acc[16], const uint8_t *h,
                          const uint8_t *data, size_t len)
{
    aead_ghash_soft(acc, h, data, len);
}

/* ------------------------------------------------------------------ */
/* CHACHA20 (LSX, four blocks in parallel)                            */
/* ------------------------------------------------------------------ */

/*
 * The state is held transposed: v[k] holds word k of four independent blocks,
 * one word per lane.  Every ChaCha operation is then one LSX instruction
 * (vadd.w / vxor.v / vslli.w+vsrli.w+vor.v for the rotates), so four blocks
 * cost a quarter of four scalar blocks.
 *
 * Two details a scalar translation gets wrong and this one must not:
 *
 *   - Word 12 is the per-lane counter (counter, counter+1, counter+2,
 *     counter+3), and the add-back must use each lane's own initial value,
 *     not the broadcast base.
 *   - The keystream is built in a scratch buffer before XORing.  An in-place
 *     call has out == in, so storing the keystream straight into `out` would
 *     overwrite the plaintext and the XOR would read keystream as plaintext.
 */

typedef uint32_t loongarch_lsx_v4u32 __attribute__((vector_size(16)));

#define LOONGARCH_SPLAT32(x) ((loongarch_lsx_v4u32){(x), (x), (x), (x)})

#define LOONGARCH_ROTL32(v, n)                                               \
    (((v) << (n)) | ((v) >> (32u - (n))))

#define LOONGARCH_QR(a, b, c, d)                                             \
    do {                                                                     \
        (a) = (a) + (b);                                                     \
        (d) = LOONGARCH_ROTL32((d) ^ (a), 16u);                              \
        (c) = (c) + (d);                                                     \
        (b) = LOONGARCH_ROTL32((b) ^ (c), 12u);                              \
        (a) = (a) + (b);                                                     \
        (d) = LOONGARCH_ROTL32((d) ^ (a), 8u);                               \
        (c) = (c) + (d);                                                     \
        (b) = LOONGARCH_ROTL32((b) ^ (c), 7u);                               \
    } while (0)

static void loongarch_chacha_permute4(loongarch_lsx_v4u32 v[16])
{
    unsigned i;

    for (i = 0u; i < 10u; i++) {
        LOONGARCH_QR(v[0], v[4], v[8], v[12]);
        LOONGARCH_QR(v[1], v[5], v[9], v[13]);
        LOONGARCH_QR(v[2], v[6], v[10], v[14]);
        LOONGARCH_QR(v[3], v[7], v[11], v[15]);
        LOONGARCH_QR(v[0], v[5], v[10], v[15]);
        LOONGARCH_QR(v[1], v[6], v[11], v[12]);
        LOONGARCH_QR(v[2], v[7], v[8], v[13]);
        LOONGARCH_QR(v[3], v[4], v[9], v[14]);
    }
}

static uint32_t loongarch_load_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void loongarch_store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

void aead_loongarch_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                 const uint8_t key[32],
                                 const uint8_t nonce[12], uint32_t counter)
{
    loongarch_lsx_v4u32 init[16];
    size_t off = 0u;
    unsigned k;

    if (!loongarch_lsx_available()) {
        aead_chacha20_xor(out, in, len, key, nonce, counter);
        return;
    }

    init[0] = LOONGARCH_SPLAT32(0x61707865u);
    init[1] = LOONGARCH_SPLAT32(0x3320646eu);
    init[2] = LOONGARCH_SPLAT32(0x79622d32u);
    init[3] = LOONGARCH_SPLAT32(0x6b206574u);
    for (k = 0u; k < 8u; k++) {
        init[4u + k] = LOONGARCH_SPLAT32(loongarch_load_le32(key + 4u * k));
    }
    /* Word 12 is assigned per lane below; the add-back needs it unchanged. */
    init[12] = LOONGARCH_SPLAT32(0u);
    init[13] = LOONGARCH_SPLAT32(loongarch_load_le32(nonce + 0u));
    init[14] = LOONGARCH_SPLAT32(loongarch_load_le32(nonce + 4u));
    init[15] = LOONGARCH_SPLAT32(loongarch_load_le32(nonce + 8u));

    while (off + 256u <= len) {
        loongarch_lsx_v4u32 v[16];
        loongarch_lsx_v4u32 ctr;
        uint8_t ks[256];
        unsigned j, m;

        for (k = 0u; k < 16u; k++) {
            v[k] = init[k];
        }
        ctr = LOONGARCH_SPLAT32(counter) +
              (loongarch_lsx_v4u32){0u, 1u, 2u, 3u};
        v[12] = ctr;
        loongarch_chacha_permute4(v);
        for (k = 0u; k < 16u; k++) {
            v[k] = v[k] + init[k];
        }
        v[12] = v[12] + ctr;

        /* Transpose: lane j of v[k] becomes word k of block j. */
        for (m = 0u; m < 4u; m++) {
            for (k = 0u; k < 16u; k++) {
                uint32_t words[4];

                __builtin_memcpy(words, &v[k], 16u);
                loongarch_store_le32(ks + m * 64u + 4u * k, words[m]);
            }
        }

        for (j = 0u; j < 256u; j++) {
            out[off + j] = (uint8_t)(in[off + j] ^ ks[j]);
        }
        counter += 4u;
        off += 256u;
    }

    while (off < len) {
        size_t n = len - off;
        uint8_t ks[64];
        unsigned i;

        if (n > 64u) {
            n = 64u;
        }
        aead_chacha20_block_ietf(ks, key, nonce, counter);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        counter++;
        off += n;
    }
}

void aead_loongarch_poly1305(uint8_t tag[16], const uint8_t key[32],
                             const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
}

#endif /* defined(__loongarch__) && (__loongarch_grlen == 64) */
