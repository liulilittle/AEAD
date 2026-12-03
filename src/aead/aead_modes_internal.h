/*
 * aead_modes_internal.h -- private definitions shared by the AEAD
 * constructions in src/aead.
 *
 * NOT installed and NOT part of the ABI.  It encodes the layout behind the
 * public opaque stream contexts and the small amount of glue every
 * construction needs: cipher references, overlap/validation policy, the
 * dir/phase word and incremental CMAC for EAX.
 *
 * Every field is either a fixed-width scalar or a byte array, every 64-bit
 * field is naturally aligned, and every structure is exactly the published
 * AEAD_*_STREAM_BYTES.  Nothing here is reachable from a public header.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_MODES_INTERNAL_H
#define AEAD_MODES_INTERNAL_H

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Tail padding of aead_ccp_state, in bytes.  The published context size
 * (AEAD_CCP_STREAM_BYTES) is fixed, and everything before `pad` occupies 224
 * bytes plus one function pointer.  A 64-bit ABI leaves 24 bytes of slack; a
 * 32-bit one leaves 28, because the pointer is 4 bytes.  Writing the literal 24
 * compiled on 64-bit and produced a negative array length on i686.
 */
#define AEAD_CCP_TAIL_BYTES (224u + (unsigned)(sizeof(void *)))

/*
 * Padding that absorbs the rest of the published context.  It is a constant
 * expression, so a static assertion on it still runs at compile time on both
 * 32- and 64-bit ABIs; the assertion below then proves the arithmetic.
 */
#define AEAD_CCP_PAD \
    (AEAD_CCP_STREAM_BYTES - AEAD_CCP_TAIL_BYTES)


/* ------------------------------------------------------------------ */
/* Direction / phase packing                                           */
/* ------------------------------------------------------------------ */

/*
 * One 32-bit word: direction in the low 16 bits, phase in the high 16.
 * Phase values start at 0 so a zero-filled context reads as "ready".
 * Contexts with spare room use this word; the size-tight ones (GCM, CCM,
 * CCP) keep the same information in two bytes because they have no room.
 */
#define AEAD_PHASE_READY   0u
#define AEAD_PHASE_AAD     1u
#define AEAD_PHASE_DATA    2u
#define AEAD_PHASE_FINAL   3u

#define AEAD_DP_MAKE(dir, phase) \
    ((((uint32_t)(phase)) << 16) | ((uint32_t)(dir) & 0xffffu))
#define AEAD_DP_DIR(dp)   ((uint32_t)(dp) & 0xffffu)
#define AEAD_DP_PHASE(dp) ((uint32_t)(dp) >> 16)

/* Stream init flag bits stored in the per-mode context (not public). */
#define AEAD_STREAM_F_MSG_KNOWN 0x01u
#define AEAD_STREAM_F_AAD_KNOWN 0x02u

/* ------------------------------------------------------------------ */
/* SIV key layout (832 bytes, from the public header's table)          */
/* ------------------------------------------------------------------ */

#define AEAD_SIV_OFF_HDR     0u
#define AEAD_SIV_OFF_SCHED1  16u
#define AEAD_SIV_OFF_SCHED2  400u
#define AEAD_SIV_OFF_PAD     784u
#define AEAD_SIV_PAD_BYTES   48u

AEAD_STATIC_ASSERT(AEAD_SIV_OFF_SCHED1 + AEAD_KEY_BYTES == AEAD_SIV_OFF_SCHED2,
                   siv_sched_gap);
AEAD_STATIC_ASSERT(AEAD_SIV_OFF_SCHED2 + AEAD_KEY_BYTES + AEAD_SIV_PAD_BYTES
                   == AEAD_SIV_KEY_BYTES, siv_total);

/* ------------------------------------------------------------------ */
/* GCM stream state (512 bytes)                                        */
/* ------------------------------------------------------------------ */

