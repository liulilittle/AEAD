/*
 * mips64.c -- MIPS64 hardware acceleration kernels.
 *
 * AES uses MSA (MIPS SIMD Architecture) byte-vector rounds when the extension
 * is present at run time; a one-time probe falls back permanently to the
 * portable kernels otherwise.  GHASH, ChaCha20, and Poly1305 remain portable.
 *
 * Why the probe checks a result and not just "does it fault": several
 * MIPS64R2 cores (and qemu's MIPS64R2-generic model) do not raise SIGILL for
 * the MSA encoding -- they treat it as an ignored instruction.  A probe that
 * only relies on surviving the instruction would then report MSA present and
 * the first real AES block would run with every vector operation silently
 * dropped.  The probe therefore executes a real vshf.b whose identity shuffle
 * must reproduce the source bytes; a no-op MSA leaves the destination buffer
 * at its sentinel and the probe reports the extension absent.  The SIGILL
 * handler is kept on top of that for cores that do fault on the encoding.
 *
 * Endianness: AES state and round keys are used in memory order with no byte
 * reversal, matching the portable path.  The MSA vector registers keep
 * element-0-at-lowest-address order on both big- and little-endian MIPS, so a
 * memcpy-based load/store is byte-transparent.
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

#if defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)

#include <stdbool.h>

#if defined(__mips_msa)

#include <setjmp.h>
#include <signal.h>

typedef uint8_t mips_msa_v16u8 __attribute__((vector_size(16)));
typedef int8_t mips_msa_v16i8 __attribute__((vector_size(16)));

/* vshf.b takes signed byte vectors; the conversion is a pure bit cast. */
typedef union {
    mips_msa_v16u8 u;
    mips_msa_v16i8 s;
} mips_msa_cast;

/* Probe state machine.  Same three-state CAS protocol as the other SP4
 * backends: a plain volatile flag lets two first callers race on `jmp` and on
 * the SIGILL handler (the loser can restore the handler while the winner is
 * still inside the faulting window). */
#define MIPS_MSA_UNINIT 0u
#define MIPS_MSA_BUSY   1u
#define MIPS_MSA_READY  2u
#define MIPS_MSA_ABSENT 3u

typedef struct {
    sigjmp_buf jmp;
} mips_msa_probe_t;

static mips_msa_probe_t mips_msa_probe_ctx;
static uint32_t mips_msa_state = MIPS_MSA_UNINIT;

/* Runtime inputs for the probe.  volatile so the shuffle cannot be constant
 * folded into plain integer stores at -O2/-O3: if it folded, no MSA
 * instruction would be emitted and a no-op-MSA CPU would "pass" the probe. */
static volatile uint8_t mips_msa_probe_in[16] = {
    0x5au, 0x2fu, 0xc3u, 0x10u, 0x77u, 0x88u, 0x01u, 0xfeu,
    0x42u, 0x13u, 0xabU, 0x90u, 0x0du, 0x64u, 0xe1u, 0x39u
};

static void mips_msa_sigill_handler(int signo)
{
    (void)signo;
    siglongjmp(mips_msa_probe_ctx.jmp, 1);
}

static mips_msa_v16u8 mips_msa_load(const uint8_t *p)
{
    uint64_t w[2];
    mips_msa_v16u8 v;

    /* Two 64-bit loads plus insert.d rather than ld.b: callers pass the
     * block, the round key and the counter through unaligned pointers, and
     * ld.b requires 16-byte alignment. */
    memcpy(w, p, sizeof(w));
    memcpy(&v, w, sizeof(w));
    return v;
}

static void mips_msa_store(uint8_t *p, mips_msa_v16u8 v)
{
    uint64_t w[2];

    memcpy(w, &v, sizeof(w));
    memcpy(p, w, sizeof(w));
}

/* out[i] = v[index[i]] for index[i] in 0..15.  vshf.b selects from wt for
 * k < 16 and from ws for k >= 16; both operands are the same vector here, so
 * the selector range does not matter as long as it stays below 32 and the
 * 0xc0 lanes are never set. */
