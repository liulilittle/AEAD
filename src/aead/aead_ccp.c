/*
 * aead_ccp.c -- ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439).
 *
 * The mode is selected by the nonce length: 12 bytes is ChaCha20-Poly1305,
 * 24 bytes is XChaCha20-Poly1305.  There is no separate function because the
 * frozen contract has none; the nonce length is the selector.
 *
 * Two points are easy to get wrong and are isolated here:
 *   - the Poly1305 key is ChaCha20 block 0 truncated to 32 bytes, and message
 *     encryption starts at block 1                        -> ccp_start()
 *   - Poly1305's length block is LITTLE-endian 64-bit, unlike GCM's
 *     big-endian one                                      -> ccp_final_common()
 *
 * Poly1305 runs incrementally in the portable radix-2^26 form, so update()
 * never re-clamps the key and any fragmentation is byte-identical to the
 * one-shot call.  Because the MAC input is always zero-padded to a multiple of
 * 16 before the length block, every block carries the 2^24 high bit and the
 * partial-block rule never has to be applied mid-stream.
 *
 * WHY POLY1305 DOES NOT GO THROUGH ops->poly1305
 * ----------------------------------------------
 * The `poly1305` slot in aead_backend_ops is a ONE-SHOT interface: it takes
 * the whole message and returns a tag, with no state carried between calls.
 * A streaming context must absorb arbitrary fragments and must produce the
 * same tag for every fragmentation, so it needs an incremental primitive.
 * Calling the one-shot slot from update() would mean buffering the entire
 * message (unbounded memory) or recomputing the MAC from scratch on every
 * fragment (quadratic).  The incremental radix-2^26 state therefore stays
 * here.  `ops->poly1305` has no caller in a released build: the one-shot
 * Poly1305 API (aead_poly1305 / aead_poly1305_verify) also runs this
 * incremental state machine, and only the SP4 self-test (sp4_selftest.c)
 * invokes the slot -- SP4 is not compiled on x86-64 or AArch64.  The slot is
 * still wired so that an out-of-tree backend can supply a one-shot kernel.
 *
 * The bulk of the message can still leave the scalar path: on x86-64 the
 * 8-lane AVX-512 IFMA kernel (aead_poly1305_absorb_ifma, src/x86 the
 * poly1305_ifma.c TU) absorbs whole 8-block groups when it is available.  It is
 * not reachable through aead_backend_ops either -- see ccp_mac_bulk() below,
 * which is the only caller and gates on a per-context probe.  Other
 * architectures have no equivalent bulk hook, so their Poly1305 runs entirely
 * on the radix-2^26 loop in this file.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"
#include "../core/aead_api_internal.h"

#if defined(AEAD_ARCH_X86_64)
/* The 8-lane AVX-512 IFMA Poly1305 kernel (src/x86/poly1305_ifma.c).  It is
 * declared here rather than in a shared header because aead_ccp.c is its only
 * caller: it is an incremental absorb, which no aead_backend_ops slot can
 * express (the `poly1305` slot is one-shot), and the x86 header is not visible
 * to src/aead. */
int aead_poly1305_ifma_ok(void);
void aead_poly1305_absorb_ifma(uint32_t h[5], const uint32_t r[5],
                               const uint8_t *msg, size_t ngroups);
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define P1305_MASK26 ((uint32_t)0x3ffffffu)

/* ------------------------------------------------------------------ */
/* Poly1305 incremental core                                           */
/* ------------------------------------------------------------------ */

static void p1305_init(aead_ccp_state *s, const uint8_t key[32])
{
    s->r[0] = (aead_load_le32(key + 0)) & 0x3ffffffu;
    s->r[1] = (aead_load_le32(key + 3) >> 2) & 0x3ffff03u;
    s->r[2] = (aead_load_le32(key + 6) >> 4) & 0x3ffc0ffu;
    s->r[3] = (aead_load_le32(key + 9) >> 6) & 0x3f03fffu;
    s->r[4] = (aead_load_le32(key + 12) >> 8) & 0x00fffffu;

    s->h[0] = 0u;
    s->h[1] = 0u;
    s->h[2] = 0u;
    s->h[3] = 0u;
    s->h[4] = 0u;

    s->s[0] = aead_load_le32(key + 16);
    s->s[1] = aead_load_le32(key + 20);
    s->s[2] = aead_load_le32(key + 24);
    s->s[3] = aead_load_le32(key + 28);
}

