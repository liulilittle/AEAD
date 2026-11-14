














































































































































































































































































































































































































































































































































































#define AEAD_X86_TABLE(enc, dec, ctr, cbce, cbcd, sm4e, sm4d, sm4c, gh, cc, \
                       fused, xts, aria, camellia, des, des3, seed, abenc, \
                       abdec, sbenc, sbdec)                                \
    { enc, dec, ctr, cbce, cbcd, sm4e, sm4d, sm4c, gh,                      \
      cc, aead_poly1305_soft, fused, xts, aria, camellia, des, des3, seed,   \
      abenc, abdec, sbenc, sbdec }

const aead_backend_ops aead_aesni_ops = AEAD_X86_TABLE(
    aesni_c_enc, aesni_c_dec, aesni_c_ctr, aesni_c_cbc_enc, aesni_c_cbc_dec,
    aesni_c_sm4_enc, aesni_c_sm4_dec, aesni_c_sm4_ctr, aesni_c_ghash,
    aesni_c_chacha, NULL, NULL, aesni_c_aria,
    aesni_c_camellia,
    aesni_c_des, aesni_c_des3, aesni_c_seed,
    aesni_c_benc, aesni_c_bdec, NULL, NULL);

const aead_backend_ops aead_avx2_ops = AEAD_X86_TABLE(
    avx2_c_enc, avx2_c_dec, avx2_c_ctr, avx2_c_cbc_enc, avx2_c_cbc_dec,
    avx2_c_sm4_enc, avx2_c_sm4_dec, avx2_c_sm4_ctr, avx2_c_ghash,
    avx2_c_chacha, NULL, NULL, avx2_c_aria, avx2_c_camellia,
    avx2_c_des, avx2_c_des3, avx2_c_seed,
    avx2_c_benc, avx2_c_bdec, NULL, NULL);

const aead_backend_ops aead_vaes_ops = AEAD_X86_TABLE(
    vaes_c_enc, vaes_c_dec, vaes_c_ctr, vaes_c_cbc_enc, vaes_c_cbc_dec,
    vaes_c_sm4_enc, vaes_c_sm4_dec, vaes_c_sm4_ctr, vaes_c_ghash,
    vaes_c_chacha, NULL, aead_xts_vaes512, vaes_c_aria,
    vaes_c_camellia,
    vaes_c_des, vaes_c_des3, vaes_c_seed,
    vaes_c_benc, vaes_c_bdec, NULL, NULL);

const aead_backend_ops aead_avx512_ops = AEAD_X86_TABLE(
    avx512_c_enc, avx512_c_dec, avx512_c_ctr, avx512_c_cbc_enc,
    avx512_c_cbc_dec, avx512_c_sm4_enc, avx512_c_sm4_dec, avx512_c_sm4_ctr,
    avx512_c_ghash, avx512_c_chacha, aead_gcm_vaes512, aead_xts_vaes512,
    avx512_c_aria, avx512_c_camellia,
    avx512_c_des, avx512_c_des3, avx512_c_seed,
    avx512_c_benc, avx512_c_bdec, NULL, NULL);

const aead_backend_ops aead_gfni_ops = AEAD_X86_TABLE(
    gfni_c_enc, gfni_c_dec, gfni_c_ctr, gfni_c_cbc_enc, gfni_c_cbc_dec,
    gfni_c_sm4_enc, gfni_c_sm4_dec, gfni_c_sm4_ctr, gfni_c_ghash,
    gfni_c_chacha, aead_gcm_vaes512, aead_xts_vaes512,
    gfni_c_aria, gfni_c_camellia,
    gfni_c_des, gfni_c_des3, gfni_c_seed,
    gfni_c_benc, gfni_c_bdec, gfni_c_sm4_benc, gfni_c_sm4_bdec);

#else /* shipped build: straight to the kernels, no shim, no counter */

const aead_backend_ops aead_aesni_ops = {
    aead_aesni_encrypt_block, aead_aesni_decrypt_block, aead_aesni_ctr,
    aead_aesni_cbc_encrypt, aead_aesni_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor, aead_poly1305_soft, NULL, NULL,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks,
    aead_aesni_encrypt_blocks, aead_aesni_decrypt_blocks, NULL, NULL
};

const aead_backend_ops aead_avx2_ops = {
    aead_aesni_encrypt_block, aead_aesni_decrypt_block, aead_avx2_ctr,
    aead_avx2_cbc_encrypt, aead_avx2_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor_avx2, aead_poly1305_soft, NULL, NULL,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    des_ladder, des_ede3_ladder,
    aead_seed_aesni_blocks,
    aead_aesni_encrypt_blocks, aead_aesni_decrypt_blocks, NULL, NULL
};

const aead_backend_ops aead_vaes_ops = {
    aead_vaes_encrypt_block, aead_vaes_decrypt_block, aead_vaes_ctr,
    aead_vaes_cbc_encrypt, aead_vaes_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor_avx2, aead_poly1305_soft, NULL, aead_xts_vaes512,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    des_ladder, des_ede3_ladder,
