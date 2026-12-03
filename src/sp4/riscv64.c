/*
 * riscv64.c -- RISC-V 64 hardware acceleration kernels.
 *
 * RISC-V provides the Zkne/Zknd scalar cryptography extensions (AES encrypt/
 * decrypt), ratified as part of the RISC-V scalar cryptography specification.
 * The portable kernel (aead_sp4_aes_*, published by aes_ilp.c) is always
 * correct; this file publishes real Zkne/Zknd kernels plus a one-time
 * SIGILL-probe capability gate so a CPU without the extension silently falls
 * back to the portable path.
 *
 * Endianness / layout: the RISC-V targets in this tree are little-endian and
 * the instruction operates on the standard FIPS-197 column-major state as held
 * in two 64-bit registers (verified experimentally against a portable
 * SubBytes+ShiftRows+MixColumns reference: byte i of the block is state byte i,
 * i.e. state[r][c] = block[4c + r]).
 *
 * Zkne/Zknd contract (RISC-V scalar crypto spec; usage cross-checked against
 * OpenSSL crypto/aes/asm/aes-riscv64-zkn.pl):
 *
 *   aes64es  rd, rs1, rs2   final-round encrypt: SubBytes+ShiftRows
 *                           (rs2 supplies rotation help; NOT a round key)
 *   aes64esm rd, rs1, rs2   middle-round encrypt: SubBytes+ShiftRows+MixColumns
 *   aes64ds  rd, rs1, rs2   final-round decrypt: InvSubBytes+InvShiftRows
 *   aes64dsm rd, rs1, rs2   middle-round decrypt: InvSubBytes+InvShiftRows+
 *                           InvMixColumns
 *   aes64im  rd, rs1        InvMixColumns on the two columns of rs1
 *
 * IMPORTANT: none of these instructions adds a round key.  One AES state is
 * spread over TWO 64-bit registers, and a middle round needs TWO instructions
 * with swapped operands (the second one produces the upper half of the state).
 * The AddRoundKey is a plain XOR against the schedule words.
 *
 * Encryption:
 *   q0/q1 = in ^ rk[0]
 *   for r in 1..rounds-1:  q2 = aes64esm(q0,q1); q3 = aes64esm(q1,q0);
 *                          q0 = q2 ^ rk[r].lo; q1 = q3 ^ rk[r].hi
 *   q2 = aes64es(q0,q1); q3 = aes64es(q1,q0);
 *   out = (q2 ^ rk[rounds].lo, q3 ^ rk[rounds].hi)
 *
 * Decryption uses the "equivalent inverse cipher": the intermediate round keys
 * are passed through aes64im, exactly as OpenSSL's rv64i_zknd_decrypt does.
 *
 * The `aes_encrypt_block` backend slot is called with the round-key buffer
 * (src/core/aead_block_api.c:90), i.e. the full FIPS-197 schedule, and
 * `rounds` is 10/12/14 for AES-128/192/256.
 *
 * Copyright waived (CC0-1.0).
 */
#define _GNU_SOURCE
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"
#include "../core/aead_atomic.h"

#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__riscv) && (__riscv_xlen == 64)

#include <stdbool.h>

/* ------------------------------------------------------------------ */
/* Runtime probe: one-time SIGILL-protected capability test           */
/* ------------------------------------------------------------------ */

/* Probe state machine.  A plain `volatile` flag is not enough: two threads can
 * both observe "not probed yet" and then race on `jmp` and on the SIGILL
 * handler, so the loser's siglongjmp target is overwritten (SIGSEGV under
 * concurrent first use).  Same three-state CAS protocol as aead_cpu.c. */
#define RISCV64_PROBE_UNINIT 0u
#define RISCV64_PROBE_BUSY   1u
#define RISCV64_PROBE_READY  2u

typedef struct {
    volatile int zkne;    /* 1 = AES encrypt instructions usable   */
    volatile int zknd;    /* 1 = AES decrypt instructions usable   */
    volatile int zbkc;    /* 1 = clmul/clmulh (carry-less mul) usable */
    sigjmp_buf jmp;
} riscv64_probe_t;

