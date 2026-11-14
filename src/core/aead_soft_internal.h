/*
 * aead_soft_internal.h -- private declarations shared by src/core and src/soft.
 *
 * NOT installed and NOT part of the ABI.  Every symbol declared here has
 * internal linkage in the sense that no public header mentions it; it exists so
 * that the portable kernels in src/soft can be called by the core (key setup,
 * self-test) and by the unit tests without duplicating prototypes.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_SOFT_INTERNAL_H
#define AEAD_SOFT_INTERNAL_H

#include "aead_internal.h"

/* SEED and DES live in their own public headers and their own key contexts, so
 * they are not reachable through the aead.h umbrella that aead_internal.h
 * pulls in. */
#include <aead/aead_seed.h>
#include <aead/aead_des.h>
#include <aead/aead_aria.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* AES (FIPS-197)                                                      */
/* ------------------------------------------------------------------ */

/* Expand `key_len` (16/24/32) bytes into `rk` (240 bytes) and report the
 * round count (10/12/14).  `rk` must have room for AEAD_AES_RK_BYTES. */
void aead_aes_expand_key(uint8_t *rk, const uint8_t *key, size_t key_len,
                         unsigned *rounds);

/* Key setup entry point: expand through the accelerated schedule when the
 * latched `backend` provides one, else through the portable path.  Same
 * output as aead_aes_expand_key() for every key length. */
void aead_aes_expand_key_auto(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds, aead_backend backend);

/* Increment a 128-bit big-endian counter in place (full-width, no wrap
 * detection: callers own the exhaustion policy). */
void aead_aes_inc_ctr(uint8_t ctr[16]);

/* ------------------------------------------------------------------ */
/* SM4 (GB/T 32907-2016)                                               */
/* ------------------------------------------------------------------ */

/* Expand a 16-byte key into 32 big-endian round keys (128 bytes). */
void aead_sm4_expand_key(uint8_t *rk, const uint8_t key[16]);

/* ------------------------------------------------------------------ */
/* SEED (RFC 4269 / KISA TTAS.KO-12.0004)                              */
/* ------------------------------------------------------------------ */
/*
 * SEED has its own key context (aead_seed_key, aead_seed.h) rather than an
 * aead_key: the frozen aead_cipher enum has no SEED member and the aead_key
 * layout is documented as an AES schedule plus per-mode constants.  These
 * three kernels are exposed only so the unit test can check the schedule and
 * the two equivalent forms of G directly; the public block entry points live
 * in seed_soft.c.
 */

/* Expand a 16-byte key into 16 rounds x 2 big-endian subkeys, in host order. */
void aead_seed_expand_key_soft(uint32_t rk[AEAD_SEED_ROUND_KEYS],
                               const uint8_t key[AEAD_SEED_KEY_SIZE]);

/* G as defined by RFC 4269 section 2.2 (two S-boxes plus byte masks). */
uint32_t aead_seed_g_soft(uint32_t x);

/* G as defined by RFC 4269 Appendix A.2 (four extended SS-boxes).  Must agree
 * with aead_seed_g_soft() on every input. */
uint32_t aead_seed_g_ssbox_soft(uint32_t x);

/*
 * Raw S-box byte: `which` 0 selects S0, 1 selects S1; `index` must be < 256.
 * Exposed so the unit test can compare all 512 entries against the tables in
 * RFC 4269 Appendix A.1.  A round-trip or consistency test cannot catch a
 * wrong table (both sides use the same one), and the RFC's own test vectors
 * only touch 467 of the 512 entries, so this direct check is the only way to
 * pin the remaining 45.  Out-of-range arguments return 0.
 */
uint8_t aead_seed_sbox_soft(unsigned which, unsigned index);

/* ------------------------------------------------------------------ */
/* DES / Triple-DES (FIPS 46-3, SP 800-67)                             */
/* ------------------------------------------------------------------ */
/*
 * DES has its own key contexts (aead_des.h) for the same reason SEED does.
 * These kernels are exposed so the unit test can pin the key schedule
 * independently of the block function; the public entry points live in
 * des_soft.c.
 */