/*
 * The embedded key is a byte copy of an aead_key, NOT an aead_key member: a
 * 64-byte-aligned member would push the header past offset 16 and overflow the
 * published size.  Every access goes through AEAD_KEY_OFF_* on the byte blob.
 *
 * Two scratch buffers are needed to keep the output independent of how the
 * caller fragments the message:
 *   ks   the current keystream block and how much of it is consumed, which is
 *        exactly msg_len % 16, so no extra counter field is required;
 *   buf  the GHASH carry: partial AAD before the first update, then partial
 *        ciphertext.  It is unused for keystream because ks covers that.
 * The next counter block is J0 + 1 + msg_len / 16, so `ctr` is not stored.
 */
typedef struct aead_gcm_state {
    aead_hdr hdr;                 /*   0 ..  15 */
    uint8_t  key[AEAD_KEY_BYTES]; /*  16 .. 399 */
    uint8_t  H[16];               /* 400 */
    uint8_t  J0[16];              /* 416 */
    uint8_t  Y[16];               /* 432  GHASH accumulator */
    uint8_t  ks[16];              /* 448  current keystream block */
    uint8_t  buf[16];             /* 464  partial AAD, then partial ciphertext */
    uint64_t aad_len;             /* 480 */
    uint64_t msg_len;             /* 488 */
    uint8_t  tag_len;             /* 496 */
    uint8_t  dir;                 /* 497 */
    uint8_t  flags;               /* 498 */
    uint8_t  pad[13];             /* 499 */
} aead_gcm_state;

AEAD_STATIC_ASSERT(sizeof(aead_gcm_state) == AEAD_GCM_STREAM_BYTES, gcm_state_size);

/* ------------------------------------------------------------------ */
/* CCM stream state (512 bytes)                                        */
/* ------------------------------------------------------------------ */

typedef struct aead_ccm_state {
    aead_hdr hdr;                 /*   0 */
    uint8_t  key[AEAD_KEY_BYTES]; /*  16 */
    uint8_t  A0[16];              /* 400  counter block with i == 0 */
    uint8_t  mac[16];             /* 416  running CBC-MAC chain */
    uint8_t  buf[16];             /* 432  partial AAD, then partial plaintext */
    uint8_t  ks[16];              /* 448  keystream block for the current one */
    uint64_t aad_len;             /* 464 */
    uint64_t aad_processed;       /* 472 */
    uint64_t msg_len;             /* 480 */
    uint64_t processed;           /* 488 */
    uint64_t counter;             /* 496  index of the next A_i */
    uint8_t  tag_len;             /* 504 */
    uint8_t  L;                   /* 505 */
    uint8_t  dir;                 /* 506 */
    uint8_t  buflen;              /* 507 */
    uint8_t  flags;               /* 508 */
    uint8_t  pad[3];              /* 509 */
} aead_ccm_state;

AEAD_STATIC_ASSERT(sizeof(aead_ccm_state) == AEAD_CCM_STREAM_BYTES, ccm_state_size);

/* ------------------------------------------------------------------ */
/* EAX stream state (576 bytes)                                        */
/* ------------------------------------------------------------------ */

/*
 * Each CMAC chain needs its OWN 16-byte carry buffer: CMAC holds the last
 * block back (it may become the K1/K2 block), and the header and message
 * chains are open at the same time, so sharing one buffer silently feeds the
 * message chain a block of header carry.  The CTR keystream needs a third
 * buffer because it is live across update() calls.
 */
