/*
 * Hex helpers, deterministic PRNG and cycle counter for the test harness.
 */
#ifndef AEAD_TESTS_HARNESS_HEXIO_H
#define AEAD_TESTS_HARNESS_HEXIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Hex                                                                 */
/* ------------------------------------------------------------------ */

/* Encode `len` bytes as lowercase hex into `out` (NUL terminated).
 * Returns the number of hex characters written, or 0 when `out_cap` is too
 * small (or `len` is 0). Required capacity is len * 2 + 1. */
size_t aead_hex_encode(const void *data, size_t len, char *out, size_t out_cap);

/* Decode a hex string (whitespace is not accepted, length must be even).
 * Returns 0 on success, -1 on malformed input or insufficient capacity. */
int aead_hex_decode(const char *hex, void *out, size_t out_cap,
                    size_t *out_len);

/* Format `len` bytes as hex, truncated to 64 bytes, into a rotating static
 * buffer. Up to 4 calls may appear in a single printf. Never returns NULL. */
const char *aead_hex_trunc(const void *data, size_t len);

/* Same, with an explicit truncation limit (<= 64 bytes). */
const char *aead_hex_trunc_n(const void *data, size_t len, size_t max_bytes);

/* ------------------------------------------------------------------ */
/* Deterministic PRNG (xoshiro256**, seeded through splitmix64)          */
/* ------------------------------------------------------------------ */

typedef struct aead_prng {
    uint64_t s[4];
} aead_prng;

/* Deterministic for a given seed; seed 0 is remapped so the state is never
 * all-zero. */
void aead_prng_seed(aead_prng *prng, uint64_t seed);
uint64_t aead_prng_next(aead_prng *prng);
void aead_prng_bytes(aead_prng *prng, void *out, size_t len);
/* Uniform-ish value in [0, bound); returns 0 when bound is 0. */
uint64_t aead_prng_below(aead_prng *prng, uint64_t bound);

/* ------------------------------------------------------------------ */
/* Cycle counter                                                       */
/* ------------------------------------------------------------------ */

/* 1 when a monotonic cycle counter is available on this target. */
int aead_cycles_available(void);

/* x86: RDTSC (not serializing; fine for relative measurements).
 * AArch64: CNTVCT_EL0. Other targets: returns 0. */
uint64_t aead_cycles_now(void);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_TESTS_HARNESS_HEXIO_H */