static mips_msa_v16u8 mips_msa_shuffle(mips_msa_v16u8 v,
                                       const uint8_t index[16])
{
    mips_msa_cast cv;
    mips_msa_cast ci;

    cv.u = v;
    ci.u = mips_msa_load(index);
    ci.s = __builtin_msa_vshf_b(ci.s, cv.s, cv.s);
    return ci.u;
}

/* Probe kernel: one real MSA instruction whose result is verified byte for
 * byte.  The identity selector makes the expected output equal to the input
 * regardless of which operand vshf.b reads for a given lane, and a CPU that
 * ignores the encoding leaves `out` at 0xa5. */
static int mips_msa_probe_insn(void)
{
    static const uint8_t index[16] = {
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u,
        8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u
    };
    uint8_t src[16] __attribute__((aligned(16)));
    uint8_t out[16] __attribute__((aligned(16)));
    mips_msa_v16u8 v;
    mips_msa_cast ci;
    unsigned i;
    int ok = 1;

    for (i = 0u; i < 16u; i++) {
        src[i] = mips_msa_probe_in[i];
        out[i] = 0xa5u;
    }
    v = mips_msa_load(src);
    ci.u = mips_msa_load(index);
    {
        mips_msa_cast cv;

        cv.u = v;
        ci.s = __builtin_msa_vshf_b(ci.s, cv.s, cv.s);
    }
    mips_msa_store(out, ci.u);
    for (i = 0u; i < 16u; i++) {
        if (out[i] != src[i]) {
            ok = 0;
        }
    }
    return ok;
}

/* Only the CAS winner installs the SIGILL handler and touches `jmp`. */
static int mips_msa_run_probe(void)
{
    void (*old_handler)(int);
    volatile int ok = 0;
    int faulted;

    old_handler = signal(SIGILL, mips_msa_sigill_handler);
    faulted = sigsetjmp(mips_msa_probe_ctx.jmp, 1) != 0;
    if (!faulted) {
        ok = mips_msa_probe_insn();
    }
    (void)signal(SIGILL, old_handler);
    return ok != 0;
}

static int mips_msa_available(void)
{
    uint32_t state = aead_atomic_load_u32(&mips_msa_state);
    int ok;

    if (state == MIPS_MSA_READY) {
        return 1;
    }
    if (state == MIPS_MSA_ABSENT) {
        return 0;
    }
    if (aead_atomic_cas_u32(&mips_msa_state, MIPS_MSA_UNINIT,
                            MIPS_MSA_BUSY)) {
        ok = mips_msa_run_probe();
        aead_atomic_store_u32(&mips_msa_state,
                              ok ? MIPS_MSA_READY : MIPS_MSA_ABSENT);
        return ok;
    }
    /* Another thread is probing and publishes READY/ABSENT before returning;
     * the window is a handful of instructions, so a bounded spin suffices. */
    do {
        state = aead_atomic_load_u32(&mips_msa_state);
    } while (state == MIPS_MSA_BUSY);
    return state == MIPS_MSA_READY;
}

static mips_msa_v16u8 mips_msa_xtime(mips_msa_v16u8 x)
{
    static const mips_msa_v16u8 polynomial = {
        0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu,
        0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu, 0x1bu
    };
    mips_msa_v16u8 high = x >> 7;
    mips_msa_v16u8 reduce = (mips_msa_v16u8){0} - high;

    return (x << 1) ^ (reduce & polynomial);
}

static mips_msa_v16u8 mips_msa_gf_mul(mips_msa_v16u8 a, mips_msa_v16u8 b)
{
    mips_msa_v16u8 acc = {0};
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        mips_msa_v16u8 bit = b & (mips_msa_v16u8){1u, 1u, 1u, 1u,
            1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
        mips_msa_v16u8 select = (mips_msa_v16u8){0} - bit;

        acc ^= a & select;
        a = mips_msa_xtime(a);
        b >>= 1;
    }
    return acc;
}

