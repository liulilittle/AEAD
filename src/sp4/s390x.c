/*
 * s390x.c -- IBM z/Architecture (s390x) hardware acceleration kernels.
 *
 * z/Architecture provides the Message-Security-Assist (MSA) extensions:
 *
 *   KIMD  (SHA-256 message digest)
 *   KLMD  (SHA-512 message digest)
 *   KAES  (AES-128/192/256 cipher)
 *   KMC   (AES-CBC)
 *   KMCTR (AES-CTR)
 *
 * Each instruction operates on a parameter block in memory; the CPU reports
 * facility availability via STFLE (Store Facility List Extended).  aead_cpu.c
 * does NOT gate this backend on any HWCAP bit: CPACF (facility 17) is
 * independent of the vector facility, and Linux's HWCAP_S390_VX says nothing
 * about it, so gating there would disable this table on machines that do have
 * CPACF.
 *
 * Runtime gating: this translation unit is only compiled on __s390x__, and the
 * backend table (sp4_ops.c) is published whenever the target is s390x.  Every
 * hot path performs a one-time SIGILL/SIGSEGV probe; a CPU without CPACF
 * therefore falls back to the portable kernel for the life of the process
 * instead of trapping.

 *
 * Endianness: s390x is big-endian, so AES state and round keys are used in
 * memory order with no byte reversal.
 *
 * This file provides the platform-specific kernel symbols (aead_s390x_aes_*,
 * aead_s390x_ghash, ...) consumed by sp4_ops.c's S390X backend table.
 *
 * CPACF contract (Linux kernel arch/s390/include/asm/cpacf.h,
 * arch/s390/crypto/aes_s390.c):
 *
 *   KM  (opcode 0xb92e, RRE): R0=function code|modifier, R1=param block addr,
 *                             R2=src, R4=dst.
 *   KMC (opcode 0xb92f, RRE): R0=function code|modifier, R1=param block addr,
 *                             R2=src, R4=dst.  CBC, chain value in/out param.
 *   KMCTR(opcode 0xb92d, RRF): R0=function code, R1=param block addr,
 *                              R2=src, R4=dst, R6=counter block addr (updated
 *                              in place by hardware).
 *   KM_AES_128=0x12, KM_AES_192=0x13, KM_AES_256=0x14 (same for KMC/KMCTR).
 *   CPACF_DECRYPT = 0x80 (modifier bit OR'ed into the function code).
 *   KM  parameter block = { key[32] }.
 *   KMC parameter block = { iv[16], key[32] }.
 *   KMCTR parameter block = { key[32] }.
 *
 * The `aes_encrypt_block` backend slot is called with the round-key buffer
 * (src/core/aead_block_api.c:90).  Round-key slot 0 is the raw key (first
 * keylen bytes of the FIPS-197 schedule; see soft/aes_soft.c:265-374), so it
 * can be passed straight to CPACF as the key operand.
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

#if defined(__s390x__)

#include <stdbool.h>

/* ------------------------------------------------------------------ */
/* CPACF opcode / function-code constants                             */
/* ------------------------------------------------------------------ */

#define CPACF_KM      0xb92eu   /* CIPHER MESSAGE (RRE, MSA)            */
#define CPACF_KMC     0xb92fu   /* CIPHER MESSAGE WITH CHAINING (RRE)   */
#define CPACF_KMCTR   0xb92du   /* CIPHER MESSAGE WITH COUNTER (RRF)    */

#define CPACF_KM_AES_128  0x12u
#define CPACF_KM_AES_192  0x13u
#define CPACF_KM_AES_256  0x14u
#define CPACF_DECRYPT     0x80u /* decrypt modifier bit                 */

/* ------------------------------------------------------------------ */
/* Runtime probe: one-time SIGILL-protected capability test           */
/* ------------------------------------------------------------------ */

/* CPACF operands that name an even register (R2, R4, R6) are actually
 * register pairs: the odd neighbour carries the byte count.  Modelling the
 * pair as a 128-bit object is what makes GCC allocate an even/odd pair; a
 * 64-bit union would leave the count register unallocated.  Same shape as
 * Linux's `union register_pair` (arch/s390/include/asm/types.h:10). */
