/*
 * ppc64le.c -- PowerPC64LE hardware AES (POWER8 vector crypto).
 *
 * POWER8 provides `vcipher` / `vcipherlast` (forward) and `vncipher` /
 * `vncipherlast` (inverse), which perform a full AES round including
 * SubBytes, ShiftRows, MixColumns and AddRoundKey in one instruction.  The
 * measured instruction contract on qemu-ppc64le -cpu power8 is:
 *
 *   vcipher(a, b)      = MixColumns(ShiftRows(SubBytes(a))) ^ b
 *   vcipherlast(a, b)  = ShiftRows(SubBytes(a)) ^ b          (no MixColumns)
 *   vncipher(a, b)     = InvMixColumns(InvShiftRows(InvSubBytes(a))) ^ b
 *   vncipherlast(a, b) = InvShiftRows(InvSubBytes(a)) ^ b    (no InvMixColumns)
 *
 * Endianness (the part a naive port gets wrong).  The vector byte order of the
 * POWER instructions is big-endian: byte 0 of the AES state must be in the
 * leftmost byte of the register.  On powerpc64le a 128-bit load puts memory
 * byte 0 in the rightmost byte, so the state and every round key must be
 * byte-reversed before the chain and the result reversed again.  This was
 * verified against the FIPS-197 AES-128 vector (key 000102..0f, plaintext
 * 00112233..ff, ciphertext 69c4e0d8..c55a) and against the inverse; without
 * the reversal the output is a byte permutation of the right answer, which is
 * exactly the failure a "plausible but wrong" kernel produces.
 *
 * Runtime gating: the table is selected only after aead_cpu.c has confirmed
 * HWCAP2 PPC_FEATURE2_VEC_CRYPTO (src/core/aead_cpu.c), so the instructions
 * below are never executed on a CPU without them.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)

#include <altivec.h>

typedef vector unsigned char ppc_v16;

static ppc_v16 ppc_load(const uint8_t *p)
{
    ppc_v16 v;

    __builtin_memcpy(&v, p, 16u);
    return v;
}

static void ppc_store(uint8_t *p, ppc_v16 v)
{
    __builtin_memcpy(p, &v, 16u);
}

/* Reverse the 16 bytes of a vector (the LE correction). */
static ppc_v16 ppc_rev(ppc_v16 v)
{
    const ppc_v16 mask = {15, 14, 13, 12, 11, 10, 9, 8,
                          7, 6, 5, 4, 3, 2, 1, 0};

    return vec_perm(v, v, mask);
}

static ppc_v16 ppc_vcipher(ppc_v16 a, ppc_v16 b)
{
    ppc_v16 d;

    __asm__ __volatile__("vcipher %0,%1,%2" : "=v"(d) : "v"(a), "v"(b));
    return d;
}

static ppc_v16 ppc_vcipherlast(ppc_v16 a, ppc_v16 b)
{
    ppc_v16 d;

    __asm__ __volatile__("vcipherlast %0,%1,%2" : "=v"(d) : "v"(a), "v"(b));
    return d;
}

static ppc_v16 ppc_vncipher(ppc_v16 a, ppc_v16 b)
{
    ppc_v16 d;

    __asm__ __volatile__("vncipher %0,%1,%2" : "=v"(d) : "v"(a), "v"(b));
    return d;
}

static ppc_v16 ppc_vncipherlast(ppc_v16 a, ppc_v16 b)
{
    ppc_v16 d;

    __asm__ __volatile__("vncipherlast %0,%1,%2" : "=v"(d) : "v"(a), "v"(b));
    return d;
}

/* Reverse every 16-byte round key once per call. */
static void ppc_rev_rk(uint8_t drk[AEAD_AES_RK_BYTES], const uint8_t *rk,
                       unsigned rounds)
{
    unsigned i;

    for (i = 0u; i <= rounds; i++) {
        ppc_store(drk + 16u * i, ppc_rev(ppc_load(rk + 16u * i)));
    }
}

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

void aead_ppc_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds)
{
    uint8_t drk[AEAD_AES_RK_BYTES];
    ppc_v16 s;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_encrypt_block_soft(out, in, rk, rounds);
        return;
    }
    ppc_rev_rk(drk, rk, rounds);
    s = vec_xor(ppc_rev(ppc_load(in)), ppc_load(drk));
    for (i = 1u; i < rounds; i++) {
        s = ppc_vcipher(s, ppc_load(drk + 16u * i));
    }
    s = ppc_vcipherlast(s, ppc_load(drk + 16u * rounds));
    ppc_store(out, ppc_rev(s));
    aead_secure_zero(drk, sizeof(drk));
}