static riscv64_probe_t riscv64_probe;
static uint32_t riscv64_probe_state = RISCV64_PROBE_UNINIT;

static void riscv64_sigill_handler(int signo)
{
    (void)signo;
    siglongjmp(riscv64_probe.jmp, 1);
}

static void riscv64_probe_run(void)
{
    void (*old_handler)(int);

    old_handler = signal(SIGILL, riscv64_sigill_handler);

    if (sigsetjmp(riscv64_probe.jmp, 1) == 0) {
        uint64_t t;
        __asm__ volatile ("aes64es %0, %1, %2\n"
                          : "=r" (t) : "r" ((uint64_t)0), "r" ((uint64_t)0));
        riscv64_probe.zkne = 1;
        (void)t;
    }

    if (sigsetjmp(riscv64_probe.jmp, 1) == 0) {
        uint64_t t;
        __asm__ volatile ("aes64ds %0, %1, %2\n"
                          : "=r" (t) : "r" ((uint64_t)0), "r" ((uint64_t)0));
        riscv64_probe.zknd = 1;
        (void)t;
    }

    /*
     * clmul is Zbkc, which the ratified scalar-crypto profile bundles with
     * Zkn -- `-march=rv64imafdc_zkn_zknd` accepts the builtin and emits the
     * instruction, while plain rv64gc rejects it.  It is still probed
     * separately: a CPU can in principle implement Zkn without Zbkc, and the
     * GHASH kernel must not fault on one that does.
     */
    if (sigsetjmp(riscv64_probe.jmp, 1) == 0) {
        uint64_t t;
        __asm__ volatile ("clmul %0, %1, %2\n"
                          : "=r" (t) : "r" ((uint64_t)1), "r" ((uint64_t)1));
        riscv64_probe.zbkc = 1;
        (void)t;
    }

    signal(SIGILL, old_handler);
}

/* Returns only once the probe has a final answer; the CAS winner is the only
 * thread that installs the handler and touches `jmp`. */
static void riscv64_probe_once(void)
{
    uint32_t state = aead_atomic_load_u32(&riscv64_probe_state);

    if (state == RISCV64_PROBE_READY) {
        return;
    }
    if (aead_atomic_cas_u32(&riscv64_probe_state, RISCV64_PROBE_UNINIT,
                            RISCV64_PROBE_BUSY)) {
        riscv64_probe_run();
        aead_atomic_store_u32(&riscv64_probe_state, RISCV64_PROBE_READY);
        return;
    }
    /* Another thread is probing: it publishes READY before returning, and the
     * window is a handful of instructions, so a bounded spin needs no lock. */
    do {
        state = aead_atomic_load_u32(&riscv64_probe_state);
    } while (state == RISCV64_PROBE_BUSY);
}

/* ------------------------------------------------------------------ */
/* AES-128/192/256 single block (Zkne encrypt / Zknd decrypt)          */
/* ------------------------------------------------------------------ */

static void riscv64_ld64(uint64_t *v, const uint8_t *p)
{
    memcpy(v, p, sizeof(*v));
}

static void riscv64_st64(uint8_t *p, uint64_t v)
{
    memcpy(p, &v, sizeof(v));
}

/* The Zkn instructions are declared volatile with a "memory" clobber: the AES
 * state moves between memory (the block buffer / key schedule) and two 64-bit
 * registers every round, so the compiler must not assume either side is
 * unchanged across the asm. */
#define RISCV64_AESM(OP, DST, A, B)                                          \
    __asm__ volatile (OP " %0, %1, %2\n"                                     \
                      : "=&r" (DST) : "r" (A), "r" (B) : "memory")

#define RISCV64_AESI(OP, DST, A)                                             \
    __asm__ volatile (OP " %0, %1\n" : "=&r" (DST) : "r" (A) : "memory")