typedef union {
    __extension__ unsigned __int128 pair;
    struct {
        unsigned long even;   /* first operand register                */
        unsigned long odd;    /* length in bytes (or unused)           */
    } s;
} s390x_regpair;

/* The pair must be one even/odd register couple with the count in the odd
 * half.  A 64-bit union would still compile but GCC would never allocate the
 * count register, which is the defect this shape exists to prevent. */
AEAD_STATIC_ASSERT(sizeof(s390x_regpair) == 16u, s390x_regpair_is_a_register_pair);

/* Probe state machine.  A plain `volatile` answer flag is not enough: two
 * threads can both observe "not probed yet" and then race on `jmp` and on the
 * SIGILL/SIGSEGV handlers, so the loser's siglongjmp target is overwritten.
 * Same three-state CAS protocol as aead_cpu.c. */
#define S390X_PROBE_UNINIT 0u
#define S390X_PROBE_BUSY   1u
#define S390X_PROBE_READY  2u
#define S390X_PROBE_ABSENT 3u

typedef struct {
    sigjmp_buf jmp;
} s390x_probe_t;

static s390x_probe_t s390x_probe;
static uint32_t s390x_probe_state = S390X_PROBE_UNINIT;

static void s390x_sigill_handler(int signo)
{
    (void)signo;
    siglongjmp(s390x_probe.jmp, 1);
}

/* Bit test for one function code inside a KM query capability mask.
 * Layout is the one Linux uses in cpacf_test_func(): bit `func` lives in
 * byte `func >> 3` at mask bit `0x80 >> (func & 7)`. */
static int s390x_mask_has(const uint8_t mask[16], unsigned func)
{
    return (mask[func >> 3] & (uint8_t)(0x80u >> (func & 7u))) != 0u;
}

/* One KM AES-128 encryption with an explicit parameter block.  Kept separate
 * from s390x_aes_km() so the probe below can run the instruction before the
 * portable reference exists, and so a partial-completion retry is uniform. */
static void s390x_km_aes128_raw(uint8_t out[16], const uint8_t in[16],
                                const uint8_t key[16])
{
    s390x_regpair src, dst;

    src.s.even = (unsigned long)in;
    src.s.odd  = 16ul;
    dst.s.even = (unsigned long)out;
    dst.s.odd  = 0ul;
    __asm__ volatile (
        "   lgr   0,%[fc]\n"
        "   lgr   1,%[pba]\n"
        "0: .insn rre,%[opc]<<16,%[dst],%[src]\n"
        "   brc   1,0b\n"
        : [src] "+&d" (src.pair), [dst] "+&d" (dst.pair)
        : [fc] "d" ((unsigned long)CPACF_KM_AES_128),
          [pba] "d" ((unsigned long)key), [opc] "i" (CPACF_KM)
        : "cc", "memory", "0", "1"
    );
}