void aead_ppc_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds)
{
    uint8_t drk[AEAD_AES_RK_BYTES];
    ppc_v16 s;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_decrypt_block_soft(out, in, rk, rounds);
        return;
    }
    ppc_rev_rk(drk, rk, rounds);
    s = vec_xor(ppc_rev(ppc_load(in)), ppc_load(drk + 16u * rounds));
    for (i = rounds - 1u; i >= 1u; i--) {
        s = ppc_vncipher(s, ppc_load(drk + 16u * i));
        if (i == 1u) {
            break;
        }
    }
    s = ppc_vncipherlast(s, ppc_load(drk));
    ppc_store(out, ppc_rev(s));
    aead_secure_zero(drk, sizeof(drk));
}

/* ------------------------------------------------------------------ */
/* CTR: four blocks per iteration                                      */
/* ------------------------------------------------------------------ */

void aead_ppc_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    uint8_t drk[AEAD_AES_RK_BYTES];
    size_t off = 0u;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
        return;
    }
    ppc_rev_rk(drk, rk, rounds);

    while (off + 64u <= len) {
        uint8_t cbuf[64];
        uint8_t ks[64];
        ppc_v16 s0, s1, s2, s3;
        ppc_v16 k;

        for (i = 0u; i < 16u; i++) {
            cbuf[i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            cbuf[16u + i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            cbuf[32u + i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            cbuf[48u + i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);

        s0 = vec_xor(ppc_rev(ppc_load(cbuf + 0u)), ppc_load(drk));
        s1 = vec_xor(ppc_rev(ppc_load(cbuf + 16u)), ppc_load(drk));
        s2 = vec_xor(ppc_rev(ppc_load(cbuf + 32u)), ppc_load(drk));
        s3 = vec_xor(ppc_rev(ppc_load(cbuf + 48u)), ppc_load(drk));

        for (i = 1u; i < rounds; i++) {
            k = ppc_load(drk + 16u * i);
            s0 = ppc_vcipher(s0, k);
            s1 = ppc_vcipher(s1, k);
            s2 = ppc_vcipher(s2, k);
            s3 = ppc_vcipher(s3, k);
        }
        k = ppc_load(drk + 16u * rounds);
        s0 = ppc_vcipherlast(s0, k);
        s1 = ppc_vcipherlast(s1, k);
        s2 = ppc_vcipherlast(s2, k);
        s3 = ppc_vcipherlast(s3, k);

        /* Write the keystream to a scratch buffer first: an in-place call has
         * out == in, so XORing straight into `out` would read back the
         * keystream instead of the plaintext. */
        ppc_store(ks + 0u, ppc_rev(s0));
        ppc_store(ks + 16u, ppc_rev(s1));
        ppc_store(ks + 32u, ppc_rev(s2));
        ppc_store(ks + 48u, ppc_rev(s3));

        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
            out[off + 16u + i] = (uint8_t)(in[off + 16u + i] ^ ks[16u + i]);
            out[off + 32u + i] = (uint8_t)(in[off + 32u + i] ^ ks[32u + i]);
            out[off + 48u + i] = (uint8_t)(in[off + 48u + i] ^ ks[48u + i]);
        }
        off += 64u;
    }

    while (off < len) {
        size_t n = len - off;
        uint8_t ks[16];

        if (n > 16u) {
            n = 16u;
        }
        aead_ppc_aes_encrypt_block(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
    }
    aead_secure_zero(drk, sizeof(drk));
}

/* ------------------------------------------------------------------ */
/* CBC                                                                 */
/* ------------------------------------------------------------------ */

void aead_ppc_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds)
{
    uint8_t chain[16];
    size_t off;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_cbc_encrypt_soft(out, in, len, iv, rk, rounds);
        return;
    }
    {
        unsigned c;

        for (c = 0u; c < 16u; c++) {
            chain[c] = iv[c];
        }
    }
    for (off = 0u; off + 16u <= len; off += 16u) {
        uint8_t block[16];
        unsigned i;

        for (i = 0u; i < 16u; i++) {
            block[i] = (uint8_t)(in[off + i] ^ chain[i]);
        }
        aead_ppc_aes_encrypt_block(chain, block, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = chain[i];
        }
    }
    {
        unsigned c;

        for (c = 0u; c < 16u; c++) {
            iv[c] = chain[c];
        }
    }
}

void aead_ppc_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds)
{
    uint8_t drk[AEAD_AES_RK_BYTES];
    uint8_t chain[16];
    size_t off = 0u;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_cbc_decrypt_soft(out, in, len, iv, rk, rounds);
        return;
    }
    ppc_rev_rk(drk, rk, rounds);
    for (i = 0u; i < 16u; i++) {
        chain[i] = iv[i];
    }

    while (off + 64u <= len) {
        uint8_t cbuf[64];
        uint8_t nbuf[64];
        ppc_v16 c0, c1, c2, c3;
        ppc_v16 k;

        for (i = 0u; i < 64u; i++) {
            cbuf[i] = in[off + i];
            nbuf[i] = cbuf[i];
        }
        c0 = vec_xor(ppc_rev(ppc_load(cbuf + 0u)),
                     ppc_load(drk + 16u * rounds));
        c1 = vec_xor(ppc_rev(ppc_load(cbuf + 16u)),
                     ppc_load(drk + 16u * rounds));
        c2 = vec_xor(ppc_rev(ppc_load(cbuf + 32u)),
                     ppc_load(drk + 16u * rounds));
        c3 = vec_xor(ppc_rev(ppc_load(cbuf + 48u)),
                     ppc_load(drk + 16u * rounds));

        for (i = rounds - 1u; i >= 1u; i--) {
            k = ppc_load(drk + 16u * i);
            c0 = ppc_vncipher(c0, k);
            c1 = ppc_vncipher(c1, k);
            c2 = ppc_vncipher(c2, k);
            c3 = ppc_vncipher(c3, k);
            if (i == 1u) {
                break;
            }
        }
        k = ppc_load(drk);
        c0 = ppc_vncipherlast(c0, k);
        c1 = ppc_vncipherlast(c1, k);
        c2 = ppc_vncipherlast(c2, k);
        c3 = ppc_vncipherlast(c3, k);

        ppc_store(cbuf + 0u, ppc_rev(c0));
        ppc_store(cbuf + 16u, ppc_rev(c1));
        ppc_store(cbuf + 32u, ppc_rev(c2));
        ppc_store(cbuf + 48u, ppc_rev(c3));

        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(cbuf[i] ^ chain[i]);
            out[off + 16u + i] = (uint8_t)(cbuf[16u + i] ^ nbuf[i]);
            out[off + 32u + i] = (uint8_t)(cbuf[32u + i] ^ nbuf[16u + i]);
            out[off + 48u + i] = (uint8_t)(cbuf[48u + i] ^ nbuf[32u + i]);
            chain[i] = nbuf[48u + i];
        }
        off += 64u;
    }

    while (off + 16u <= len) {
        uint8_t c[16];
        uint8_t ct[16];

        for (i = 0u; i < 16u; i++) {
            ct[i] = in[off + i];
        }
        aead_ppc_aes_decrypt_block(c, ct, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(c[i] ^ chain[i]);
            chain[i] = ct[i];
        }
        off += 16u;
    }

    for (i = 0u; i < 16u; i++) {
        iv[i] = chain[i];
    }
    aead_secure_zero(drk, sizeof(drk));
}