static mips_msa_v16u8 mips_msa_gf_inverse(mips_msa_v16u8 x)
{
    mips_msa_v16u8 x2 = mips_msa_gf_mul(x, x);
    mips_msa_v16u8 x4 = mips_msa_gf_mul(x2, x2);
    mips_msa_v16u8 x8 = mips_msa_gf_mul(x4, x4);
    mips_msa_v16u8 x16 = mips_msa_gf_mul(x8, x8);
    mips_msa_v16u8 x32 = mips_msa_gf_mul(x16, x16);
    mips_msa_v16u8 x64 = mips_msa_gf_mul(x32, x32);
    mips_msa_v16u8 x128 = mips_msa_gf_mul(x64, x64);
    mips_msa_v16u8 lo = mips_msa_gf_mul(x2, x4);
    mips_msa_v16u8 mid = mips_msa_gf_mul(x8, x16);
    mips_msa_v16u8 hi = mips_msa_gf_mul(x32, x64);
    mips_msa_v16u8 p1 = mips_msa_gf_mul(lo, mid);
    mips_msa_v16u8 p2 = mips_msa_gf_mul(hi, x128);

    return mips_msa_gf_mul(p1, p2);
}

static mips_msa_v16u8 mips_msa_sbox(mips_msa_v16u8 x)
{
    static const mips_msa_v16u8 affine = {
        0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u,
        0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u, 0x63u
    };
    mips_msa_v16u8 inv = mips_msa_gf_inverse(x);
    mips_msa_v16u8 r1 = (inv << 1) | (inv >> 7);
    mips_msa_v16u8 r2 = (inv << 2) | (inv >> 6);
    mips_msa_v16u8 r3 = (inv << 3) | (inv >> 5);
    mips_msa_v16u8 r4 = (inv << 4) | (inv >> 4);

    return inv ^ r1 ^ r2 ^ r3 ^ r4 ^ affine;
}

static mips_msa_v16u8 mips_msa_shift_rows(mips_msa_v16u8 state)
{
    static const uint8_t index[16] = {
        0u, 5u, 10u, 15u, 4u, 9u, 14u, 3u,
        8u, 13u, 2u, 7u, 12u, 1u, 6u, 11u
    };

    return mips_msa_shuffle(state, index);
}

static mips_msa_v16u8 mips_msa_mix_columns(mips_msa_v16u8 state)
{
    static const uint8_t r1_index[16] = {
        1u, 2u, 3u, 0u, 5u, 6u, 7u, 4u,
        9u, 10u, 11u, 8u, 13u, 14u, 15u, 12u
    };
    static const uint8_t r2_index[16] = {
        2u, 3u, 0u, 1u, 6u, 7u, 4u, 5u,
        10u, 11u, 8u, 9u, 14u, 15u, 12u, 13u
    };
    static const uint8_t r3_index[16] = {
        3u, 0u, 1u, 2u, 7u, 4u, 5u, 6u,
        11u, 8u, 9u, 10u, 15u, 12u, 13u, 14u
    };
    mips_msa_v16u8 r1 = mips_msa_shuffle(state, r1_index);
    mips_msa_v16u8 r2 = mips_msa_shuffle(state, r2_index);
    mips_msa_v16u8 r3 = mips_msa_shuffle(state, r3_index);
    mips_msa_v16u8 all = state ^ r1 ^ r2 ^ r3;

    return state ^ all ^ mips_msa_xtime(state ^ r1);
}

static mips_msa_v16u8 mips_msa_inv_sbox(mips_msa_v16u8 x)
{
    static const mips_msa_v16u8 affine = {
        0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u,
        0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u, 0x05u
    };
    mips_msa_v16u8 y = ((x << 1) | (x >> 7)) ^
        ((x << 3) | (x >> 5)) ^ ((x << 6) | (x >> 2)) ^ affine;

    return mips_msa_gf_inverse(y);
}

static mips_msa_v16u8 mips_msa_inv_shift_rows(mips_msa_v16u8 state)
{
    static const uint8_t index[16] = {
        0u, 13u, 10u, 7u, 4u, 1u, 14u, 11u,
        8u, 5u, 2u, 15u, 12u, 9u, 6u, 3u
    };

    return mips_msa_shuffle(state, index);
}