static int s390x_probe_run(void)
{
    void (*old_handler_ill)(int);
    void (*old_handler_segv)(int);
    volatile int ok;   /* volatile: assigned before siglongjmp may return */
    uint8_t mask[16];
    uint8_t probe_out[16];
    uint8_t ref_out[16];
    uint8_t rk[240];
    static const uint8_t probe_key[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const uint8_t probe_in[16] = {
        0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
        0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
    };
    unsigned rounds = 0u;
    int faulted;

    old_handler_ill   = signal(SIGILL,   s390x_sigill_handler);
    old_handler_segv  = signal(SIGSEGV,  s390x_sigill_handler);

    faulted = sigsetjmp(s390x_probe.jmp, 1) != 0;
    ok = 0;
    if (!faulted) {
        memset(mask, 0, sizeof(mask));
        __asm__ volatile (
            "   lgr   0,%[fc]\n"
            "   lgr   1,%[m]\n"
            "   .insn rre,%[opc]<<16,2,4\n"
            : "=m" (mask[0])
            : [fc] "d" (0ul), [m] "d" ((unsigned long)mask),
              [opc] "i" (CPACF_KM)
            : "cc", "memory", "0", "1"
        );
        /* Not faulting is not enough: an emulator may no-op the query (mask
         * stays zeroed) or advertise nothing.  Require the AES codes, then
         * prove the path really computes AES by diffing one block against
         * the portable kernel. */
        if (s390x_mask_has(mask, CPACF_KM_AES_128) &&
            s390x_mask_has(mask, CPACF_KM_AES_192) &&
            s390x_mask_has(mask, CPACF_KM_AES_256)) {
            s390x_km_aes128_raw(probe_out, probe_in, probe_key);
            aead_aes_expand_key(rk, probe_key, 16u, &rounds);
            aead_sp4_aes_encrypt_block(ref_out, probe_in, rk, rounds);
            ok = memcmp(probe_out, ref_out, 16u) == 0;
        }
    }

    signal(SIGILL,   old_handler_ill);
    signal(SIGSEGV,  old_handler_segv);
    return ok;
}

/* Returns a cached answer; only the CAS winner installs the signal handlers
 * and touches `jmp`, the rest spin until it publishes READY/ABSENT. */
static int s390x_cpacf_available(void)
{
    uint32_t state = aead_atomic_load_u32(&s390x_probe_state);
    int ok;

    if (state == S390X_PROBE_READY) {
        return 1;
    }
    if (state == S390X_PROBE_ABSENT) {
        return 0;
    }
    if (aead_atomic_cas_u32(&s390x_probe_state, S390X_PROBE_UNINIT,
                            S390X_PROBE_BUSY)) {
        ok = s390x_probe_run();
        aead_atomic_store_u32(&s390x_probe_state,
                              ok ? S390X_PROBE_READY : S390X_PROBE_ABSENT);
        return ok;
    }
    do {
        state = aead_atomic_load_u32(&s390x_probe_state);
    } while (state == S390X_PROBE_BUSY);
    return state == S390X_PROBE_READY;
}

/* ------------------------------------------------------------------ */
/* AES-128/192/256 single block (KM)                                  */
/* ------------------------------------------------------------------ */

static unsigned s390x_km_fc(unsigned rounds)
{
    switch (rounds) {
    case 10u:  return CPACF_KM_AES_128;
    case 12u:  return CPACF_KM_AES_192;
    case 14u:  return CPACF_KM_AES_256;
    default:   return 0u;
    }
}

static void s390x_aes_km(uint8_t out[16], const uint8_t in[16],
                         const uint8_t *rk, unsigned rounds, int decrypt)
{
    unsigned long fc = s390x_km_fc(rounds);
    /* CPACF parameter blocks are read as doublewords, so the buffer must be
     * at least 8-byte aligned.  Spell that out rather than relying on the
     * default alignment of a byte array. */
    uint8_t param[32] __attribute__((aligned(8)));
    s390x_regpair src, dst;

    if (fc == 0u) {
        /* Invalid rounds: portable path. */
        if (decrypt) {
            aead_sp4_aes_decrypt_block(out, in, rk, rounds);
        } else {
            aead_sp4_aes_encrypt_block(out, in, rk, rounds);
        }
        return;
    }

    if (decrypt) {
        fc |= CPACF_DECRYPT;
    }

    /* Round-key slot 0 is the raw key (first keylen bytes). */
    if (rounds == 10u) {
        memcpy(param, rk, 16u);
    } else if (rounds == 12u) {
        memcpy(param, rk, 24u);
    } else {
        memcpy(param, rk, 32u);
    }

    src.s.even = (unsigned long)in;
    src.s.odd  = 16ul;
    dst.s.even = (unsigned long)out;
    dst.s.odd  = 0ul;
    __asm__ volatile (
        "   lgr   0,%[fc]\n"
        "   lgr   1,%[pba]\n"
        "0: .insn rre,%[opc]<<16,%[dst],%[src]\n"
        "   brc   1,0b\n"
        : [src] "+&d" (src.pair), [dst] "+&d" (dst.pair)
        : [fc] "d" (fc), [pba] "d" ((unsigned long)param),
          [opc] "i" (CPACF_KM)
        : "cc", "memory", "0", "1"
    );
}

void aead_s390x_aes_encrypt_block(uint8_t out[16],
                                  const uint8_t in[16],
                                  const uint8_t *rk,
                                  unsigned rounds)
{
    if (!s390x_cpacf_available()) {
        aead_sp4_aes_encrypt_block(out, in, rk, rounds);
        return;
    }
    s390x_aes_km(out, in, rk, rounds, 0);
}

void aead_s390x_aes_decrypt_block(uint8_t out[16],
                                  const uint8_t in[16],
                                  const uint8_t *rk,
                                  unsigned rounds)
{
    if (!s390x_cpacf_available()) {
        aead_sp4_aes_decrypt_block(out, in, rk, rounds);
        return;
    }
    s390x_aes_km(out, in, rk, rounds, 1);
}

/* ------------------------------------------------------------------ */
/* AES-CTR (KMCTR)                                                    */
/* ------------------------------------------------------------------ */

void aead_s390x_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                        uint8_t ctr[16], const uint8_t *rk,
                        unsigned rounds)
{
    unsigned long fc = s390x_km_fc(rounds);
    /* CPACF parameter blocks are read as doublewords, so the buffer
     * must be at least 8-byte aligned.  Spell that out rather than
     * relying on the default alignment of a byte array. */
    uint8_t param[32] __attribute__((aligned(8)));
    uint8_t cblk[16];
    size_t off = 0u;
    s390x_regpair src, dst, cntr;

    if (fc == 0u || !s390x_cpacf_available()) {
        aead_sp4_aes_ctr(out, in, len, ctr, rk, rounds);
        return;
    }

    if (rounds == 10u) {
        memcpy(param, rk, 16u);
    } else if (rounds == 12u) {
        memcpy(param, rk, 24u);
    } else {
        memcpy(param, rk, 32u);
    }

    while (off < len) {
        size_t n = len - off;

        if (n < 16u) {
            /* KMCTR, like KM and KMC, takes a whole-block length operand;
             * OpenSSL pads to a full block before issuing it
             * (aes-s390x.pl:1240-1248).  A short tail therefore takes its
             * keystream from one KM block instead. */
            uint8_t ks[16];
            size_t i;

            s390x_aes_km(ks, ctr, rk, rounds, 0);
            for (i = 0u; i < n; i++) {
                out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
            }
            aead_aes_inc_ctr(ctr);
            off += n;
            break;
        }

        /* Feed a private copy of the counter block and advance our own copy,
         * so the result does not depend on whether the facility writes the
         * counter back to memory. */
        memcpy(cblk, ctr, 16u);
        src.s.even = (unsigned long)(in + off);
        src.s.odd  = 16ul;
        dst.s.even = (unsigned long)(out + off);
        dst.s.odd  = 0ul;
        cntr.s.even = (unsigned long)cblk;
        cntr.s.odd  = 0ul;
        __asm__ volatile (
            "   lgr   0,%[fc]\n"
            "   lgr   1,%[pba]\n"
            "0: .insn rrf,%[opc]<<16,%[dst],%[src],%[ctr],0\n"
            "   brc   1,0b\n"
            : [src] "+&d" (src.pair), [dst] "+&d" (dst.pair),
              [ctr] "+&d" (cntr.pair)
            : [fc] "d" (fc), [pba] "d" ((unsigned long)param),
              [opc] "i" (CPACF_KMCTR)
            : "cc", "memory", "0", "1"
        );
        aead_aes_inc_ctr(ctr);
        off += 16u;
    }
}