/* Absorb one 16-byte block with the 2^24 high bit. */
static void p1305_block(aead_ccp_state *s, const uint8_t m[16])
{
    uint32_t r0 = s->r[0];
    uint32_t r1 = s->r[1];
    uint32_t r2 = s->r[2];
    uint32_t r3 = s->r[3];
    uint32_t r4 = s->r[4];
    uint32_t s1 = r1 * 5u;
    uint32_t s2 = r2 * 5u;
    uint32_t s3 = r3 * 5u;
    uint32_t s4 = r4 * 5u;
    uint64_t d0;
    uint64_t d1;
    uint64_t d2;
    uint64_t d3;
    uint64_t d4;
    uint64_t c;

    s->h[0] += (aead_load_le32(m + 0)) & 0x3ffffffu;
    s->h[1] += (aead_load_le32(m + 3) >> 2) & 0x3ffffffu;
    s->h[2] += (aead_load_le32(m + 6) >> 4) & 0x3ffffffu;
    s->h[3] += (aead_load_le32(m + 9) >> 6) & 0x3ffffffu;
    s->h[4] += (aead_load_le32(m + 12) >> 8) | (1u << 24);

    d0 = (uint64_t)s->h[0] * r0 + (uint64_t)s->h[1] * s4
       + (uint64_t)s->h[2] * s3 + (uint64_t)s->h[3] * s2
       + (uint64_t)s->h[4] * s1;
    d1 = (uint64_t)s->h[0] * r1 + (uint64_t)s->h[1] * r0
       + (uint64_t)s->h[2] * s4 + (uint64_t)s->h[3] * s3
       + (uint64_t)s->h[4] * s2;
    d2 = (uint64_t)s->h[0] * r2 + (uint64_t)s->h[1] * r1
       + (uint64_t)s->h[2] * r0 + (uint64_t)s->h[3] * s4
       + (uint64_t)s->h[4] * s3;
    d3 = (uint64_t)s->h[0] * r3 + (uint64_t)s->h[1] * r2
       + (uint64_t)s->h[2] * r1 + (uint64_t)s->h[3] * r0
       + (uint64_t)s->h[4] * s4;
    d4 = (uint64_t)s->h[0] * r4 + (uint64_t)s->h[1] * r3
       + (uint64_t)s->h[2] * r2 + (uint64_t)s->h[3] * r1
       + (uint64_t)s->h[4] * r0;

    c = d0 >> 26; d0 &= P1305_MASK26; d1 += c;
    c = d1 >> 26; d1 &= P1305_MASK26; d2 += c;
    c = d2 >> 26; d2 &= P1305_MASK26; d3 += c;
    c = d3 >> 26; d3 &= P1305_MASK26; d4 += c;
    c = d4 >> 26; d4 &= P1305_MASK26; d0 += c * 5u;
    c = d0 >> 26; d0 &= P1305_MASK26; d1 += c;

    s->h[0] = (uint32_t)d0;
    s->h[1] = (uint32_t)d1;
    s->h[2] = (uint32_t)d2;
    s->h[3] = (uint32_t)d3;
    s->h[4] = (uint32_t)d4;
}

/* Absorb arbitrary bytes, buffering a partial block in s->buf. */
static void p1305_absorb(aead_ccp_state *s, const uint8_t *data, size_t len,
                         uint8_t *buflen)
{
    size_t off = 0u;

    if (len == 0u) {
        return;
    }
    if (*buflen != 0u) {
        size_t need = 16u - (size_t)*buflen;
        size_t take = (len < need) ? len : need;

        memcpy(s->buf + *buflen, data, take);
        *buflen = (uint8_t)(*buflen + (uint8_t)take);
        off = take;
        if (*buflen == 16u) {
            p1305_block(s, s->buf);
            *buflen = 0u;
        }
    }
    while (off + 16u <= len) {
        p1305_block(s, data + off);
        off += 16u;
    }
    if (off < len) {
        size_t n = len - off;

        memcpy(s->buf, data + off, n);
        *buflen = (uint8_t)n;
    }
}