/* Expand an 8-byte key into the 16 48-bit round subkeys of the ENCRYPTION
 * direction, in host order (bit 47 = the first subkey bit).  Decryption uses
 * the same array in reverse; aead_des_decrypt_* does that internally. */
void aead_des_expand_key_soft(uint64_t rk[AEAD_DES_RK_WORDS],
                              const uint8_t key[AEAD_DES_KEY_SIZE]);

/* The raw DES permutation primitives, so the test can check IP/FP/E/P/S
 * against their definitions instead of only through a ciphertext. */
uint64_t aead_des_ip_soft(uint64_t block);
uint64_t aead_des_fp_soft(uint64_t block);

/* ------------------------------------------------------------------ */
/* Camellia (RFC 3713)                                                 */
/* ------------------------------------------------------------------ */
/*
 * Camellia has its own public key context (aead_camellia_key, in
 * aead_camellia.h) because the frozen aead_cipher enum has no Camellia member
 * and aead_key has no room for the 24-round schedule.  The schedule this
 * expands is the linear execution order described in camellia_soft.c:
 * kw1, kw2, then per group six round keys plus (except after the last group)
 * the FL and FLINV keys, then kw3, kw4.  `rounds` receives 18 or 24.
 */
void aead_camellia_expand_key(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds);

void aead_camellia_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds);
void aead_camellia_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds);

/* ------------------------------------------------------------------ */
/* ChaCha20 (RFC 8439)                                                 */
/* ------------------------------------------------------------------ */

/* One 64-byte keystream block, IETF layout: 32-bit counter, 96-bit nonce. */
void aead_chacha20_block_ietf(uint8_t out[64], const uint8_t key[32],
                              const uint8_t nonce[12], uint32_t counter);

/* One 64-byte keystream block, original DJB layout: 64-bit counter,
 * 64-bit nonce. */
void aead_chacha20_block_djb(uint8_t out[64], const uint8_t key[32],
                             const uint8_t nonce[8], uint64_t counter);

/* HChaCha20: 32-byte subkey from a 32-byte key and a 16-byte nonce. */
void aead_hchacha20_core(uint8_t subkey[32], const uint8_t key[32],
                         const uint8_t nonce16[16]);

/* XOR the IETF-layout keystream into `in`.  `in` and `out` may be equal. */
void aead_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                       const uint8_t key[32], const uint8_t nonce[12],
                       uint32_t counter);

/* ------------------------------------------------------------------ */
/* Poly1305 (RFC 8439)                                                 */
/* ------------------------------------------------------------------ */