/* ------------------------------------------------------------------ */
/* AES-CBC (KMC)                                                      */
/* ------------------------------------------------------------------ */

static void s390x_aes_kmc(uint8_t *out, const uint8_t *in, size_t len,
                          uint8_t iv[16], const uint8_t *rk,
                          unsigned rounds, int decrypt)
{
    unsigned long fc = s390x_km_fc(rounds);
    /* { iv[16], key[32] }; doubleword aligned for the same reason. */
    uint8_t param[48] __attribute__((aligned(8)));
    size_t off = 0u;
    s390x_regpair src, dst;

    if (fc == 0u || !s390x_cpacf_available()) {
        if (decrypt) {
            aead_sp4_aes_cbc_decrypt(out, in, len, iv, rk, rounds);
        } else {
            aead_sp4_aes_cbc_encrypt(out, in, len, iv, rk, rounds);
        }
        return;
    }

    if (decrypt) {
        fc |= CPACF_DECRYPT;
    }

    if (rounds == 10u) {
        memcpy(param + 16, rk, 16u);
    } else if (rounds == 12u) {
        memcpy(param + 16, rk, 24u);
    } else {
        memcpy(param + 16, rk, 32u);
    }

    /* KMC reads the chaining value from param[0..15] and writes the trailing
     * ciphertext block back there, for both directions.  A tail shorter than
     * one block is left untouched, matching the portable kernel. */
    memcpy(param, iv, 16u);
    while (off + 16u <= len) {
        src.s.even = (unsigned long)(in + off);
        src.s.odd  = 16ul;
        dst.s.even = (unsigned long)(out + off);
        dst.s.odd  = 0ul;
        __asm__ volatile (
            "   lgr   0,%[fc]\n"
            "   lgr   1,%[pba]\n"
            "0: .insn rre,%[opc]<<16,%[dst],%[src]\n"
            "   brc   1,0b\n"
            : [src] "+&d" (src.pair), [dst] "+&d" (dst.pair)
            : [fc] "d" (fc), [pba] "d" ((unsigned long)param),
              [opc] "i" (CPACF_KMC)
            : "cc", "memory", "0", "1"
        );
        off += 16u;
    }
    memcpy(iv, param, 16u);
}

