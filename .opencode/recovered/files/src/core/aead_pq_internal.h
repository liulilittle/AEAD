




























/* Resolve the backend (once) and return AEAD_PQ_BACKEND_*. */
unsigned aead_pq_backend(void);

/* Resolve the single-stream Keccak-f[1600] backend (once) and return
 * AEAD_PQ_BACKEND_*.  Separate from aead_pq_backend() on purpose: the
 * single-stream vector kernels measured slower than the portable permutation,
 * so "auto" keeps keccak on soft and only an explicit AEAD_PQ_BACKEND=avx2 /
 * neon pin reaches the vector kernel. */
unsigned aead_pq_keccak_backend(void);

/*
 * Whether the single-stream permutation should use the BMI1 kernel
 * (src/x86/sha3_bmi.c, the same one the SHA-3 digest tier auto-selects).
 *
 * Measured on AMD Zen 4 (2026-10-31, .opencode/tmp/keccak_tiers.c, median of
 * 15 reps x 1024 permutations): portable 674 cycles, BMI1 577 (1.17x faster),
 * AVX-512 single-state 804 (slower, so it stays opt-in).  BMI1's ANDN turns
 * chi's `(~b) & c` into one uop, which is the whole gain.
 *
 * Honours the environment: AEAD_PQ_BACKEND / AEAD_FORCE_BACKEND = soft keeps
 * the portable permutation (needed for the differential tests), and an
 * avx2/neon pin keeps the vector kernel instead.  Auto uses BMI1 when the CPU
 * has it.  Returns 1 only on x86-64 with BMI1 present.
 */
int aead_pq_keccak_bmi(void);

/* Human readable name of the tier that is actually selected: "soft",
 * "avx2" or "neon".  Used by the gate tests to prove the capability bit
 * really flips when AEAD_PQ_BACKEND changes. */
const char *aead_pq_backend_name(void);

/* Number of accelerated kernel entries since process start.  Only counted in
 * builds with AEAD_ENABLE_TEST_HOOKS; 0 otherwise.  It is the direct evidence
 * that a gate-closed build never executes the ISA translation unit. */
uint64_t aead_pq_simd_calls(void);

/* Test hook: forget the resolved backend and the invocation counter so the
 * next call re-reads AEAD_PQ_BACKEND.  A no-op unless the library was built
 * with AEAD_ENABLE_TEST_HOOKS. */
void aead_test_pq_backend_reset(void);

/* Record one accelerated kernel entry.  A no-op in a shipped build. */
void aead_pq_note_simd_call(void);

/* ------------------------------------------------------------------ */
/* Portable kernels (always present)                                   */
/* ------------------------------------------------------------------ */

/* FIPS-203 ByteEncode_d / ByteDecode_d, exposed so a differential test can
 * drive every bit width (the parameter sets use d = 1, 4, 5, 10, 11, 12). */
void aead_test_mlkem_byte_encode(uint8_t *out, const uint16_t f[256],
                                 unsigned d);
void aead_test_mlkem_byte_decode(uint16_t f[256], const uint8_t *in,
                                 unsigned d);
/* FIPS-203 PRF_eta + SamplePolyCBD_eta for `count` contiguous nonces, routed
 * through the batched (x4) sponge when the backend supports it. */
void aead_test_pq_mlkem_noise_many(uint16_t *const *dst,
                                   const uint8_t seed[32],
                                   const uint8_t *nonce, unsigned count,
                                   unsigned eta);
