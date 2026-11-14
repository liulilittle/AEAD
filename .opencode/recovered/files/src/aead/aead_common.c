/*
 * aead_common.c -- glue shared by the AEAD constructions in src/aead:
 * cipher resolution, argument/aliasing validation, constant-time tag
 * comparison, dbl() and incremental CMAC.
 *
 * Nothing here owns a key; every routine is read-only on the caller's key
 * context, which is what lets one key context be shared across threads
 * (invariant I8).
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_modes_internal.h"
#include "../core/aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

void aead_wipe_if(uint8_t *p, size_t len)
{
    if (p != NULL) {
        aead_secure_zero(p, len);
    }
}

int aead_tag_equal(const uint8_t *a, const uint8_t *b, size_t len)
{
    /* aead_ct_memcmp has memcmp polarity (0 == equal) and a length-only
     * running time, so a tag comparison cannot leak where it differed. */
    return aead_ct_memcmp(a, b, len);
}

int aead_partial_overlap(const void *p, size_t len, const void *q, size_t len2)
{
    uintptr_t a;
    uintptr_t b;

    if (p == NULL || q == NULL || len == 0u || len2 == 0u) {
        return 0;
    }
    a = (uintptr_t)p;
    b = (uintptr_t)q;
    if (a == b) {
        return 0;              /* exact equality is legal in-place */
    }
    if (a < b) {
        return (b - a) < len;
    }
    return (a - b) < len2;
}

/*
 * dbl() from SP 800-38B 6.1: a 128-bit big-endian left shift, xor 0x87 into the
 * last byte when the top bit was set.
 *
 * Two 64-bit words instead of sixteen byte steps.  The words go through
 * aead_load_be64()/aead_store_be64(), which are now a memcpy plus a swap




 * yields big-endian order there, so the extra swap corrupted the value.  It
 * passed every x86-64 test and broke OCB/EAX/SIV under qemu-s390x.  The byte
 * order must be decided against the HOST, never assumed, which is what the
 * shared helper now does (SP115).
 *
 * `out` and `in` may be the same buffer: both halves are loaded before the
 * first store.
 */
void aead_dbl_128(uint8_t out[16], const uint8_t in[16])
{
    uint64_t hi;
    uint64_t lo;
    uint64_t nhi;
    uint64_t nlo;
    uint64_t mask;

    hi = aead_load_be64(in);
    lo = aead_load_be64(in + 8);
    nhi = (hi << 1) | (lo >> 63);
    nlo = lo << 1;
    /*
     * Branchless reduction, matching aead_ghash_mulx_soft(): the mask is
     * all-ones or all-zeros from the bit that shifted out, so no branch reveals
     * it.  OCB calls this in the offset chain over per-message values, so a
     * data-dependent branch here would be a timing channel -- and it was also
     * slower (5.80 -> ~2 cycles per call in the SP123 probe).
     */
    mask = 0u - (hi >> 63);
    nlo ^= mask & 0x87u;
    aead_store_be64(out, nhi);
    aead_store_be64(out + 8, nlo);
}

/* ------------------------------------------------------------------ */
/* Validation                                                          */



































    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL && in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL) {
        /* AEAD_FLAG_VERIFY_ONLY (allow_null_out) permits a NULL output even
         * with a non-empty input: nothing is emitted, only the tag is
         * checked. */
        if (!allow_null_out) {
            return AEAD_ERR_NULL_PTR;
        }
    } else if (out_cap < in_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    if (out != NULL) {
        /* Partial overlap is illegal; exact in-place (out == in) is legal. */
        if (aead_partial_overlap(out, in_len, in, in_len)) {
            return AEAD_ERR_OVERLAP;
        }
        if (aead_ranges_overlap(out, in_len, tag, tag_len)) {
            return AEAD_ERR_OVERLAP;
        }
        if (aead_ranges_overlap(out, in_len, aad, aad_len)) {
            return AEAD_ERR_OVERLAP;
        }
    }
    /* AAD may alias the input (both are read-only) but never the tag. */
    if (aead_ranges_overlap(aad, aad_len, tag, tag_len)) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

aead_status aead_stream_update_validate(const uint8_t *in, size_t len,
                                        uint8_t *out, size_t out_cap,
                                        size_t *out_len)
{
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (len == 0u) {
        /* I7: a zero-length update is a pure no-op and does not advance the
         * phase, so `in`/`out` may even be NULL. */
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