/* Absorb the pending partial block zero-padded (the RFC's pad16 step). */
static void p1305_flush(aead_ccp_state *s, uint8_t *buflen)
{
    if (*buflen != 0u) {
        memset(s->buf + *buflen, 0, 16u - (size_t)*buflen);
        p1305_block(s, s->buf);
        *buflen = 0u;
    }
}

static void p1305_final(aead_ccp_state *s, uint8_t tag[16])
{
    uint32_t h0 = s->h[0];
    uint32_t h1 = s->h[1];
    uint32_t h2 = s->h[2];
    uint32_t h3 = s->h[3];
    uint32_t h4 = s->h[4];
    uint32_t c;

    c = h1 >> 26; h1 &= P1305_MASK26; h2 += c;
    c = h2 >> 26; h2 &= P1305_MASK26; h3 += c;
    c = h3 >> 26; h3 &= P1305_MASK26; h4 += c;
    c = h4 >> 26; h4 &= P1305_MASK26; h0 += c * 5u;
    c = h0 >> 26; h0 &= P1305_MASK26; h1 += c;

    {
        uint32_t g0 = h0 + 5u;
        uint32_t g1 = h1;
        uint32_t g2 = h2;
        uint32_t g3 = h3;
        uint32_t g4 = h4;
        uint32_t mask;

        c = g0 >> 26; g0 &= P1305_MASK26; g1 += c;
        c = g1 >> 26; g1 &= P1305_MASK26; g2 += c;
        c = g2 >> 26; g2 &= P1305_MASK26; g3 += c;
        c = g3 >> 26; g3 &= P1305_MASK26; g4 += c;
        g4 -= (1u << 26);

        mask = (g4 >> 31) - 1u;
        g0 &= mask;
        g1 &= mask;
        g2 &= mask;
        g3 &= mask;
        g4 &= P1305_MASK26 & mask;
        mask = ~mask;

        h0 = (h0 & mask) | g0;
        h1 = (h1 & mask) | g1;
        h2 = (h2 & mask) | g2;
        h3 = (h3 & mask) | g3;
        h4 = (h4 & mask) | g4;
    }

    {
        uint32_t w0 = (h0) | (h1 << 26);
        uint32_t w1 = (h1 >> 6) | (h2 << 20);
        uint32_t w2 = (h2 >> 12) | (h3 << 14);
        uint32_t w3 = (h3 >> 18) | (h4 << 8);
        uint32_t f;
        uint64_t f0;

        f0 = (uint64_t)w0 + s->s[0];
        f = (uint32_t)(f0 >> 32); w0 = (uint32_t)f0;
        f0 = (uint64_t)w1 + s->s[1] + f;
        f = (uint32_t)(f0 >> 32); w1 = (uint32_t)f0;
        f0 = (uint64_t)w2 + s->s[2] + f;
        f = (uint32_t)(f0 >> 32); w2 = (uint32_t)f0;
        f0 = (uint64_t)w3 + s->s[3] + f;
        w3 = (uint32_t)f0;

        aead_store_le32(tag + 0u, w0);
        aead_store_le32(tag + 4u, w1);
        aead_store_le32(tag + 8u, w2);
        aead_store_le32(tag + 12u, w3);
    }
}

/* ------------------------------------------------------------------ */
/* Stream plumbing                                                     */
/* ------------------------------------------------------------------ */

static aead_ccp_state *ccp_of(void *st)
{
    return (aead_ccp_state *)st;
}

static int ccp_is_decrypt(const aead_ccp_state *s)
{
    return (s->hdr.flags & AEAD_STREAM_DIR_DECRYPT) != 0u;
}

/* One ChaCha20 block for the current counter, cached in s->ks. */
static void ccp_fill_ks(aead_ccp_state *s)
{
    if (s->ops != NULL && s->ops->chacha20_xor != NULL) {
        static const uint8_t zeros[64] = { 0u };
        s->ops->chacha20_xor(s->ks, zeros, 64u, s->key, s->nonce, s->counter);
    } else {
        aead_chacha20_block_ietf(s->ks, s->key, s->nonce, s->counter);
    }
}