typedef struct aead_eax_state {
    aead_hdr hdr;                 /*   0 */
    uint8_t  key[AEAD_KEY_BYTES]; /*  16 */
    uint8_t  nonce_mac[16];       /* 400  OMAC^0(nonce) */
    uint8_t  hdr_chain[16];       /* 416  running CMAC over AAD */
    uint8_t  hdr_buf[16];         /* 432  header carry */
    uint8_t  hdr_mac[16];         /* 448  OMAC^1(aad) */
    uint8_t  msg_chain[16];       /* 464  running CMAC over the message */
    uint8_t  msg_buf[16];         /* 480  message carry */
    uint8_t  msg_mac[16];         /* 496  OMAC^2(msg) */
    uint8_t  ctr[16];             /* 512  CTR block (full 128-bit increment) */
    uint8_t  ks[16];              /* 528  current CTR keystream block */
    uint64_t aad_len;             /* 544 */
    uint64_t msg_len;             /* 552 */
    uint32_t dir_phase;           /* 560 */
    uint8_t  hdr_buflen;          /* 564 */
    uint8_t  msg_buflen;          /* 565 */
    uint8_t  tag_len;             /* 566 */
    uint8_t  flags;               /* 567 */
    uint8_t  pad[8];              /* 568 */
} aead_eax_state;

AEAD_STATIC_ASSERT(sizeof(aead_eax_state) == AEAD_EAX_STREAM_BYTES, eax_state_size);

/* ------------------------------------------------------------------ */
/* OCB stream state (576 bytes)                                        */
/* ------------------------------------------------------------------ */

/*
 * Naming follows RFC 7253: L_* = E(K, 0), L_$ = dbl(L_*), L_0 = dbl(L_$),
 * L_i = dbl(L_{i-1}).  The key context's own OCB slots are NOT used because
 * their documented names are shifted by one doubling relative to the RFC;
 * computing from H = E(K, 0) keeps this file independent of that.
 */
typedef struct aead_ocb_state {
    aead_hdr hdr;                 /*   0 */
    uint8_t  key[AEAD_KEY_BYTES]; /*  16 */
    uint8_t  L_star[16];          /* 400  L_* = E(K, 0) */
    uint8_t  L_dollar[16];        /* 416  L_$ = dbl(L_*) */
    uint8_t  L_zero[16];          /* 432  L_0 = dbl(L_$) */
    uint8_t  offset[16];          /* 448  message Offset_m or Offset_* */
    uint8_t  checksum[16];        /* 464  message Checksum */
    uint8_t  buf[16];             /* 480  partial AAD, then partial message */
    uint8_t  aad_offset[16];      /* 496  HASH Offset accumulator */
    uint8_t  aad_sum[16];         /* 512  HASH Sum accumulator */
    uint64_t blocks;              /* 528  AAD blocks, then message blocks */
    uint32_t dir_phase;           /* 536 */
    uint8_t  tag_len;             /* 540 */
    uint8_t  flags;               /* 541 */
    uint8_t  buflen;              /* 542  message input carry (0..15) */
    uint8_t  pendlen;             /* 543  computed output not yet emitted */
    uint8_t  pend[32];            /* 544  deferred output (<= 15 after a call) */
} aead_ocb_state;

AEAD_STATIC_ASSERT(sizeof(aead_ocb_state) == AEAD_OCB_STREAM_BYTES, ocb_state_size);

/* ------------------------------------------------------------------ */
/* ChaCha20-Poly1305 stream state (256 bytes)                          */
/* ------------------------------------------------------------------ */

/*
 * Poly1305 runs in the portable radix-2^26 form with the limbs resident, so
 * `update` never has to re-clamp the key.  `ks` is one 64-byte ChaCha20 block
 * because a 64-byte block boundary is independent of the 16-byte Poly1305
 * boundary; the consumed offset is msg_len % 64.
 */
