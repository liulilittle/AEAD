/*
 * aead_md5_x4_internal.h -- private declarations for the 4-lane AVX2 MD5
 * batch compression kernel.
 *
 * NOT installed and NOT part of the ABI.  This is an internal entry point for
 * batch (multi-message) callers.  The single-stream digest path uses the
 * companion tier declared in aead_md5_avx2_internal.h
 * (aead_md5_blocks_stream_avx2); the public aead_md5() / aead_digest_*() path
 * reaches that tier through the digest dispatcher's MD5_AVX2 implementation id.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_MD5_X4_INTERNAL_H
#define AEAD_MD5_X4_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 4-way parallel MD5 compression: four independent messages, one 64-byte block
 * per lane, `nblocks` blocks per lane.
 *
 *   st4 : 16 uint32 in ROW-MAJOR layout, st4[4*r + k] = lane r's state[k]
 *         (k = 0..3).  Updated in place (state += working variables), matching
 *         the portable aead_md5_compress().
 *   data: block b holds 4 consecutive blocks, data + b*256 + r*64 for lane r;
 *         nblocks blocks per lane are consumed in total.
 *
 * Returns immediately when nblocks == 0, leaving st4 untouched.
 */
void aead_md5_compress4_bulk(uint32_t st4[16], const uint8_t *data,
                             size_t nblocks);

/*
 * Execution counters (internal symbols, NOT public API).  They count REAL
 * kernel invocations: incremented inside aead_md5_compress4_bulk() only, never
 * on a soft-path or no-op call, so a gate test can prove the kernel ran (or did
 * not run).  Not thread-safe by design: they exist for single-threaded tests.
 */
uint64_t aead_md5_x4_calls(void);
void aead_md5_x4_reset_calls(void);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_MD5_X4_INTERNAL_H */