static void riscv64_zkne_encrypt(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    uint64_t q0, q1, q2, q3, t0, t1;
    unsigned r;

    riscv64_ld64(&q0, in + 0);
    riscv64_ld64(&q1, in + 8);
    riscv64_ld64(&t0, rk + 0);
    riscv64_ld64(&t1, rk + 8);
    q0 ^= t0;
    q1 ^= t1;

    for (r = 1u; r < rounds; r++) {
        RISCV64_AESM("aes64esm", q2, q0, q1);
        RISCV64_AESM("aes64esm", q3, q1, q0);
        riscv64_ld64(&t0, rk + 16u * r + 0u);
        riscv64_ld64(&t1, rk + 16u * r + 8u);
        q0 = q2 ^ t0;
        q1 = q3 ^ t1;
    }

    RISCV64_AESM("aes64es", q2, q0, q1);
    RISCV64_AESM("aes64es", q3, q1, q0);
    riscv64_ld64(&t0, rk + 16u * rounds + 0u);
    riscv64_ld64(&t1, rk + 16u * rounds + 8u);
    riscv64_st64(out + 0, q2 ^ t0);
    riscv64_st64(out + 8, q3 ^ t1);
}

static void riscv64_zknd_decrypt(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    uint64_t q0, q1, q2, q3, t0, t1;
    unsigned r;

    riscv64_ld64(&q0, in + 0);
    riscv64_ld64(&q1, in + 8);
    riscv64_ld64(&t0, rk + 16u * rounds + 0u);
    riscv64_ld64(&t1, rk + 16u * rounds + 8u);
    q0 ^= t0;
    q1 ^= t1;

    for (r = rounds - 1u; r >= 1u; r--) {
        RISCV64_AESM("aes64dsm", q2, q0, q1);
        RISCV64_AESM("aes64dsm", q3, q1, q0);
        riscv64_ld64(&t0, rk + 16u * r + 0u);
        riscv64_ld64(&t1, rk + 16u * r + 8u);
        RISCV64_AESI("aes64im", t0, t0);
        RISCV64_AESI("aes64im", t1, t1);
        q0 = q2 ^ t0;
        q1 = q3 ^ t1;
    }

    RISCV64_AESM("aes64ds", q2, q0, q1);
    RISCV64_AESM("aes64ds", q3, q1, q0);
    riscv64_ld64(&t0, rk + 0);
    riscv64_ld64(&t1, rk + 8);
    riscv64_st64(out + 0, q2 ^ t0);
    riscv64_st64(out + 8, q3 ^ t1);
}

void aead_riscv64_aes_encrypt_block(uint8_t out[16],
                                    const uint8_t in[16],
                                    const uint8_t *rk,
                                    unsigned rounds)
{
    riscv64_probe_once();
    if (riscv64_probe.zkne == 0 ||
        (rounds != 10u && rounds != 12u && rounds != 14u)) {
        aead_sp4_aes_encrypt_block(out, in, rk, rounds);
        return;
    }
    riscv64_zkne_encrypt(out, in, rk, rounds);
}

void aead_riscv64_aes_decrypt_block(uint8_t out[16],
                                    const uint8_t in[16],
                                    const uint8_t *rk,
                                    unsigned rounds)
{
    riscv64_probe_once();
    if (riscv64_probe.zknd == 0 ||
        (rounds != 10u && rounds != 12u && rounds != 14u)) {
        aead_sp4_aes_decrypt_block(out, in, rk, rounds);
        return;
    }
    riscv64_zknd_decrypt(out, in, rk, rounds);
}

/* ------------------------------------------------------------------ */
/* AES-CTR                                                            */
/* ------------------------------------------------------------------ */