void aead_s390x_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t iv[16], const uint8_t *rk,
                                unsigned rounds)
{
    s390x_aes_kmc(out, in, len, iv, rk, rounds, 0);
}

void aead_s390x_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t iv[16], const uint8_t *rk,
                                unsigned rounds)
{
    s390x_aes_kmc(out, in, len, iv, rk, rounds, 1);
}

/* ------------------------------------------------------------------ */
/*
 * GHASH / GCM
 *
 * Portable passthrough, deliberately.  CPACF has no standalone GF(2^128)
 * multiply: KM/KMC/KMCTR implement the whole GCM/GMAC *modes* (and so use GHASH
 * internally), but the backend interface takes a raw GHASH step with an
 * arbitrary H and accumulator, which those function codes cannot express.
 * KIMD/KLMD are message digests, not carry-less multiplies.  Verified against
 * the facility list this file already relies on; there is no encoding to emit.
 */
/* ------------------------------------------------------------------ */

void aead_s390x_ghash(uint8_t acc[16], const uint8_t *h,
                      const uint8_t *data, size_t len)
{
    aead_ghash_soft(acc, h, data, len);
}

/* ------------------------------------------------------------------ */
/* ------------------------------------------------------------------ */
/* CHACHA20 (VX, four blocks in parallel)                             */
/* ------------------------------------------------------------------ */

/*
 * z/Architecture's vector facility (VX, facility 129, z13 and later) has
 * element-wise 32-bit add, xor and rotate-left, which is exactly a ChaCha
 * quarter round.  The state is transposed -- vector k holds word k of four
 * independent blocks -- so twenty rounds cost a quarter of four scalar blocks.
 *
 * Two properties this must get right:
 *
 *   - Word 12 is the per-lane counter.  The add-back has to restore each
 *     lane's own initial value, not the broadcast base counter.
 *   - The keystream goes to a scratch buffer before being XORed.  An in-place
 *     call has out == in, so storing keystream straight into `out` would make
 *     the XOR read keystream back as plaintext.
 *
 * Everything here is inline asm, deliberately.  VX can be used without raising
 * -march (verified: plain `s390x-linux-gnu-gcc -O2` accepts these mnemonics and
 * `qemu-s390x -cpu max` executes them), so this file's AES and GHASH code keeps
 * whatever ISA level the toolchain defaults to and only the instructions below
 * need VX.  The alternative -- -march=z13 for the whole translation unit --
 * would make every function in the file require z13.
 *
 * Byte order: this is a big-endian target, so a 16-byte vector word maps to
 * memory in big-endian order.  ChaCha words are little-endian, so both the
 * key/nonce load and the keystream store are explicit byte swaps.
 */