typedef struct aead_ccp_state {
    aead_hdr hdr;                 /*   0 */
    uint8_t  key[32];             /*  16 */
    uint8_t  nonce[12];           /*  48 */
    uint8_t  pad0[4];             /*  60 */
    uint32_t r[5];                /*  64 */
    uint32_t h[5];                /*  84 */
    uint32_t s[4];                /* 104 */
    uint32_t counter;             /* 120  next ChaCha20 block counter */
    uint8_t  ifma;                /* 124  1 when the IFMA Poly1305 kernel is usable */
    uint8_t  pad1[3];             /* 125 */
    uint64_t aad_len;             /* 128 */
    uint64_t msg_len;             /* 136 */
    uint8_t  ks[64];              /* 144  current ChaCha20 keystream block */
    uint8_t  buf[16];             /* 208  partial AAD, then partial message */
    /* Latched kernel table.  It occupies the tail padding, so the published
     * context size is unchanged; the pointer is only ever read, never stored
     * through, and points at one of the static tables. */
    const aead_backend_ops *ops;  /* 224 */
    /* The pad must cover the difference between AEAD_CCP_STREAM_BYTES and the
     * real tail, and that difference depends on sizeof(void *): 24 on a 64-bit
     * ABI and 28 on a 32-bit one.  Fixing the count at 24 made the static
     * assertion below fail to compile on i686 ("size of array is negative"),
     * which is the only way the 32-bit ABI ever surfaced this. */
    uint8_t  pad[AEAD_CCP_PAD];   /* 232 */
} aead_ccp_state;

AEAD_STATIC_ASSERT(sizeof(aead_ccp_state) == AEAD_CCP_STREAM_BYTES, ccp_state_size);

/* Direction bit for the size-tight contexts, stored in hdr.flags. */
#define AEAD_STREAM_DIR_DECRYPT 0x01u

/* ------------------------------------------------------------------ */
/* Cipher reference                                                    */
/* ------------------------------------------------------------------ */

/*
 * A resolved block cipher for one operation.  `rk` points at the round-key
 * area of the caller's aead_key; nothing is copied, because every one-shot
 * operation is read-only on the key (invariant I8).
 */
typedef struct aead_cipher_ref {
    const uint8_t *rk;
    const uint8_t *h;
    unsigned rounds;
    aead_cipher cipher;
    const aead_backend_ops *ops;
} aead_cipher_ref;

/*
 * Resolve a key for a construction that accepts AES or SM4.
 *   allow_sm4  the construction has an SM4 variant (GCM, CCM)
 *   allow_aes  the construction has an AES variant
 * Returns AEAD_ERR_CTX_CORRUPT for an invalid key header, AEAD_ERR_STATE when
 * the latched cipher is not allowed, AEAD_ERR_NOT_SUPPORTED when the latched
 * backend has no kernel for that cipher.
 */
aead_status aead_cipher_ref_init(aead_cipher_ref *ref, const aead_key *key,
                                 int allow_sm4, int allow_aes);

/* Same, from raw pieces, for stream contexts that hold a copied schedule. */
aead_status aead_cipher_ref_init_raw(aead_cipher_ref *ref, const uint8_t *rk,
                                     unsigned rounds, aead_cipher cipher,
                                     aead_backend backend);

/* One block, through the latched backend. */
void aead_cipher_encrypt_block(const aead_cipher_ref *ref, uint8_t out[16],
                               const uint8_t in[16]);
/* One block, decryption direction.  Fails only if the backend lacks it. */
aead_status aead_cipher_decrypt_block(const aead_cipher_ref *ref,
                                      uint8_t out[16], const uint8_t in[16]);

/* ------------------------------------------------------------------ */
/* Shared validation                                                   */
/* ------------------------------------------------------------------ */

/*
 * Validate the pointers and the aliasing rules shared by every one-shot
 * construction.  `allow_null_out` is set for AEAD_FLAG_VERIFY_ONLY and for
 * zero-length input.
 *
 * Every argument and limit check happens before the first write, so any
 * error other than AEAD_ERR_AUTH_FAILED leaves `out` untouched.
 */
aead_status aead_oneshot_validate(const void *key, const uint8_t *nonce,
                                  size_t nonce_len, const uint8_t *aad,
                                  size_t aad_len, const uint8_t *in,
                                  size_t in_len, uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len,
                                  int allow_null_out);

/* Streaming update() pointer policy. */
aead_status aead_stream_update_validate(const uint8_t *in, size_t len,
                                        uint8_t *out, size_t out_cap,
                                        size_t *out_len);