void aead_riscv64_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                          uint8_t ctr[16], const uint8_t *rk,
                          unsigned rounds)
{
    size_t off = 0u;
    uint8_t ks[16];

    riscv64_probe_once();
    if (riscv64_probe.zkne == 0 ||
        (rounds != 10u && rounds != 12u && rounds != 14u)) {
        aead_sp4_aes_ctr(out, in, len, ctr, rk, rounds);
        return;
    }

    while (off < len) {
        size_t n = len - off;
        size_t i;
        if (n > 16u) {
            n = 16u;
        }
        riscv64_zkne_encrypt(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        /* Counter is a 128-bit big-endian integer in the AEAD layer. */
        for (i = 16u; i > 0u; i--) {
            if (++ctr[i - 1u] != 0u) {
                break;
            }
        }
        off += n;
    }
    aead_secure_zero(ks, sizeof(ks));
}

/* ------------------------------------------------------------------ */
/* AES-CBC                                                            */
/* ------------------------------------------------------------------ */

void aead_riscv64_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t iv[16], const uint8_t *rk,
                                  unsigned rounds)
{
    size_t off = 0u;
    size_t i;

    riscv64_probe_once();
    if (riscv64_probe.zkne == 0 ||
        (rounds != 10u && rounds != 12u && rounds != 14u)) {
        aead_sp4_aes_cbc_encrypt(out, in, len, iv, rk, rounds);
        return;
    }

    while (off + 16u <= len) {
        uint8_t x[16];
        for (i = 0u; i < 16u; i++) {
            x[i] = (uint8_t)(in[off + i] ^ iv[i]);
        }
        riscv64_zkne_encrypt(out + off, x, rk, rounds);
        memcpy(iv, out + off, 16u);
        off += 16u;
    }
}

void aead_riscv64_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t iv[16], const uint8_t *rk,
                                  unsigned rounds)
{
    size_t off = 0u;
    size_t i;

    riscv64_probe_once();
    if (riscv64_probe.zknd == 0 ||
        (rounds != 10u && rounds != 12u && rounds != 14u)) {
        aead_sp4_aes_cbc_decrypt(out, in, len, iv, rk, rounds);
        return;
    }

    while (off + 16u <= len) {
        uint8_t ct[16];
        for (i = 0u; i < 16u; i++) {
            ct[i] = in[off + i];
        }
        riscv64_zknd_decrypt(out + off, ct, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(out[off + i] ^ iv[i]);
        }
        memcpy(iv, ct, 16u);
        off += 16u;
    }
}

/* ------------------------------------------------------------------ */
/* GHASH (Zbkc: clmul/clmulh, carry-less multiply)                     */
/* ------------------------------------------------------------------ */

/*
 * BIT ORDER
 * ---------
 * GCM numbers bits the other way round from the integer registers: element bit
 * i (the coefficient of x^i) is bit 7-(i mod 8) of byte i/8.  Reversing the bits
 * *within each byte* and reading the 16 bytes as a little-endian integer makes
 * integer bit i equal x^i, the natural bit order clmul uses.  The bytes
 * themselves are NOT reordered.
 *
 * REDUCTION
 * ---------
 * In that standard form the GCM polynomial is x^128 + x^7 + x^2 + x + 1, so the
 * high half of a product folds back with 0x87.
 */

static uint8_t riscv64_bitrev8(uint8_t x)
{
    x = (uint8_t)(((x & 0x55u) << 1) | ((x >> 1) & 0x55u));
    x = (uint8_t)(((x & 0x33u) << 2) | ((x >> 2) & 0x33u));
    return (uint8_t)((x << 4) | (x >> 4));
}

static void riscv64_reflect16(uint8_t out[16], const uint8_t in[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        out[i] = riscv64_bitrev8(in[i]);
    }
}

#define RISCV64_CLMUL(DST, A, B)                                             \
    __asm__ volatile ("clmul %0, %1, %2\n"                                   \
                      : "=&r" (DST) : "r" (A), "r" (B))

#define RISCV64_CLMULH(DST, A, B)                                            \
    __asm__ volatile ("clmulh %0, %1, %2\n"                                  \
                      : "=&r" (DST) : "r" (A), "r" (B))

