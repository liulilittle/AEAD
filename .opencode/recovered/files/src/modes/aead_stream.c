













































































































































































    } else {
        ops->aes_decrypt_block(out, in, rk, (unsigned)h->rounds);
    }
}

/* ------------------------------------------------------------------ */
/* CTR helpers                                                         */
/* ------------------------------------------------------------------ */

/* Increment the 128-bit big-endian counter, low 32 bits only when asked.
 * Returns 1 when the incremented field wrapped to zero. */
static int stream_ctr_inc(uint8_t ctr[16], int low32)
{
    if (low32) {
        return aead_inc_be32(ctr + 12);
    }
    if (aead_inc_be64(ctr + 8)) {
        return aead_inc_be64(ctr);
    }
    return 0;
}

/*
 * Exact number of keystream bytes left before the counter domain is used up,
 * saturated to UINT64_MAX when the true value does not fit in 64 bits:
 *
 *   remaining = (pos ? 16 - pos : 0) + (2^N - value(reg)) * 16
 *
 * with N = 128, or 32 for AEAD_FLAG_CTR_LOW32.  A counter that has already
 * wrapped leaves only the unconsumed tail of the block in `ks`.
 */
static uint64_t stream_ctr_remaining_calc(const aead_stream_layout *s)
{
    uint64_t extra = (s->pos != 0u) ? (uint64_t)(16u - s->pos) : 0u;

    if (s->wrapped != 0u) {
        return extra;
    }
    if ((s->flags & AEAD_FLAG_CTR_LOW32) != 0u) {
        uint64_t v = (uint64_t)aead_load_be32(s->reg + 12);
        uint64_t blocks = (uint64_t)0x100000000ull - v;

        return blocks * 16u + extra;
    }

    {
        uint64_t hi = aead_load_be64(s->reg);
        uint64_t lo = aead_load_be64(s->reg + 8);
        uint64_t lo2;
        uint64_t hi2;
        uint64_t rem;

        if (hi == 0u && lo == 0u) {
            /* 2^128 blocks: far beyond anything uint64_t can hold. */
            return ~(uint64_t)0;
        }
        lo2 = (uint64_t)0u - lo;
        hi2 = ~hi + ((lo == 0u) ? 1u : 0u);
        if (hi2 != 0u) {
            return ~(uint64_t)0;
        }
        if (lo2 > ((~(uint64_t)0) >> 4)) {
            return ~(uint64_t)0;
        }
        rem = lo2 << 4;
        if (rem > ((~(uint64_t)0) - extra)) {
            return ~(uint64_t)0;
        }
        return rem + extra;
    }



































}

/* Constant-time PKCS#7 validation over `len` bytes (len >= 16).  Returns 1 when
 * well formed and writes the pad length. */
static int stream_pad_ok(const uint8_t *buf, size_t len, unsigned *pad_len)
{
    uint32_t pad = (uint32_t)buf[len - 1u];
    uint32_t diff = 0u;
    uint32_t ok;
    unsigned i;

    for (i = 1u; i <= 16u; i++) {
        uint32_t in_pad = (i <= pad) ? 0xFFFFFFFFu : 0u;

        diff |= (uint32_t)(buf[len - (size_t)i] ^ (uint8_t)pad) & in_pad;
    }
    ok = aead_ct_is_zero_u32(diff);
    ok &= (pad != 0u) ? 1u : 0u;
    ok &= (pad <= 16u) ? 1u : 0u;
    *pad_len = pad;
    return (int)ok;
}

aead_status aead_pkcs7_unpad(const uint8_t *buf, size_t len, size_t *out_len)
{
    unsigned pad = 0u;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (buf == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (len < 16u) {
        /* Padding is defined on a whole block.  Validate the short buffer as
         * if it were the tail of a zero-filled block, so the check stays
         * branch-free with respect to the padding contents, then require the
         * claimed pad length to fit in what the caller actually supplied. */
        uint8_t block[16];
        int ok;

        memset(block, 0, sizeof(block));
        memcpy(block + (16u - len), buf, len);
        ok = stream_pad_ok(block, 16u, &pad);
        aead_secure_zero(block, sizeof(block));
        if (ok == 0 || (size_t)pad > len) {
            return AEAD_ERR_AUTH_FAILED;
        }
        *out_len = len - (size_t)pad;
        return AEAD_OK;
    }
    if (stream_pad_ok(buf, len, &pad) == 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    *out_len = len - (size_t)pad;
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* One complete block                                                  */
/* ------------------------------------------------------------------ */

/*
 * Transform one 16-byte block.  `obuf` receives 16 bytes and *produced is 16,












































































































































































































































































































































































































































































































































































































































































     *
     * Note this is keyed on the residual, not on the output extent: a padded
     * in-place decrypt of whole blocks legitimately emits one block less than
     * `len` (the last block is held for padding verification) and must still be
     * allowed.
     */
    if (stream_mode_is_block((aead_mode)s->mode)) {
        size_t avail = stream_blocks_available(s, len);
        size_t out_extent = stream_bytes_expected(s, avail);

        if (in == out) {
            /* A pending residual plus at least one completed block means the
             * write starts before `out`; nothing is written when avail == 0, so
             * that case stays allowed. */
            if (s->buflen != 0u && avail != 0u) {
                return AEAD_ERR_OVERLAP;
            }
        } else if (aead_ranges_overlap(in, len, out, out_extent) != 0) {
            return AEAD_ERR_OVERLAP;
        }
    } else if (in != out && aead_ranges_overlap(in, len, out, len) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    if (s->total > (~(uint64_t)0) - (uint64_t)len) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    if (s->mode == (uint8_t)AEAD_MODE_CTR) {
        /* Counter exhaustion is detected before the first byte is written, so
         * `out` stays untouched on this error. */
        if (stream_ctr_remaining_calc(s) < (uint64_t)len) {
            s->failed = 1u;
            return AEAD_ERR_COUNTER_EXHAUSTED;
        }
    }

    if (!stream_mode_is_block((aead_mode)s->mode)) {
        stream_keystream_update(s, h, in, len, out);
        *out_len = len;
    } else {
