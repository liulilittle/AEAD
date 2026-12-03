# `aead_idea.h` — IDEA block cipher

English | [简体中文](aead_idea.zh.md)

---

## Functions and constants

IDEA (International Data Encryption Algorithm) is a 64-bit block cipher with a
128-bit key and 8.5 rounds, designed by Lai and Massey. It appears in TLS only in
the obsolete `0x0007` (IDEA-CBC-SHA) suite, retired by RFC 8996.

There is **no OpenSSL reference**: `EVP_CIPHER_fetch(NULL, "IDEA-ECB", ...)`
returns `NULL` even with the legacy provider loaded, so OpenSSL 3.0.13 cannot be
used as a differential oracle. Correctness is established against published KAT
vectors instead.

| Macro | Value |
| --- | --- |
| `AEAD_IDEA_BLOCK_SIZE` | 8 |
| `AEAD_IDEA_KEY_SIZE` | 16 |
| `AEAD_IDEA_ROUNDS` | 8 (plus the final half-round) |
| `AEAD_IDEA_SUBKEYS` | 52 |
| `AEAD_IDEA_RK_BYTES` | `AEAD_IDEA_SUBKEYS * 2 * 2` = 208 |
| `AEAD_IDEA_KEY_BYTES` | 216 |

### Key schedule

The 128-bit key is cut into eight 16-bit words. After each group of eight
subkeys, the **whole 128-bit key** is rotated left by **25 bits** and cut again.
Rotating the key once per subkey instead of once per group of eight produces a
different, wrong schedule — and because IDEA has no OpenSSL oracle, only a KAT
catches it.

---

## `aead_idea_init`

```c
aead_status aead_idea_init(aead_idea_key *ctx, const uint8_t *key, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key_len` must be 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| On failure | `ctx` is fully zeroised |
| Thread safety | yes |

---

## `aead_idea_clear`

```c
void aead_idea_clear(aead_idea_key *ctx);
```

Wipes the context. Safe on `NULL` and safe twice.

---

## `aead_idea_encrypt_block` / `aead_idea_decrypt_block`

```c
aead_status aead_idea_encrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_idea_decrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — 8 bytes each |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes |
| Constant time | yes — IDEA uses only modular arithmetic, no tables |

**IDEA is the one legacy cipher here that is constant time**, because its round
function is addition, multiplication and XOR over 16-bit words with no
secret-indexed memory access.

---

## `aead_idea_encrypt_blocks` / `aead_idea_decrypt_blocks`

```c
aead_status aead_idea_encrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_idea_decrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | block-call errors, plus `AEAD_ERR_LENGTH_LIMIT` if `nblocks * 8` overflows `size_t` |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | supported; partial overlap rejected before the first write |

Measured ~28-34 TSC cpb; there is no OpenSSL IDEA to compare against. See
`docs/performance.md` §9.

---

## `aead_idea_ecb_encrypt` / `aead_idea_ecb_decrypt`

```c
aead_status aead_idea_ecb_encrypt(const aead_idea_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_idea_ecb_decrypt(const aead_idea_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — non-zero multiple of 8 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 8 != 0`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap < len`) |

ECB is deterministic and leaks block equality. For KAT compliance and legacy
interop only.