#endif /* __powerpc64__ */

#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)

/* ------------------------------------------------------------------ */
/* ChaCha20: four blocks in parallel on VSX                           */
/* ------------------------------------------------------------------ */

#define PPC_SPLAT32(x) ((vector unsigned int){(x), (x), (x), (x)})

/*
 * The state is stored transposed: v[k] holds word k of four independent
 * blocks, one per lane.  Every ChaCha operation is then a single VSX
 * instruction, and the 20 rounds cost a quarter of what four scalar blocks
 * cost.  The final add-back uses each lane's own initial counter (word 12),
 * which is the part a scalar translation gets wrong.
 */
#define PPC_QR(a, b, c, d)                                                   \
    do {                                                                     \
        vector unsigned int _r;                                              \
        (a) = vec_add((a), (b));                                             \
        (d) = vec_xor((d), (a));                                             \
        _r = vec_rl((d), PPC_SPLAT32(16u));                                  \
        (d) = _r;                                                            \
        (c) = vec_add((c), (d));                                             \
        (b) = vec_xor((b), (c));                                             \
        _r = vec_rl((b), PPC_SPLAT32(12u));                                  \
        (b) = _r;                                                            \
        (a) = vec_add((a), (b));                                             \
        (d) = vec_xor((d), (a));                                             \
        _r = vec_rl((d), PPC_SPLAT32(8u));                                   \
        (d) = _r;                                                            \
        (c) = vec_add((c), (d));                                             \
        (b) = vec_xor((b), (c));                                             \
        (b) = vec_rl((b), PPC_SPLAT32(7u));                                  \
    } while (0)

static void ppc_chacha_permute4(vector unsigned int v[16])
{
    unsigned i;

    for (i = 0u; i < 10u; i++) {
        PPC_QR(v[0], v[4], v[8], v[12]);
        PPC_QR(v[1], v[5], v[9], v[13]);
        PPC_QR(v[2], v[6], v[10], v[14]);
        PPC_QR(v[3], v[7], v[11], v[15]);
        PPC_QR(v[0], v[5], v[10], v[15]);
        PPC_QR(v[1], v[6], v[11], v[12]);
        PPC_QR(v[2], v[7], v[8], v[13]);
        PPC_QR(v[3], v[4], v[9], v[14]);
    }
}

