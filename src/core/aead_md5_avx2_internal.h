/*
 * aead_md5_avx2_internal.h -- private declarations for the single-stream
 * AVX2 MD5 tier.
 *
 * NOT installed and NOT part of the ABI.  The tier exists because the digest
 * dispatcher latches ONE implementation id per context and the AVX2 build
 * publishes this kernel for MD5; the rounds stay scalar (MD5 is a serial
 * add/rotate/add chain), but the chaining value stays in registers across the
 * whole run and the message words are folded into the step as memory operands,
 * which removes the portable kernel's per-block state round trip and per-block
 * stack wipe.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_MD5_AVX2_INTERNAL_H
#define AEAD_MD5_AVX2_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Compress `nblocks` consecutive 64-byte blocks into `state[4]` (in place,
 * state += working variables), matching aead_md5_compress().
 * nblocks == 0 leaves state untouched.
 */
void aead_md5_blocks_stream_avx2(uint32_t state[4], const uint8_t *data,
                                 size_t nblocks);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_MD5_AVX2_INTERNAL_H */