/* One 128x128 carry-less product into p[0..3], p[0] lowest. */
static void riscv64_ghash_mulraw(const uint8_t a[16], const uint8_t b[16],
                                 uint64_t p[4])
{
    uint64_t a0, a1, b0, b1;
    uint64_t l00, h00, l01, h01, l10, h10, l11, h11;

    memcpy(&a0, a + 0, 8u);
    memcpy(&a1, a + 8, 8u);
    memcpy(&b0, b + 0, 8u);
    memcpy(&b1, b + 8, 8u);

    RISCV64_CLMUL(l00, a0, b0);
    RISCV64_CLMULH(h00, a0, b0);
    RISCV64_CLMUL(l01, a0, b1);
    RISCV64_CLMULH(h01, a0, b1);
    RISCV64_CLMUL(l10, a1, b0);
    RISCV64_CLMULH(h10, a1, b0);
    RISCV64_CLMUL(l11, a1, b1);
    RISCV64_CLMULH(h11, a1, b1);

    /* Carry-less arithmetic has no carries, so the halves are disjoint. */
    p[0] = l00;
    p[1] = h00 ^ l01 ^ l10;
    p[2] = h01 ^ h10 ^ l11;
    p[3] = h11;
}

/* Reduce a 256-bit product (p[0] lowest) mod x^128 + x^7 + x^2 + x + 1. */
static void riscv64_ghash_reduce(const uint64_t p[4], uint64_t r[2])
{
    uint64_t lo = p[2];
    uint64_t hi = p[3];
    uint64_t f0, f1, f2;

    /*
     * Fold the high half down: r = pl ^ (ph * 0x87).  0x87 has degree 7, so
     * each word's product spills into the next.  The spill out of `hi` lands
     * in f2 and must be folded once more; dropping it leaves the top bytes
     * wrong while the middle bytes still match.
     */
    f0 = (lo << 7) ^ (lo << 2) ^ (lo << 1) ^ lo;
    f1 = (hi << 7) ^ (hi << 2) ^ (hi << 1) ^ hi;
    f1 ^= (lo >> 57) ^ (lo >> 62) ^ (lo >> 63);
    f2 = (hi >> 57) ^ (hi >> 62) ^ (hi >> 63);

    r[0] = p[0] ^ f0;
    r[1] = p[1] ^ f1;

    r[0] ^= (f2 << 7) ^ (f2 << 2) ^ (f2 << 1) ^ f2;
    r[1] ^= (f2 >> 57) ^ (f2 >> 62) ^ (f2 >> 63);
}

static void riscv64_ghash_block(uint8_t acc[16], const uint8_t h[16],
                                const uint8_t block[16])
{
    uint8_t x[16], ra[16], rh[16], out[16];
    uint64_t p[4], r[2];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(acc[i] ^ block[i]);
    }
    riscv64_reflect16(ra, x);
    riscv64_reflect16(rh, h);
    riscv64_ghash_mulraw(ra, rh, p);
    riscv64_ghash_reduce(p, r);
    memcpy(out, r, 16u);
    riscv64_reflect16(acc, out);
}

void aead_riscv64_ghash(uint8_t acc[16], const uint8_t *h,
                        const uint8_t *data, size_t len)
{
    size_t off = 0u;

    riscv64_probe_once();
    if (!riscv64_probe.zbkc) {
        aead_ghash_soft(acc, h, data, len);
        return;
    }

    while (off + 16u <= len) {
        riscv64_ghash_block(acc, h, data + off);
        off += 16u;
    }
    if (off < len) {
        uint8_t last[16];
        size_t i;
        size_t n = len - off;

        for (i = 0u; i < 16u; i++) {
            last[i] = 0u;
        }
        for (i = 0u; i < n; i++) {
            last[i] = data[off + i];
        }
        riscv64_ghash_block(acc, h, last);
    }
}

/* ------------------------------------------------------------------ */
/* CHACHA20 / POLY1305 (no RISC-V instructions here; portable)        */
/* ------------------------------------------------------------------ */

void aead_riscv64_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                               const uint8_t key[32],
                               const uint8_t nonce[12], uint32_t counter)
{
    aead_chacha20_xor(out, in, len, key, nonce, counter);
}

void aead_riscv64_poly1305(uint8_t tag[16], const uint8_t key[32],
                           const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
}

#endif /* defined(__riscv) && (__riscv_xlen == 64) */
