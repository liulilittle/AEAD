












































































































    init[13] = (uint32_t)(counter >> 32);
    init[14] = aead_load_le32(nonce + 0u);
    init[15] = aead_load_le32(nonce + 4u);

    for (i = 0u; i < 16u; i++) {
        work[i] = init[i];
    }
    aead_chacha_permute(work);
    aead_chacha_serialize(out, work, init);

    aead_secure_zero(init, sizeof(init));
    aead_secure_zero(work, sizeof(work));
}

void aead_hchacha20_core(uint8_t subkey[32], const uint8_t key[32],
                         const uint8_t nonce16[16])
{
    uint32_t st[16];
    unsigned i;

    st[0] = 0x61707865u;
    st[1] = 0x3320646eu;
    st[2] = 0x79622d32u;
    st[3] = 0x6b206574u;
    aead_chacha_load_key(st, key);
    for (i = 0u; i < 4u; i++) {
        st[12u + i] = aead_load_le32(nonce16 + 4u * i);
    }

    /* HChaCha20 runs the permutation but never adds the input back. */
    aead_chacha_permute(st);

    /* The subkey is words 0..3 and 12..15. */
    for (i = 0u; i < 4u; i++) {
        aead_store_le32(subkey + 4u * i, st[i]);
        aead_store_le32(subkey + 16u + 4u * i, st[12u + i]);
    }
    aead_secure_zero(st, sizeof(st));
}

void aead_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                       const uint8_t key[32], const uint8_t nonce[12],
                       uint32_t counter)
{
    uint8_t block[64];
    size_t off = 0u;

    while (off < len) {
        size_t n = len - off;
        size_t i;

        if (n > 64u) {
            n = 64u;
        }
        aead_chacha20_block_ietf(block, key, nonce, counter);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ block[i]);
        }
        counter++;
        off += n;
