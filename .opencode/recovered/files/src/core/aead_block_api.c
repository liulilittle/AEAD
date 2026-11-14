




























    unsigned                rounds;
    int                     is_sm4;
} block_key;

static aead_status block_key_get(const aead_key *key, int want_sm4,
                                 block_key *bk)
{
    const aead_hdr *h;

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(key, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = AEAD_KEY_HDR(key);
    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        if (!want_sm4) {
            return AEAD_ERR_STATE;
        }
        bk->is_sm4 = 1;
        bk->rounds = (unsigned)AEAD_SM4_ROUNDS;
    } else if (h->cipher == (uint8_t)AEAD_CIPHER_AES_128 ||
               h->cipher == (uint8_t)AEAD_CIPHER_AES_192 ||
               h->cipher == (uint8_t)AEAD_CIPHER_AES_256) {
        if (want_sm4) {
            return AEAD_ERR_STATE;
        }
        bk->is_sm4 = 0;
        bk->rounds = (unsigned)h->rounds;
        if (bk->rounds != 10u && bk->rounds != 12u && bk->rounds != 14u) {
            return AEAD_ERR_CTX_CORRUPT;
        }
    } else {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)h->backend)) {
        /* The poison test backend must fail on the dispatch path, which is
         * exactly where this check lives. */
        aead_backend_note_use((aead_backend)h->backend);
        return AEAD_ERR_INTERNAL;
    }
    bk->ops = aead_ops_for((aead_backend)h->backend);
    bk->rk = AEAD_KEY_RK(key);
    return AEAD_OK;
}

/* Encrypt exactly one block through the latched backend. */
static aead_status block_encrypt(const block_key *bk, uint8_t out[16],
                                 const uint8_t in[16])
{
    /* NULL slot = "no kernel for this cipher here"; use the portable one. */
    if (bk->is_sm4) {
        if (bk->ops->sm4_encrypt_block != NULL) {
            bk->ops->sm4_encrypt_block(out, in, bk->rk);
        } else {
            aead_sm4_encrypt_block_soft(out, in, bk->rk);
            aead_backend_note_use(AEAD_BACKEND_SOFT);
        }
    } else {
        if (bk->ops->aes_encrypt_block != NULL) {
            bk->ops->aes_encrypt_block(out, in, bk->rk, bk->rounds);
        } else {
            aead_aes_encrypt_block_soft(out, in, bk->rk, bk->rounds);
            aead_backend_note_use(AEAD_BACKEND_SOFT);
        }
    }
    return AEAD_OK;
}

static aead_status block_decrypt(const block_key *bk, uint8_t out[16],
                                 const uint8_t in[16])
{
    if (bk->is_sm4) {
        if (bk->ops->sm4_decrypt_block != NULL) {
            bk->ops->sm4_decrypt_block(out, in, bk->rk);
        } else {
            aead_sm4_decrypt_block_soft(out, in, bk->rk);
            aead_backend_note_use(AEAD_BACKEND_SOFT);
        }




















    uint8_t tmp[16];

    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = block_key_get(key, want_sm4, &bk);
    if (st != AEAD_OK) {
        return st;
    }
    if (in != out && aead_ranges_overlap(in, 16u, out, 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    /* Compute into a local so an error leaves `out` untouched. */
    st = decrypt != 0 ? block_decrypt(&bk, tmp, in) : block_encrypt(&bk, tmp, in);
    if (st != AEAD_OK) {
        aead_secure_zero(tmp, sizeof(tmp));
        return st;
    }
    memcpy(out, tmp, 16u);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_aes_encrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 0, 0, in, out);
}

aead_status aead_aes_decrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 0, 1, in, out);
}

aead_status aead_sm4_encrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 1, 0, in, out);
}

aead_status aead_sm4_decrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 1, 1, in, out);
}

/* ------------------------------------------------------------------ */
/* Bulk blocks                                                         */
/* ------------------------------------------------------------------ */

/*
 * One pass over `nblocks` blocks.  `in == out` is supported because each block








































































        /*
         * In-place remainder: each block must be computed before it is
         * overwritten, so it goes through one local.
         */
        for (; i < nblocks; i++) {
            uint8_t tmp[16];
            const uint8_t *src = in + i * 16u;

            st = decrypt != 0 ? block_decrypt(&bk, tmp, src)
                              : block_encrypt(&bk, tmp, src);
            if (st != AEAD_OK) {
                aead_secure_zero(tmp, sizeof(tmp));
                return st;
            }
            memcpy(out + i * 16u, tmp, 16u);
            aead_secure_zero(tmp, sizeof(tmp));
        }
        return AEAD_OK;
    }

    /*
     * Distinct buffers: write straight into `out`.  Blocks already written
     * are left as they are on error: the header only promises "out untouched"
     * for the single-block form.
     */
    for (; i < nblocks; i++) {
        st = decrypt != 0 ? block_decrypt(&bk, out + i * 16u, in + i * 16u)
                          : block_encrypt(&bk, out + i * 16u, in + i * 16u);
        if (st != AEAD_OK) {
            return st;