/*
 * XOR `len` bytes through the latched ChaCha20 kernel.  `len` is arbitrary;
 * every backend accepts any length and may process several blocks per call.
 */
static void ccp_xor(const aead_ccp_state *s, uint8_t *out, const uint8_t *in,
                    size_t len, uint32_t counter)
{
    if (s->ops != NULL && s->ops->chacha20_xor != NULL) {
        s->ops->chacha20_xor(out, in, len, s->key, s->nonce, counter);
    } else {
        aead_chacha20_xor(out, in, len, s->key, s->nonce, counter);
    }
}

/*
 * Derive the Poly1305 key and start the message keystream.  For a 24-byte
 * nonce the first 16 bytes produce the HChaCha20 subkey and the IETF nonce is
 * FOUR ZERO BYTES followed by the remaining 8 bytes (draft-irtf-cfrg-xchacha
 * section 2.3).  The zero prefix comes first; putting it last yields a valid
 * stream that matches no test vector.
 */
static void ccp_start(aead_ccp_state *s, const uint8_t *key,
                      const uint8_t *nonce, size_t nonce_len)
{
    uint8_t block0[64];

    if (nonce_len == 24u) {
        uint8_t subkey[32];

        aead_hchacha20_core(subkey, key, nonce);
        memcpy(s->key, subkey, 32u);
        memset(s->nonce, 0, 4u);
        memcpy(s->nonce + 4, nonce + 16, 8u);
        aead_secure_zero(subkey, sizeof(subkey));
    } else {
        memcpy(s->key, key, 32u);
        memcpy(s->nonce, nonce, 12u);
    }

    /*
     * Block 0 supplies the Poly1305 key.  It goes through the latched kernel
     * with a zero input, so the fast kernels are used here too and the byte
     * count of "scalar ChaCha20 calls" is exactly one per context regardless of
     * the message length.
     */
    {
        static const uint8_t zeros[64] = { 0u };

        ccp_xor(s, block0, zeros, 64u, 0u);
    }
    p1305_init(s, block0);
    aead_secure_zero(block0, sizeof(block0));
    s->counter = 1u;
}

/*
 * Resolve the kernel table this context runs on.  ChaCha20-Poly1305 takes a
 * raw 32-byte key rather than an aead_key, so there is no key context to read
 * a latched backend from: the backend is resolved here, exactly as a fresh
 * key would be.  AEAD_FORCE_BACKEND therefore selects the ChaCha20 kernel in
 * test builds.  A resolution failure falls back to the portable table instead
 * of failing the operation, which keeps the pre-existing contract that this
 * mode is always available.
 */
static aead_status ccp_resolve(aead_ccp_state *s)
{
    aead_backend backend = AEAD_BACKEND_SOFT;
    aead_status st;

    st = aead_backend_resolve(AEAD_BACKEND_AUTO, &backend);
    if (st != AEAD_OK) {
        backend = AEAD_BACKEND_SOFT;
    }
    if (aead_backend_is_poison(backend)) {
        return AEAD_ERR_INTERNAL;
    }
    s->hdr.backend = (uint8_t)backend;
    s->ops = aead_ops_for(backend);
#if defined(AEAD_ARCH_X86_64)
    /* The IFMA Poly1305 kernel is not in any ops table (see the comment at the
     * top of this file); it is probed once here and latched per context. */
    s->ifma = (uint8_t)(aead_poly1305_ifma_ok() != 0 ? 1 : 0);
#else
    s->ifma = 0u;
#endif
    return AEAD_OK;
}

/*
 * Bulk Poly1305: hand the 16-byte-aligned run to the 8-lane AVX-512 IFMA
 * kernel when the latched backend can execute it.  The kernel requires a whole
 * number of 8-block groups and a group count divisible by four; everything
 * else stays on the scalar radix-2^26 path, which is why any fragmentation
 * still produces the same tag.
 */