/* Load `src` (four little-endian ChaCha words) into $v0 and store it as one
 * vector into `dst` (four big-endian memory words).  The swap is per word. */
static uint32_t s390x_load_le32(const uint8_t *p)
{
    return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[1] << 8) | (uint32_t)p[0];
}

static void s390x_store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

/* One ChaCha quarter round over four vectors.  Same instruction sequence as
 * the reference: add, xor, rotate 16 / 12 / 8 / 7. */
static void s390x_vx_qr(uint32_t a[4], uint32_t b[4], uint32_t c[4],
                        uint32_t d[4])
{
    __asm__ volatile(
        "vl     %%v0,%0\n\t"
        "vl     %%v1,%1\n\t"
        "vl     %%v2,%2\n\t"
        "vl     %%v3,%3\n\t"
        "vaf    %%v0,%%v0,%%v1\n\t"
        "vx     %%v3,%%v3,%%v0\n\t"
        "verllf %%v3,%%v3,16\n\t"
        "vaf    %%v2,%%v2,%%v3\n\t"
        "vx     %%v1,%%v1,%%v2\n\t"
        "verllf %%v1,%%v1,12\n\t"
        "vaf    %%v0,%%v0,%%v1\n\t"
        "vx     %%v3,%%v3,%%v0\n\t"
        "verllf %%v3,%%v3,8\n\t"
        "vaf    %%v2,%%v2,%%v3\n\t"
        "vx     %%v1,%%v1,%%v2\n\t"
        "verllf %%v1,%%v1,7\n\t"
        "vst    %%v0,%0\n\t"
        "vst    %%v1,%1\n\t"
        "vst    %%v2,%2\n\t"
        "vst    %%v3,%3"
        : "+m"(*(uint32_t (*)[4])a), "+m"(*(uint32_t (*)[4])b),
          "+m"(*(uint32_t (*)[4])c), "+m"(*(uint32_t (*)[4])d)
        :: "v0", "v1", "v2", "v3", "memory", "cc");
}

/* Vector add: out = a + b (four 32-bit lanes). */
static void s390x_vx_add(uint32_t out[4], const uint32_t a[4],
                         const uint32_t b[4])
{
    __asm__ volatile("vl  %%v0,%1\n\t"
                     "vl  %%v1,%2\n\t"
                     "vaf %%v0,%%v0,%%v1\n\t"
                     "vst %%v0,%0"
                     : "=m"(*(uint32_t (*)[4])out)
                     : "m"(*(const uint32_t (*)[4])a),
                       "m"(*(const uint32_t (*)[4])b)
                     : "v0", "v1", "memory", "cc");
}

/*
 * VX probe.  A CPU without the vector facility raises a *floating point
 * exception* (SIGFPE, signal 8) for VX encodings, not SIGILL -- measured with
 * `qemu-s390x -cpu z900`.  The CPACF probe in this file only installs SIGILL
 * and SIGSEGV, so a shared handler would let a missing-VX machine die instead
 * of falling back.  This probe installs all three.
 */
#define S390X_VX_UNINIT 0u
#define S390X_VX_BUSY   1u
#define S390X_VX_READY  2u
#define S390X_VX_ABSENT 3u

typedef struct {
    sigjmp_buf jmp;
    volatile int ok;
} s390x_vx_probe_t;

static s390x_vx_probe_t s390x_vx_probe;
static uint32_t s390x_vx_state = S390X_VX_UNINIT;

static void s390x_vx_fault_handler(int signo)
{
    (void)signo;
    siglongjmp(s390x_vx_probe.jmp, 1);
}

/* Runs one vector add and checks the arithmetic result, so a model that
 * accepts the encoding but ignores it is not mistaken for support. */
