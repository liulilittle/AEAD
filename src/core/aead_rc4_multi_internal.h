/*
 * aead_rc4_multi_internal.h -- private declarations for the 4-stream AVX2
 * RC4 kernel.
 *
 * NOT installed and NOT part of the ABI.  Internal entry point only: RC4 is
 * deprecated and this batch path exists for callers that must process four
 * independent RC4 streams at once.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_RC4_MULTI_INTERNAL_H
#define AEAD_RC4_MULTI_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Four independent RC4 streams, one key per lane.  key[r] has klen[r] bytes.
 * `in` and `out` hold four contiguous lanes: lane r occupies bytes
 * [r*len, (r+1)*len).  Lane r's output equals aead_rc4_init_drop(key[r],
 * klen[r], 0) followed by aead_rc4_crypt on that lane's buffer.
 *
 * PRECONDITIONS (unchecked, internal caller contract):
 *   - key[r] != NULL and klen[r] > 0 for every lane; klen[r] == 0 is a
 *     division by zero in the KSA and is therefore forbidden.
 *   - len == 0 is legal and writes nothing, but key/klen are still read.
 *   - in != NULL and out != NULL when len > 0; in may equal out (in-place).
 *   - Lanes must not overlap.
 */
void aead_rc4_multi4_xor(const uint8_t *key[4], const size_t klen[4],
                         const uint8_t *in, size_t len, uint8_t *out);

/* Test-only execution counters: incremented inside the kernel only. */
uint64_t aead_rc4_multi_calls(void);
void aead_rc4_multi_reset_calls(void);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_RC4_MULTI_INTERNAL_H */