static mips_msa_v16u8 mips_msa_inv_mix_columns(mips_msa_v16u8 state)
{
    static const uint8_t r1_index[16] = {
        1u, 2u, 3u, 0u, 5u, 6u, 7u, 4u,
        9u, 10u, 11u, 8u, 13u, 14u, 15u, 12u
    };
    static const uint8_t r2_index[16] = {
        2u, 3u, 0u, 1u, 6u, 7u, 4u, 5u,
        10u, 11u, 8u, 9u, 14u, 15u, 12u, 13u
    };
    static const uint8_t r3_index[16] = {
        3u, 0u, 1u, 2u, 7u, 4u, 5u, 6u,
        11u, 8u, 9u, 10u, 15u, 12u, 13u, 14u
    };
    mips_msa_v16u8 a0 = state;
    mips_msa_v16u8 a1 = mips_msa_shuffle(state, r1_index);
    mips_msa_v16u8 a2 = mips_msa_shuffle(state, r2_index);
    mips_msa_v16u8 a3 = mips_msa_shuffle(state, r3_index);
    mips_msa_v16u8 x2_0 = mips_msa_xtime(a0);
    mips_msa_v16u8 x2_1 = mips_msa_xtime(a1);
    mips_msa_v16u8 x2_2 = mips_msa_xtime(a2);
    mips_msa_v16u8 x2_3 = mips_msa_xtime(a3);
    mips_msa_v16u8 x4_0 = mips_msa_xtime(x2_0);
    mips_msa_v16u8 x4_1 = mips_msa_xtime(x2_1);
    mips_msa_v16u8 x4_2 = mips_msa_xtime(x2_2);
    mips_msa_v16u8 x4_3 = mips_msa_xtime(x2_3);
    mips_msa_v16u8 x8_0 = mips_msa_xtime(x4_0);
    mips_msa_v16u8 x8_1 = mips_msa_xtime(x4_1);
    mips_msa_v16u8 x8_2 = mips_msa_xtime(x4_2);
    mips_msa_v16u8 x8_3 = mips_msa_xtime(x4_3);

    return (x8_0 ^ x4_0 ^ x2_0) ^ (x8_1 ^ x2_1 ^ a1) ^
           (x8_2 ^ x4_2 ^ a2) ^ (x8_3 ^ a3);
}

static int mips_msa_valid_rounds(unsigned rounds)
{
    return rounds == 10u || rounds == 12u || rounds == 14u;
}

static void mips_msa_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                   const uint8_t *rk, unsigned rounds)
{
    mips_msa_v16u8 state = mips_msa_load(in);
    unsigned round;

    state ^= mips_msa_load(rk);
    for (round = 1u; round < rounds; round++) {
        state = mips_msa_sbox(state);
        state = mips_msa_shift_rows(state);
        state = mips_msa_mix_columns(state);
        state ^= mips_msa_load(rk + 16u * round);
    }
    state = mips_msa_sbox(state);
    state = mips_msa_shift_rows(state);
    state ^= mips_msa_load(rk + 16u * rounds);
    mips_msa_store(out, state);
}

static void mips_msa_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                   const uint8_t *rk, unsigned rounds)
{
    mips_msa_v16u8 state = mips_msa_load(in);
    unsigned round;

    state ^= mips_msa_load(rk + 16u * rounds);
    for (round = rounds - 1u; round > 0u; round--) {
        state = mips_msa_inv_shift_rows(state);
        state = mips_msa_inv_sbox(state);
        state ^= mips_msa_load(rk + 16u * round);
        state = mips_msa_inv_mix_columns(state);
    }
    state = mips_msa_inv_shift_rows(state);
    state = mips_msa_inv_sbox(state);
    state ^= mips_msa_load(rk);
    mips_msa_store(out, state);
}

#endif /* defined(__mips_msa) */

/* ------------------------------------------------------------------ */
/* AES (MSA byte-vector rounds, standard FIPS round-key layout)       */
/* ------------------------------------------------------------------ */

void aead_mips64_aes_encrypt_block(uint8_t out[16],
                                   const uint8_t in[16],
                                   const uint8_t *rk,
                                   unsigned rounds)
{
#if defined(__mips_msa)
    if (mips_msa_available() && mips_msa_valid_rounds(rounds)) {
        mips_msa_encrypt_block(out, in, rk, rounds);
        return;
    }
#endif
    aead_sp4_aes_encrypt_block(out, in, rk, rounds);
}