/* 1 when [p, p+len) partially overlaps [q, q+len2), excluding exact equality. */
int aead_partial_overlap(const void *p, size_t len, const void *q, size_t len2);

/* Constant-time equality of two tag buffers; 0 means equal. */
int aead_tag_equal(const uint8_t *a, const uint8_t *b, size_t len);

/* Wipe `len` bytes at `p` when `p` is non-NULL. */
void aead_wipe_if(uint8_t *p, size_t len);

/* ------------------------------------------------------------------ */
/* Generic byte helpers used by several constructions                  */
/* ------------------------------------------------------------------ */

/* dbl() in the CMAC/SIV/OCB convention: left shift, xor 0x87 when the top bit
 * was set. */
void aead_dbl_128(uint8_t out[16], const uint8_t in[16]);

/* XOR a 16-byte block: dst ^= src. */
AEAD_INLINE void aead_xor16(uint8_t dst[16], const uint8_t src[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        dst[i] = (uint8_t)(dst[i] ^ src[i]);
    }
}

/* Big-endian partial counter helpers (len <= 8). */
AEAD_INLINE uint64_t aead_load_be_partial(const uint8_t *p, size_t len)
{
    uint64_t v = 0u;
    size_t i;

    for (i = 0u; i < len; i++) {
        v = (v << 8) | (uint64_t)p[i];
    }
    return v;
}

AEAD_INLINE void aead_store_be_partial(uint8_t *p, size_t len, uint64_t v)
{
    size_t i;

    for (i = 0u; i < len; i++) {
        p[len - 1u - i] = (uint8_t)(v & 0xffu);
        v >>= 8;
    }
}

/* ------------------------------------------------------------------ */
/* Incremental CMAC (used by EAX)                                      */
/* ------------------------------------------------------------------ */

void aead_cmac_chain_init(uint8_t chain[16], uint8_t buf[16], uint8_t *buflen);
void aead_cmac_chain_update(const aead_cipher_ref *ref, uint8_t chain[16],
                            uint8_t buf[16], uint8_t *buflen,
                            const uint8_t *data, size_t len);
void aead_cmac_chain_final(const aead_cipher_ref *ref, uint8_t chain[16],
                           uint8_t buf[16], uint8_t buflen, uint8_t out[16]);

/* ------------------------------------------------------------------ */
/* Construction entry points the generic dispatcher needs               */
/* ------------------------------------------------------------------ */

/* SIV with an optional trailing component (the nonce).  When nonce_len == 0
 * the component is omitted entirely, which is what makes deterministic SIV
 * (RFC 5297 A.1) reachable through aead_seal(). */
aead_status aead_siv_seal_extra(const aead_siv_key *key, const aead_buf *ad,
                                size_t ad_count, const uint8_t *nonce,
                                size_t nonce_len, const uint8_t *in,
                                size_t in_len, uint8_t *out, size_t out_cap,
                                uint8_t *tag, size_t tag_len);
aead_status aead_siv_open_extra(const aead_siv_key *key, const aead_buf *ad,
                                size_t ad_count, const uint8_t *nonce,
                                size_t nonce_len, const uint8_t *in,
                                size_t in_len, uint8_t *out, size_t out_cap,
                                const uint8_t *tag, size_t tag_len);

/* Validate an aead_siv_key and report its cipher, rounds and half-key size. */
aead_status aead_siv_key_check(const aead_siv_key *key, aead_cipher *cipher,
                               unsigned *rounds, size_t *key_len);

/* ------------------------------------------------------------------ */
/* Tag / nonce policy (implemented in aead_policy.c)                   */
/* ------------------------------------------------------------------ */

int aead_tag_len_valid_impl(aead_mode mode, size_t tag_len);
int aead_nonce_len_valid_impl(aead_mode mode, size_t nonce_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_MODES_INTERNAL_H */