/* One-shot authenticator over `msg` (may be NULL when len == 0). */
void aead_poly1305_soft(uint8_t tag[16], const uint8_t key[32],
                        const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* GHASH (SP 800-38D) and POLYVAL (RFC 8452)                           */
/* ------------------------------------------------------------------ */

/* z = z * h in GCM bit order (reflected, reduction constant 0x87). */
void aead_ghash_mul_soft(uint8_t z[16], const uint8_t h[16]);

/* Multiply by x in GCM bit order (the RFC 8452 "mulX_GHASH"). */
void aead_ghash_mulx_soft(uint8_t block[16]);

/* z = z * h in POLYVAL order (non-reflected, reduction 0x87 at the top). */
void aead_polyval_mul_soft(uint8_t z[16], const uint8_t h[16]);

/* Multiply by x in POLYVAL order (RFC 8452 "mulX_POLYVAL"). */
void aead_polyval_mulx_soft(uint8_t block[16]);

/* ------------------------------------------------------------------ */
/* CMAC (SP 800-38B) over AES or SM4                                   */
/* ------------------------------------------------------------------ */

/*
 * The CMAC construction is cipher-independent; only the block cipher differs.
 * Both variants are provided explicitly, and there is no cipher-agnostic name
 * that could be called with the wrong schedule: an earlier revision had one
 * aead_cmac_subkeys() that always called the AES block function, which silently
 * produced garbage for SM4 (32 rounds handed to AES, a 128-byte SM4 schedule
 * read as AES round keys).
 *
 * aead_cmac_subkeys() / aead_cmac_compute() are retained as AES aliases so the
 * existing AES call sites (SIV, the AES tests) keep working unchanged.
 */

/* AES: `rounds` is 10/12/14. */
void aead_cmac_subkeys_aes(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk,
                           unsigned rounds);
void aead_cmac_compute_aes(uint8_t tag[16], const uint8_t *rk, unsigned rounds,
                           const uint8_t k1[16], const uint8_t k2[16],
                           const uint8_t *msg, size_t len);

/* SM4: the schedule is fixed at 32 rounds, so no round count is accepted. */
void aead_cmac_subkeys_sm4(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk);
void aead_cmac_compute_sm4(uint8_t tag[16], const uint8_t *rk,
                           const uint8_t k1[16], const uint8_t k2[16],
                           const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* ARIA (RFC 5794)                                                     */
/* ------------------------------------------------------------------ */

/*
 * ARIA has its own public key context (aead_aria_key, aead_aria.h) because the
 * frozen aead_cipher enum has no ARIA member.  The context carries the
 * encryption schedule ek1..ek17 and the decryption schedule dk1..dk17; the
 * round-key fields are public so the unit test can compare them with RFC 5794
 * Appendix A.1's published e1..e13.
 */
AEAD_STATIC_ASSERT(sizeof(aead_aria_key) == AEAD_ARIA_KEY_BYTES, aria_key_bytes);
AEAD_STATIC_ASSERT(AEAD_ARIA_MAX_ROUND_KEYS == 17u, aria_round_keys);

/* AES aliases (same signatures as the pre-fix functions). */
void aead_cmac_subkeys(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk,
                       unsigned rounds);
void aead_cmac_compute(uint8_t tag[16], const uint8_t *rk, unsigned rounds,
                       const uint8_t k1[16], const uint8_t k2[16],
                       const uint8_t *msg, size_t len);

/* Compute K1/K2 from the schedule already stored in `key` and write them to
 * AEAD_KEY_OFF_CMAC_K1 / AEAD_KEY_OFF_CMAC_K2.  Dispatches on the cipher
 * latched in the key header (AES-128/192/256 or SM4) and, for AES, on the
 * backend latched in the header: the block cipher that produces L = E(K,0)
 * is the latched backend's kernel, so an accelerated context no longer pays
 * the portable block function at key-init time.  The header must be valid. */
void aead_cmac_fill_key(aead_key *key);

/* ------------------------------------------------------------------ */
/* Post-quantum: Keccak / SHA-3 / SHAKE (ML-KEM internal)              */
/* ------------------------------------------------------------------ */
/*
 * Kept in pq_keccak.c under the pq_ prefix so it cannot collide with the
 * separate SHA-3 work; once that lands the two copies should be merged.
 */

typedef struct aead_pq_sponge {
    uint64_t state[25];
    size_t   rate;
    size_t   pos;
    uint8_t  domain;
} aead_pq_sponge;

void aead_pq_keccakf1600(uint64_t state[25]);
void aead_pq_sponge_init(aead_pq_sponge *sp, size_t rate, uint8_t domain);
void aead_pq_sponge_absorb(aead_pq_sponge *sp, const uint8_t *in, size_t len);
void aead_pq_sponge_finalize(aead_pq_sponge *sp);
void aead_pq_sponge_squeeze(aead_pq_sponge *sp, uint8_t *out, size_t len);
void aead_pq_sponge_clear(aead_pq_sponge *sp);

void aead_pq_sha3_256(uint8_t out[32], const uint8_t *in, size_t len);
void aead_pq_sha3_512(uint8_t out[64], const uint8_t *in, size_t len);
void aead_pq_shake128(uint8_t *out, size_t out_len, const uint8_t *in,
                      size_t in_len);
void aead_pq_shake256(uint8_t *out, size_t out_len, const uint8_t *in,
                      size_t in_len);

/*
 * SHA-2 one-shots local to pq_mldsa.c, used by HashML-DSA.  They are declared
 * here only so the ML-DSA unit test can check them against the public digest
 * API; no public header mentions them.
 */
void aead_pq_sha256(uint8_t out[32], const uint8_t *in, size_t len);
void aead_pq_sha384(uint8_t out[48], const uint8_t *in, size_t len);
void aead_pq_sha512(uint8_t out[64], const uint8_t *in, size_t len);

/*
 * Branchless Decompose used by ML-DSA.  Exposed so the test can compare it
 * against a literal transcription of FIPS-204 Algorithm 36 for every residue
 * modulo q (the rounding is the easiest place for a one-in-a-million bug).
 */
int32_t aead_pq_mldsa_decompose(int32_t *a0, int32_t a, int32_t gamma2);

/* ------------------------------------------------------------------ */
/* Post-quantum: CSPRNG hook for the randomised ML-KEM entry points     */
/* ------------------------------------------------------------------ */

typedef aead_status (*aead_pq_rng_fn)(uint8_t *buf, size_t len);

/* Install (or, with NULL, restore) the CSPRNG hook.  The default reads the
 * operating system's entropy source.  Test-only in practice: not part of the
 * installed ABI. */
void aead_pq_set_rng(aead_pq_rng_fn fn);

/* ------------------------------------------------------------------ */
/* Portable kernels, in the shape of aead_backend_ops                  */
/* ------------------------------------------------------------------ */

void aead_aes_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds);
void aead_aes_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds);
void aead_aes_ctr_soft(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_aes_cbc_encrypt_soft(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds);
void aead_aes_cbc_decrypt_soft(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds);

void aead_sm4_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_ctr_soft(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk);

void aead_ghash_soft(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                     size_t len);

/* ------------------------------------------------------------------ */
/* Core / dispatch internals                                            */
/* ------------------------------------------------------------------ */

/* Resolve the backend a new context should latch.  AEAD_BACKEND_AUTO consults
 * the global force and then the best available backend.  A concrete request is
 * honoured only when it is compiled in and runnable, otherwise
 * AEAD_ERR_BACKEND_UNAVAILABLE / AEAD_ERR_NOT_SUPPORTED (no silent fallback). */
aead_status aead_backend_resolve(aead_backend requested, aead_backend *out);

/* Report the chosen backend through the weak test hook.  A no-op outside test
 * builds. */
void aead_backend_announce(aead_backend backend);

/* 1 when this build contains a kernel table for `backend`.  Does not run CPU
 * detection. */
int aead_backend_has_table(aead_backend backend);

/* Status of the last AEAD_FORCE_BACKEND environment application.  AEAD_OK when
 * the variable was absent or accepted; AEAD_ERR_BACKEND_UNAVAILABLE when it
 * named a backend this build/CPU cannot run. */
aead_status aead_cpu_env_status(void);

/* The forced backend, or AEAD_BACKEND_AUTO.  Stored in aead_cpu.c. */
aead_backend aead_cpu_forced_get(void);

/* Portable known-answer self-test used by aead_backend_selftest(). */
aead_status aead_soft_selftest(void);

/* ------------------------------------------------------------------ */
/* RC2 (RFC 2268) and IDEA (Lai-Massey, ISO/IEC 18033-3)              */
/* ------------------------------------------------------------------ */
/*
 * IDEA's GF(2^16+1) field operations.  They are exposed only so the unit
 * test can verify mul(x, inv(x)) == 1 over the whole input domain and pin
 * the zero-word convention (0 means 65536); no public header mentions them.
 * The public block entry points live in idea_soft.c.
 */
uint16_t aead_idea_mul_soft(uint16_t a, uint16_t b);
uint16_t aead_idea_inv_soft(uint16_t a);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_SOFT_INTERNAL_H */