#if defined(AEAD_ARCH_X86_64)
static size_t ccp_mac_bulk(aead_ccp_state *s, const uint8_t *mac, size_t len)
{
    size_t blocks;
    size_t ngroups;

    if (s->ifma == 0) {
        return 0u;
    }
    /* Only 16-byte-aligned runs can enter the vector kernel. */
    blocks = len / 16u;
    ngroups = blocks / 8u;
    ngroups &= ~(size_t)3u;
    if (ngroups == 0u) {
        return 0u;
    }
    aead_poly1305_absorb_ifma(s->h, s->r, mac, ngroups);
    return ngroups * 128u;
}
#else
static size_t ccp_mac_bulk(aead_ccp_state *s, const uint8_t *mac, size_t len)
{
    (void)s;
    (void)mac;
    (void)len;
    return 0u;
}
#endif

/* Absorb message bytes (plaintext on encrypt, ciphertext on decrypt). */
static void ccp_mac_feed(aead_ccp_state *s, const uint8_t *mac, size_t len)
{
    uint8_t buflen = (uint8_t)(s->msg_len % 16u);

    /*
     * The IFMA kernel absorbs whole 8-block groups, so it can only be entered
     * when the Poly1305 carry is empty and a multiple of four groups is
     * available.  Everything else -- and the remainder after the kernel -- goes
     * through the incremental 2^26 absorb, which keeps the tag independent of
     * how the caller fragments the message.
     */
    if (buflen == 0u && len >= 512u) {
        size_t used = ccp_mac_bulk(s, mac, len);

        mac += used;
        len -= used;
    }
    if (len != 0u) {
        p1305_absorb(s, mac, len, &buflen);
    }
}

