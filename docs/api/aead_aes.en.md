# `aead_aes.h` — AES-128/192/256 block primitives

English | [简体中文](aead_aes.zh.md)

---

## Functions and constants

The key schedule lives in `aead_key` (`aead_common.h`), so one
`aead_key_init()` serves every AES mode and every AES-based AEAD. The functions
in this header are **pure block operations**; modes are in `aead_modes.h` and
AEAD constructions in `aead_aead.h`.

**Key requirement**: `key` must have been initialised with `AEAD_CIPHER_AES_128`,
`_192` or `_256`. Any other cipher yields `AEAD_ERR_STATE`.

| Macro | Value |
| --- | --- |
| `AEAD_AES_BLOCK_SIZE` | 16 |
| `AEAD_AES_MAX_ROUNDS` | 14 |
| `AEAD_AES_MAX_ROUND_KEYS` | 15 |

---

## `aead_aes_encrypt_block` / `aead_aes_decrypt_block`

```c
aead_status aead_aes_encrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_aes_decrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — initialised AES key context; `in` — 16-byte input; `out` — 16-byte output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP` (partial overlap), `AEAD_ERR_STATE` (not an AES key), `AEAD_ERR_CTX_CORRUPT` (magic/kind mismatch), `AEAD_ERR_ABI_MISMATCH`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched (computed into a local first, `memcpy`'d on success) |
| Thread safety | yes. The key schedule is read-only (invariant I8) |
| Constant time | yes. The AES portable path has no tables (M73 constraint); every backend is constant time |

---

## `aead_aes_encrypt_blocks` / `aead_aes_decrypt_blocks`

```c
aead_status aead_aes_encrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
aead_status aead_aes_decrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — `nblocks * 16` bytes; `nblocks` — block count |
| Returns | `AEAD_OK` |
| Errors | as the single-block form, plus `AEAD_ERR_LENGTH_LIMIT` (`nblocks * 16` overflows `size_t`) |
| `nblocks == 0` | a successful no-op |
| In-place | `in == out` supported; partial overlap rejected |
| Thread safety | yes |
| Constant time | yes |

**This is the parallel entry point**: AVX2/VAES/AVX-512 and ARM CE process
several blocks per iteration here. For bulk encryption it is an order of
magnitude faster than calling the single-block function in a loop.

---

## `aead_aes_ecb_encrypt` / `aead_aes_ecb_decrypt`

```c
aead_status aead_aes_ecb_encrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_aes_ecb_decrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — must be a non-zero multiple of 16; `out_cap` — must be >= `len` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 16 != 0`), `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_STATE`, `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | yes |
| Constant time | yes |

**Provided for KAT compliance and legacy interop only; ECB is not a
confidentiality mode.** Identical plaintext blocks produce identical ciphertext
blocks, so an attacker can spot repetitions. Use an AEAD in production.

---

## See also

- [`aead_modes.h`](aead_modes.en.md) — CBC/CFB/OFB/CTR/XTS
- [`aead_common.h`](aead_common.en.md) — `aead_key`
