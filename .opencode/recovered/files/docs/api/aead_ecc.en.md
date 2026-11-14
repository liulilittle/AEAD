
































































































































not as `r || s`. These two produce and consume that encoding directly.
`der_cap` must be at least `8 + 2 * (sig_bytes / 2 + 3)`; 72 bytes covers P-256
and 106 bytes covers P-384.

---

## Point encoding

```c
aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *out, size_t *out_len);
aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *in, size_t in_len, uint8_t *pub);
aead_status aead_ecc_pub_check       (aead_ecc_curve c, const uint8_t *pub);
```

| Function | Behaviour |
| --- | --- |
| `point_compress` | uncompressed → SEC1 compressed (33/49 bytes) |
| `point_decompress` | compressed → uncompressed, validating the curve equation |
| `pub_check` | validates that a public key is on the curve and not the identity |