static aead_status ccp_init(aead_ccp_state *s, const uint8_t key[32],
                            const uint8_t *nonce, size_t nonce_len,
                            size_t aad_len, int aad_len_known, size_t msg_len,
                            int msg_len_known, int decrypt)
{
    if (s == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(s, 0, sizeof(*s));
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce_len != 12u && nonce_len != 24u) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (aad_len_known && AEAD_LEN_EXCEEDS(aad_len, AEAD_CCP_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (msg_len_known && AEAD_LEN_EXCEEDS(msg_len, AEAD_CCP_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    /* Latch the backend before deriving the Poly1305 key: ccp_fill_ks() uses
     * the resolved ChaCha20 kernel. */
    {
        aead_status rst = ccp_resolve(s);
        if (rst != AEAD_OK) {
            return rst;
        }
    }
    ccp_start(s, key, nonce, nonce_len);
    aead_hdr_init(s, AEAD_CTX_KIND_CCP_STREAM,
                  AEAD_CIPHER_CHACHA20, (aead_backend)s->hdr.backend, 0u, 32u,
                  decrypt ? AEAD_STREAM_DIR_DECRYPT : 0u);
    s->hdr.state = (uint8_t)AEAD_STATE_READY;
    return AEAD_OK;
}

static aead_status ccp_aad(void *vst, const uint8_t *aad, size_t len)
{
    aead_ccp_state *s = ccp_of(vst);
    uint8_t buflen;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCP_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_DATA
        || s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (aad == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (s->aad_len > (uint64_t)AEAD_CCP_MAX_BYTES
        || AEAD_LEN_EXCEEDS(s->aad_len + (uint64_t)len, AEAD_CCP_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    s->hdr.state = (uint8_t)AEAD_STATE_AAD;

    /* `buf` holds the AAD carry only while the AAD phase is open; the byte
     * count is aad_len % 16, so no extra field is needed. */
    buflen = (uint8_t)(s->aad_len % 16u);
    p1305_absorb(s, aad, len, &buflen);
    s->aad_len += (uint64_t)len;
    return AEAD_OK;
}

/* Close the AAD phase: zero-pad the carry (pad16). */
static void ccp_close_aad(aead_ccp_state *s)
{
    uint8_t buflen = (uint8_t)(s->aad_len % 16u);

    if (buflen != 0u) {
        p1305_flush(s, &buflen);
    }
    s->hdr.state = (uint8_t)AEAD_STATE_DATA;
}

static aead_status ccp_update(void *vst, const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_ccp_state *s = ccp_of(vst);
    aead_status st;
    size_t off = 0u;
    int decrypt;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCP_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    st = aead_stream_update_validate(in, len, out, out_cap, out_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (s->msg_len > (uint64_t)AEAD_CCP_MAX_BYTES
        || AEAD_LEN_EXCEEDS(s->msg_len + (uint64_t)len, AEAD_CCP_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (s->hdr.state != (uint8_t)AEAD_STATE_DATA) {
        ccp_close_aad(s);
    }
    decrypt = ccp_is_decrypt(s);

    /*
     * Bulk path: while the current 64-byte keystream block is fully consumed
     * and at least one whole block remains, hand the run to the ChaCha20
     * kernel in one call (the vectorised kernels process 4/8/16 blocks per
     * iteration), then feed Poly1305 from the result.  The tail and any
     * partial block carried over from an earlier update() use the cached
     * keystream block, so the output is independent of how the caller
     * fragments the message.
     *
     * In-place decryption aliases `in` and `out`, so the MAC source (the
     * ciphertext) must be absorbed before the XOR overwrites it; Poly1305
     * only depends on its input bytes, not on when the keystream is applied.
     */
    while (off < len) {
        size_t poff = (size_t)(s->msg_len % 64u);
        int alias = decrypt && out == in;
        size_t n;

        if (poff == 0u) {
            size_t avail = len - off;

            if (avail >= 64u) {
                size_t whole = avail & ~(size_t)63u;

                if (alias) {
                    ccp_mac_feed(s, in + off, whole);
                }
                ccp_xor(s, out + off, in + off, whole, s->counter);
                s->counter += (uint32_t)(whole >> 6);
                if (!alias) {
                    ccp_mac_feed(s, decrypt ? in + off : out + off, whole);
                }
                s->msg_len += (uint64_t)whole;
                off += whole;
                continue;
            }
            ccp_fill_ks(s);
        }
        n = 64u - poff;
        if (n > len - off) {
            n = len - off;
        }
        if (alias) {
            ccp_mac_feed(s, in + off, n);
        }
        {
            size_t j;

            for (j = 0u; j < n; j++) {
                out[off + j] = (uint8_t)(in[off + j] ^ s->ks[poff + j]);
            }
        }
        /* The Poly1305 block boundary is independent of the 64-byte
         * keystream boundary, so the MAC is fed through the 16-byte carry
         * buffer on this path. */
        if (!alias) {
            ccp_mac_feed(s, decrypt ? in + off : out + off, n);
        }
        s->msg_len += (uint64_t)n;
        off += n;
        if (s->msg_len % 64u == 0u) {
            s->counter++;
        }
    }
    *out_len = len;
    return AEAD_OK;
}

/*
 * Final: pad the ciphertext carry, absorb the length block, produce the tag.
 * The length block is little-endian 64-bit, which is the opposite of GCM's
 * big-endian encoding, AND it holds OCTET counts, not bit counts: RFC 8439
 * section 2.8 says "the length of the additional data in octets".  Using bit
 * counts (the GCM convention) produces a tag that matches nothing.
 */
static void ccp_tag(aead_ccp_state *s, uint8_t tag[16])
{
    uint8_t lenblk[16];
    uint8_t buflen = (uint8_t)(s->msg_len % 16u);

    if (buflen != 0u) {
        p1305_flush(s, &buflen);
    }
    aead_store_le64(lenblk, s->aad_len);
    aead_store_le64(lenblk + 8, s->msg_len);
    p1305_block(s, lenblk);
    p1305_final(s, tag);
    aead_secure_zero(lenblk, sizeof(lenblk));
}

static aead_status ccp_final_encrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, uint8_t *tag,
                                     size_t tag_len)
{
    aead_ccp_state *s = ccp_of(vst);

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCP_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (out == NULL && out_cap != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len != 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    if (s->hdr.state != (uint8_t)AEAD_STATE_DATA) {
        ccp_close_aad(s);
    }
    ccp_tag(s, tag);
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

static aead_status ccp_final_decrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, const uint8_t *tag,
                                     size_t tag_len)
{
    aead_ccp_state *s = ccp_of(vst);
    uint8_t full[16];

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCP_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (out == NULL && out_cap != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len != 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    if (s->hdr.state != (uint8_t)AEAD_STATE_DATA) {
        ccp_close_aad(s);
    }
    ccp_tag(s, full);
    if (aead_tag_equal(full, tag, 16u) != 0) {
        aead_secure_zero(full, sizeof(full));
        s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_ERR_AUTH_FAILED;
    }
    aead_secure_zero(full, sizeof(full));
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

static void ccp_clear(void *vst)
{
    if (vst != NULL) {
        aead_secure_zero(vst, AEAD_CCP_STREAM_BYTES);
    }
}

/* ------------------------------------------------------------------ */
/* One-shot                                                            */
/* ------------------------------------------------------------------ */

aead_status aead_chacha20_poly1305_seal(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    uint8_t *tag, size_t tag_len)
{
    aead_ccp_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    st = ccp_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ccp_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        st = ccp_update(&s, in, in_len, out, out_cap, &written);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    st = ccp_final_encrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    return st;
}

aead_status aead_chacha20_poly1305_open(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    const uint8_t *tag, size_t tag_len)
{
    aead_ccp_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    int verify_only = (out == NULL);

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    st = ccp_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ccp_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        if (verify_only) {
            uint8_t scratch[256];
            size_t off = 0u;

            while (off < in_len) {
                size_t n = in_len - off;

                if (n > sizeof(scratch)) {
                    n = sizeof(scratch);
                }
                st = ccp_update(&s, in + off, n, scratch, sizeof(scratch),
                                &written);
                aead_secure_zero(scratch, sizeof(scratch));
                if (st != AEAD_OK) {
                    aead_secure_zero(&s, sizeof(s));
                    return st;
                }
                off += n;
            }
        } else {
            st = ccp_update(&s, in, in_len, out, out_cap, &written);
            if (st != AEAD_OK) {
                aead_secure_zero(&s, sizeof(s));
                return st;
            }
        }
    }
    st = ccp_final_decrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    if (st == AEAD_ERR_AUTH_FAILED) {
        if (!verify_only) {
            aead_secure_zero(out, out_cap);
        }
        return st;
    }
    return st;
}

aead_status aead_chacha20_poly1305_stream_init(
    aead_ccp_stream *st, const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    size_t aad_len, int aad_len_known, size_t msg_len, int msg_len_known)
{
    return ccp_init(ccp_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, 0);
}

aead_status aead_chacha20_poly1305_stream_init_decrypt(
    aead_ccp_stream *st, const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    size_t aad_len, int aad_len_known, size_t msg_len, int msg_len_known)
{
    return ccp_init(ccp_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, 1);
}

aead_status aead_chacha20_poly1305_stream_aad(aead_ccp_stream *st,
                                              const uint8_t *aad, size_t len)
{
    return ccp_aad(st, aad, len);
}

aead_status aead_chacha20_poly1305_stream_update(
    aead_ccp_stream *st, const uint8_t *in, size_t len, uint8_t *out,
    size_t out_cap, size_t *out_len)
{
    return ccp_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_chacha20_poly1305_stream_final_encrypt(
    aead_ccp_stream *st, uint8_t *out, size_t out_cap, size_t *out_len,
    uint8_t *tag, size_t tag_len)
{
    return ccp_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_chacha20_poly1305_stream_final_decrypt(
    aead_ccp_stream *st, uint8_t *out, size_t out_cap, size_t *out_len,
    const uint8_t *tag, size_t tag_len)
{
    return ccp_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_chacha20_poly1305_stream_clear(aead_ccp_stream *st)
{
    ccp_clear(st);
}

/* ------------------------------------------------------------------ */
/* aead_any_stream hooks                                               */
/* ------------------------------------------------------------------ */

aead_status aead_ccp_any_init(void *st, const uint8_t key[32],
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, int decrypt)
{
    return ccp_init(ccp_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, decrypt);
}

aead_status aead_ccp_any_aad(void *st, const uint8_t *aad, size_t len)
{
    return ccp_aad(st, aad, len);
}

aead_status aead_ccp_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return ccp_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_ccp_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len)
{
    return ccp_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_ccp_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len)
{
    return ccp_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_ccp_any_clear(void *st)
{
    ccp_clear(st);
}