static void s390x_vx_probe_run(void)
{
    void (*old_ill)(int);
    void (*old_segv)(int);
    void (*old_fpe)(int);
    volatile int ok;

    old_ill  = signal(SIGILL,  s390x_vx_fault_handler);
    old_segv = signal(SIGSEGV, s390x_vx_fault_handler);
    old_fpe  = signal(SIGFPE,  s390x_vx_fault_handler);

    ok = 0;
    if (sigsetjmp(s390x_vx_probe.jmp, 1) == 0) {
        uint32_t a[4] = {1u, 2u, 3u, 4u};
        uint32_t b[4] = {0x10u, 0x20u, 0x30u, 0x40u};
        uint32_t r[4] = {0u, 0u, 0u, 0u};

        s390x_vx_add(r, a, b);
        ok = (r[0] == 0x11u && r[1] == 0x22u && r[2] == 0x33u &&
              r[3] == 0x44u);
    }

    signal(SIGILL,  old_ill);
    signal(SIGSEGV, old_segv);
    signal(SIGFPE,  old_fpe);
    s390x_vx_probe.ok = ok;
}

static int s390x_vx_available(void)
{
    uint32_t state = aead_atomic_load_u32(&s390x_vx_state);

    if (state == S390X_VX_READY) {
        return s390x_vx_probe.ok;
    }
    if (state == S390X_VX_ABSENT) {
        return 0;
    }
    if (aead_atomic_cas_u32(&s390x_vx_state, S390X_VX_UNINIT,
                            S390X_VX_BUSY)) {
        s390x_vx_probe_run();
        aead_atomic_store_u32(&s390x_vx_state,
                              s390x_vx_probe.ok ? S390X_VX_READY
                                                : S390X_VX_ABSENT);
        return s390x_vx_probe.ok;
    }
    do {
        state = aead_atomic_load_u32(&s390x_vx_state);
    } while (state == S390X_VX_BUSY);
    return s390x_vx_probe.ok;
}

void aead_s390x_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                             const uint8_t key[32],
                             const uint8_t nonce[12], uint32_t counter)
{
    uint32_t init[16][4];
    size_t off = 0u;
    unsigned k;

    if (!s390x_vx_available()) {
        aead_chacha20_xor(out, in, len, key, nonce, counter);
        return;
    }

    for (k = 0u; k < 4u; k++) {
        init[0][k] = 0x61707865u;
        init[1][k] = 0x3320646eu;
        init[2][k] = 0x79622d32u;
        init[3][k] = 0x6b206574u;
    }
    for (k = 0u; k < 8u; k++) {
        uint32_t w = s390x_load_le32(key + 4u * k);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            init[4u + k][j] = w;
        }
    }
    for (k = 0u; k < 4u; k++) {
        init[12][k] = 0u; /* per-lane below */
    }
    for (k = 0u; k < 3u; k++) {
        uint32_t w = s390x_load_le32(nonce + 4u * k);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            init[13u + k][j] = w;
        }
    }

    while (off + 256u <= len) {
        uint32_t v[16][4];
        uint32_t ctr[4];
        uint8_t ks[256];
        unsigned m, j;

        for (k = 0u; k < 16u; k++) {
            for (j = 0u; j < 4u; j++) {
                v[k][j] = init[k][j];
            }
        }
        for (j = 0u; j < 4u; j++) {
            ctr[j] = counter + j;
            v[12][j] = ctr[j];
        }

        for (k = 0u; k < 10u; k++) {
            s390x_vx_qr(v[0], v[4], v[8], v[12]);
            s390x_vx_qr(v[1], v[5], v[9], v[13]);
            s390x_vx_qr(v[2], v[6], v[10], v[14]);
            s390x_vx_qr(v[3], v[7], v[11], v[15]);
            s390x_vx_qr(v[0], v[5], v[10], v[15]);
            s390x_vx_qr(v[1], v[6], v[11], v[12]);
            s390x_vx_qr(v[2], v[7], v[8], v[13]);
            s390x_vx_qr(v[3], v[4], v[9], v[14]);
        }

        for (k = 0u; k < 16u; k++) {
            s390x_vx_add(v[k], v[k], init[k]);
        }
        s390x_vx_add(v[12], v[12], ctr);

        for (m = 0u; m < 4u; m++) {
            for (k = 0u; k < 16u; k++) {
                s390x_store_le32(ks + m * 64u + 4u * k, v[k][m]);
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

void aead_s390x_poly1305(uint8_t tag[16], const uint8_t key[32],
                         const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
}

#endif /* __s390x__ */
