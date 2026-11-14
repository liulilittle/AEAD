import io, os

ROOT = '/mnt/f/AEAD'

edits = [
    # --- docs/api/aead_ecc.en.md / .zh.md ---
    ('docs/api/aead_ecc.en.md',
     'aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *out, size_t *out_len);\n'
     'aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *in, size_t in_len, uint8_t *pub);\n',
     'aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *compressed, size_t compressed_cap, size_t *compressed_len);\n'
     'aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *compressed, size_t compressed_len, uint8_t *pub, size_t pub_cap);\n'),
    ('docs/api/aead_ecc.zh.md',
     'aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *out, size_t *out_len);\n'
     'aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *in, size_t in_len, uint8_t *pub);\n',
     'aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *compressed, size_t compressed_cap, size_t *compressed_len);\n'
     'aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *compressed, size_t compressed_len, uint8_t *pub, size_t pub_cap);\n'),

    # --- docs/api/aead_pubkey.en.md / .zh.md : RSA DER/PEM (8) + encrypt_seed ---
    ('docs/api/aead_pubkey.en.md',
     'aead_status aead_rsa_priv_to_der  (const aead_rsa_priv *priv, aead_rsa_format, uint8_t *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv, aead_rsa_format, const uint8_t *der, size_t der_len);\n'
     'aead_status aead_rsa_pub_to_der   (const aead_rsa_pub  *pub,  aead_rsa_format, uint8_t *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_pub_from_der (aead_rsa_pub  *pub,  aead_rsa_format, const uint8_t *der, size_t der_len);\n'
     'aead_status aead_rsa_priv_to_pem  (const aead_rsa_priv *priv, aead_rsa_format, char *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv, aead_rsa_format, const char *pem);\n'
     'aead_status aead_rsa_pub_to_pem   (const aead_rsa_pub  *pub,  aead_rsa_format, char *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_pub_from_pem (aead_rsa_pub  *pub,  aead_rsa_format, const char *pem);\n',
     'aead_status aead_rsa_priv_to_der  (const aead_rsa_priv *priv, aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv, aead_rsa_format format, const uint8_t *der, size_t der_len);\n'
     'aead_status aead_rsa_pub_to_der   (const aead_rsa_pub  *pub,  aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_pub_from_der (aead_rsa_pub  *pub,  aead_rsa_format format, const uint8_t *der, size_t der_len);\n'
     'aead_status aead_rsa_priv_to_pem  (const aead_rsa_priv *priv, aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv, aead_rsa_format format, const char *pem);\n'
     'aead_status aead_rsa_pub_to_pem   (const aead_rsa_pub  *pub,  aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);\n'
     'aead_status aead_rsa_pub_from_pem (aead_rsa_pub  *pub,  aead_rsa_format format, const char *pem);\n'),
    ('docs/api/aead_pubkey.en.md',
     'aead_status aead_rsa_v15_encrypt_seed (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,\n'
     '                                       const uint8_t *seed, uint8_t *out, size_t out_cap, size_t *out_len);\n',
     'aead_status aead_rsa_v15_encrypt_seed (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,\n'
     '                                       const uint8_t *seed, size_t seed_len, uint8_t *out, size_t out_cap, size_t *out_len);\n'),
    ('docs/api/aead_pubkey.en.md',
     'aead_status aead_dsa_k_rfc6979    (const aead_dsa_priv *priv, aead_hash_alg hash,\n'
     '                                   const uint8_t *digest, size_t digest_len,\n'
     '                                   uint8_t *k, size_t *k_len);\n',
     'aead_status aead_dsa_k_rfc6979    (const aead_dsa_priv *priv, aead_hash_alg hash,\n'
     '                                   const uint8_t *digest, size_t digest_len,\n'
     '                                   uint8_t *k, size_t k_cap, size_t *k_len);\n'),
]

for rel, old, new in edits:
    p = os.path.join(ROOT, rel)
    t = io.open(p, encoding='utf-8', newline='').read()
    assert old in t, 'ANCHOR NOT FOUND in %s' % rel
    t = t.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(t)
    print('edited %s' % rel)