/* Transpose four vectors of four words into four vectors of four words. */
#define PPC_TRANSPOSE4(v0, v1, v2, v3, t0, t1, t2, t3)                       \
    do {                                                                     \
        vector unsigned int _a0 = vec_mergeh((v0), (v2));                    \
        vector unsigned int _a1 = vec_mergel((v0), (v2));                    \
        vector unsigned int _b0 = vec_mergeh((v1), (v3));                    \
        vector unsigned int _b1 = vec_mergel((v1), (v3));                    \
        (t0) = vec_mergeh(_a0, _b0);                                         \
        (t1) = vec_mergel(_a0, _b0);                                         \
        (t2) = vec_mergeh(_a1, _b1);                                         \
        (t3) = vec_mergel(_a1, _b1);                                         \
    } while (0)

void aead_ppc_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                           const uint8_t key[32], const uint8_t nonce[12],
                           uint32_t counter)
{
    vector unsigned int v[16];
    vector unsigned int init[16];
    vector unsigned int idx = {0u, 1u, 2u, 3u};
    size_t off = 0u;
    unsigned k;

    init[0] = PPC_SPLAT32(0x61707865u);
    init[1] = PPC_SPLAT32(0x3320646eu);
    init[2] = PPC_SPLAT32(0x79622d32u);
    init[3] = PPC_SPLAT32(0x6b206574u);
    for (k = 0u; k < 8u; k++) {
        init[4u + k] = PPC_SPLAT32(aead_load_le32(key + 4u * k));
    }
    init[12] = PPC_SPLAT32(0u); /* word 12 is handled per lane below */
    init[13] = PPC_SPLAT32(aead_load_le32(nonce + 0u));
    init[14] = PPC_SPLAT32(aead_load_le32(nonce + 4u));
    init[15] = PPC_SPLAT32(aead_load_le32(nonce + 8u));

    while (off + 256u <= len) {
        vector unsigned int ctr;

        for (k = 0u; k < 16u; k++) {
            v[k] = init[k];
        }
        ctr = vec_add(PPC_SPLAT32(counter), idx);
        v[12] = ctr;
        ppc_chacha_permute4(v);
        for (k = 0u; k < 16u; k++) {
            v[k] = vec_add(v[k], init[k]);
        }
        /* Word 12 is the per-lane block counter (counter + lane), not the
         * base counter: the add-back must restore each lane's own initial
         * value, which is the bug a scalar translation introduces. */
        v[12] = vec_add(v[12], ctr);

        /* Write the 256-byte keystream to a scratch buffer first, then XOR the
         * plaintext in.  An in-place call has out == in, so storing the
         * keystream straight into `out` would overwrite the plaintext and the
         * XOR would read that keystream back as if it were the plaintext,
         * emitting zeros.  The AES-CTR path above works the same way. */
        {
            uint8_t ks[256];
            unsigned m;

            for (m = 0u; m < 4u; m++) {
                vector unsigned int t0, t1, t2, t3;

                PPC_TRANSPOSE4(v[4u * m + 0u], v[4u * m + 1u],
                               v[4u * m + 2u], v[4u * m + 3u],
                               t0, t1, t2, t3);
                vec_st(t0, 0, (unsigned int *)(void *)(ks + 0u * 64u + 16u * m));
                vec_st(t1, 0, (unsigned int *)(void *)(ks + 1u * 64u + 16u * m));
                vec_st(t2, 0, (unsigned int *)(void *)(ks + 2u * 64u + 16u * m));
                vec_st(t3, 0, (unsigned int *)(void *)(ks + 3u * 64u + 16u * m));
            }
            for (k = 0u; k < 16u; k++) {
                unsigned j;

                for (j = 0u; j < 4u; j++) {
                    out[off + j * 64u + 4u * k + 0u] =
                        (uint8_t)(in[off + j * 64u + 4u * k + 0u] ^
                                  ks[j * 64u + 4u * k + 0u]);
                    out[off + j * 64u + 4u * k + 1u] =
                        (uint8_t)(in[off + j * 64u + 4u * k + 1u] ^
                                  ks[j * 64u + 4u * k + 1u]);
                    out[off + j * 64u + 4u * k + 2u] =
                        (uint8_t)(in[off + j * 64u + 4u * k + 2u] ^
                                  ks[j * 64u + 4u * k + 2u]);
                    out[off + j * 64u + 4u * k + 3u] =
                        (uint8_t)(in[off + j * 64u + 4u * k + 3u] ^
                                  ks[j * 64u + 4u * k + 3u]);
                }
            }
        }
        counter += 4u;
        off += 256u;
    }

    /* Tail: portable kernel. */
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

#endif /* __powerpc64__ */