void aead_mips64_aes_decrypt_block(uint8_t out[16],
                                   const uint8_t in[16],
                                   const uint8_t *rk,
                                   unsigned rounds)
{
#if defined(__mips_msa)
    if (mips_msa_available() && mips_msa_valid_rounds(rounds)) {
        mips_msa_decrypt_block(out, in, rk, rounds);
        return;
    }
#endif
    aead_sp4_aes_decrypt_block(out, in, rk, rounds);
}

void aead_mips64_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                         uint8_t ctr[16], const uint8_t *rk,
                         unsigned rounds)
{
#if defined(__mips_msa)
    size_t off = 0u;
    uint8_t ks[16];
    unsigned i;

    if (mips_msa_available() && mips_msa_valid_rounds(rounds)) {
        while (off < len) {
            size_t n = len - off;

            if (n > 16u) {
                n = 16u;
            }
            mips_msa_encrypt_block(ks, ctr, rk, rounds);
            for (i = 0u; i < n; i++) {
                out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
            }
            aead_aes_inc_ctr(ctr);
            off += n;
        }
        aead_secure_zero(ks, sizeof(ks));
        return;
    }
#endif
    aead_sp4_aes_ctr(out, in, len, ctr, rk, rounds);
}

void aead_mips64_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                 uint8_t iv[16], const uint8_t *rk,
                                 unsigned rounds)
{
#if defined(__mips_msa)
    size_t off = 0u;
    unsigned i;

    if (mips_msa_available() && mips_msa_valid_rounds(rounds)) {
        while (off + 16u <= len) {
            uint8_t block[16];

            for (i = 0u; i < 16u; i++) {
                block[i] = (uint8_t)(in[off + i] ^ iv[i]);
            }
            mips_msa_encrypt_block(out + off, block, rk, rounds);
            memcpy(iv, out + off, 16u);
            off += 16u;
        }
        return;
    }
#endif
    aead_sp4_aes_cbc_encrypt(out, in, len, iv, rk, rounds);
}

void aead_mips64_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                 uint8_t iv[16], const uint8_t *rk,
                                 unsigned rounds)
{
#if defined(__mips_msa)
    size_t off = 0u;
    unsigned i;

    if (mips_msa_available() && mips_msa_valid_rounds(rounds)) {
        while (off + 16u <= len) {
            uint8_t ct[16];

            memcpy(ct, in + off, sizeof(ct));
            mips_msa_decrypt_block(out + off, ct, rk, rounds);
            for (i = 0u; i < 16u; i++) {
                out[off + i] = (uint8_t)(out[off + i] ^ iv[i]);
            }
            memcpy(iv, ct, sizeof(ct));
            off += 16u;
        }
        return;
    }
#endif
    aead_sp4_aes_cbc_decrypt(out, in, len, iv, rk, rounds);
}

/* ------------------------------------------------------------------ */
/*
 * GHASH / GCM
 *
 * Portable passthrough, deliberately.  MSA (the MIPS SIMD Architecture used by
 * the AES kernels above) has no carry-less multiply: enumerating the
 * assembler's accepted mnemonics for clmul/vclmul/mulgf/vmulgf/bclr/bscl
 * shows none of them exist.  vshf.b shuffles bytes, it does not multiply in
 * GF(2).  There is therefore no instruction to emit, and the differential
 * tests only ever see the portable result.
 */
/* ------------------------------------------------------------------ */

void aead_mips64_ghash(uint8_t acc[16], const uint8_t *h,
                       const uint8_t *data, size_t len)
{
    aead_ghash_soft(acc, h, data, len);
}

/* ------------------------------------------------------------------ */
/* CHACHA20 (MSA, four blocks in parallel)                            */
/* ------------------------------------------------------------------ */

/*
 * Four independent ChaCha20 blocks run side by side, one word per MSA lane:
 * v[k] holds word k of blocks 0..3.  Every operation is one MSA instruction
 * (addv.w / xor.v / slli.w+srai.w+or.v for the rotates), so the 20 rounds cost
 * a quarter of four scalar blocks.
 *
 * Two things a scalar translation gets wrong and this must not:
 *
 *   - Word 12 is the per-lane counter (counter, counter+1, counter+2,
 *     counter+3).  The add-back must restore each lane's own initial value,
 *     not the broadcast base counter.
 *   - The keystream is built in a scratch buffer before XORing.  An in-place
 *     call has out == in, so storing the keystream straight into `out` would
 *     overwrite the plaintext and the XOR would read keystream as plaintext.
 *
 * Byte order: this build is big-endian, and a memcpy of a v4u32 yields the
 * words in memory order, so lane results are stored through an explicit
 * little-endian 32-bit store.  Do not drop that and write the vector straight
 * out: every ChaCha vector would then differ on the wire.
 */

