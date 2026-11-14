




















































































































































































































































































    int have_prev = 0;

    if (len < AEAD_GCM512_BYTES) {
        return;     /* caller keeps the tail; nothing fused to do */
    }

    aead_gv_powers32_init(&pw, h);
    x = aead_gv_rev128(
        _mm_loadu_si128((const __m128i *)(const void *)acc));

    while (off + AEAD_GCM512_BYTES <= len) {
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13,
                          12)));
        __m512i v[AEAD_GCM512_REGS];

        v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(0)), bs);
        v[1] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(1)), bs);
        v[2] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(2)), bs);
        v[3] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(3)), bs);
        v[4] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(4)), bs);
        v[5] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(5)), bs);
        v[6] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(6)), bs);
        v[7] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(7)), bs);

        if (have_prev) {
            /*
             * Fold the previous group's ciphertext into x while this group's
             * AES rounds run: the two instruction streams are independent, so
             * the CLMULs fill the AES latency instead of following it.
             */
            x = gcm_vaes32_fold(v, rk, rounds, &pw, x,
                                p0, p1, p2, p3, p4, p5, p6, p7);
        } else {
            gcm_vaes32(v, rk, rounds);
        }

        /*
         * Unrolled by hand, for the same reason the counter blocks above are:
         * `for (i = 0; i < 8; i++) v[i] = ...` makes both v[] and prev[] memory
         * arrays, so gcc keeps the whole 8-register block on the stack and the
         * fused kernel degenerates into two serial passes.  Measured overlap of
         * AES with GHASH was 3-4% with the loops, against OpenSSL's 41%.
         */
































                                _mm512_xor_si512(b6, v[6]));
            _mm512_storeu_si512((void *)(out + off + 448u),
                                _mm512_xor_si512(b7, v[7]));
        } else {
            v[0] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off)), v[0]);
            v[1] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 64u)), v[1]);
            v[2] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 128u)), v[2]);
            v[3] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 192u)), v[3]);
            v[4] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 256u)), v[4]);
            v[5] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 320u)), v[5]);
            v[6] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 384u)), v[6]);
            v[7] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 448u)), v[7]);

            p0 = aead_gv_rev512(v[0]);
            p1 = aead_gv_rev512(v[1]);
            p2 = aead_gv_rev512(v[2]);
            p3 = aead_gv_rev512(v[3]);
            p4 = aead_gv_rev512(v[4]);
            p5 = aead_gv_rev512(v[5]);
            p6 = aead_gv_rev512(v[6]);
            p7 = aead_gv_rev512(v[7]);

            _mm512_storeu_si512((void *)(out + off), v[0]);
            _mm512_storeu_si512((void *)(out + off + 64u), v[1]);
            _mm512_storeu_si512((void *)(out + off + 128u), v[2]);
            _mm512_storeu_si512((void *)(out + off + 192u), v[3]);
            _mm512_storeu_si512((void *)(out + off + 256u), v[4]);
            _mm512_storeu_si512((void *)(out + off + 320u), v[5]);
            _mm512_storeu_si512((void *)(out + off + 384u), v[6]);
            _mm512_storeu_si512((void *)(out + off + 448u), v[7]);
        }
        have_prev = 1;

        {
            uint32_t n32 = aead_load_be32(ctr + 12);
            aead_store_be32(ctr + 12,
                            (uint32_t)(n32 + (uint32_t)AEAD_GCM512_BLOCKS));