typedef uint32_t mips_msa_v4u32 __attribute__((vector_size(16)));

#define MIPS_SPLAT32(x) ((mips_msa_v4u32){(x), (x), (x), (x)})

/* Rotates are (v << n) | (v >> (32-n)) on unsigned lanes. */
#define MIPS_ROTL32(v, n) (((v) << (n)) | ((v) >> (32u - (n))))

#define MIPS_QR(a, b, c, d)                                                  \
    do {                                                                     \
        (a) = (a) + (b);                                                     \
        (d) = MIPS_ROTL32((d) ^ (a), 16u);                                   \
        (c) = (c) + (d);                                                     \
        (b) = MIPS_ROTL32((b) ^ (c), 12u);                                   \
        (a) = (a) + (b);                                                     \
        (d) = MIPS_ROTL32((d) ^ (a), 8u);                                    \
        (c) = (c) + (d);                                                     \
        (b) = MIPS_ROTL32((b) ^ (c), 7u);                                    \
    } while (0)

static void mips_chacha_permute4(mips_msa_v4u32 v[16])
{
    unsigned i;

    for (i = 0u; i < 10u; i++) {
        MIPS_QR(v[0], v[4], v[8], v[12]);
        MIPS_QR(v[1], v[5], v[9], v[13]);
        MIPS_QR(v[2], v[6], v[10], v[14]);
        MIPS_QR(v[3], v[7], v[11], v[15]);
        MIPS_QR(v[0], v[5], v[10], v[15]);
        MIPS_QR(v[1], v[6], v[11], v[12]);
        MIPS_QR(v[2], v[7], v[8], v[13]);
        MIPS_QR(v[3], v[4], v[9], v[14]);
    }
}

static uint32_t mips_load_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void mips_store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

void aead_mips64_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                              const uint8_t key[32],
                              const uint8_t nonce[12], uint32_t counter)
{
    mips_msa_v4u32 init[16];
    size_t off = 0u;
    unsigned k;

    if (!mips_msa_available()) {
        aead_chacha20_xor(out, in, len, key, nonce, counter);
        return;
    }

    init[0] = MIPS_SPLAT32(0x61707865u);
    init[1] = MIPS_SPLAT32(0x3320646eu);
    init[2] = MIPS_SPLAT32(0x79622d32u);
    init[3] = MIPS_SPLAT32(0x6b206574u);
    for (k = 0u; k < 8u; k++) {
        init[4u + k] = MIPS_SPLAT32(mips_load_le32(key + 4u * k));
    }
    init[12] = MIPS_SPLAT32(0u); /* assigned per lane below */
    init[13] = MIPS_SPLAT32(mips_load_le32(nonce + 0u));
    init[14] = MIPS_SPLAT32(mips_load_le32(nonce + 4u));
    init[15] = MIPS_SPLAT32(mips_load_le32(nonce + 8u));

    while (off + 256u <= len) {
        mips_msa_v4u32 v[16];
        mips_msa_v4u32 ctr;
        uint8_t ks[256];
        unsigned j, m;

        for (k = 0u; k < 16u; k++) {
            v[k] = init[k];
        }
        ctr = MIPS_SPLAT32(counter) + (mips_msa_v4u32){0u, 1u, 2u, 3u};
        v[12] = ctr;
        mips_chacha_permute4(v);
        for (k = 0u; k < 16u; k++) {
            v[k] = v[k] + init[k];
        }
        v[12] = v[12] + ctr;

        for (m = 0u; m < 4u; m++) {
            for (k = 0u; k < 16u; k++) {
                uint32_t words[4];

                memcpy(words, &v[k], 16u);
                mips_store_le32(ks + m * 64u + 4u * k, words[m]);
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

void aead_mips64_poly1305(uint8_t tag[16], const uint8_t key[32],
                          const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
}

#endif /* defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32) */
