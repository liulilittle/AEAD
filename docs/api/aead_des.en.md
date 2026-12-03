# `aead_des.h` — DES, 2-key 3DES and 3-key 3DES (FIPS 46-3)

English | [简体中文](aead_des.zh.md)

---

## Functions and constants

Single DES and both 3DES variants, with separate key contexts. These ciphers are
**obsolete** and are provided for legacy interoperability and KAT compliance
only. New protocols must not use them (RFC 8996 retires DES/3DES in TLS; NIST
SP 800-131A disallows them after 2023).

Each context owns its own expanded schedule; there is no shared `aead_key`
because the three variants have different schedule shapes.

| Macro | Value | Meaning |
| --- | --- | --- |
| `AEAD_DES_BLOCK_SIZE` | 8 | block size in bytes |
| `AEAD_DES_KEY_SIZE` | 8 | single-DES key |
| `AEAD_DES_EDE2_KEY_SIZE` | 16 | K1 || K2 (K3 = K1) |
| `AEAD_DES_EDE3_KEY_SIZE` | 24 | K1 || K2 || K3 |
| `AEAD_DES_ROUNDS` | 16 | Feistel rounds |
| `AEAD_DES_RK_WORDS` | 16 | round-key words stored per DES schedule |

3DES composition is `C = E_K3(D_K2(E_K1(P)))` — **K1 is the innermost**
encryption. This matches NIST CAVP and OpenSSL; see the note under
`aead_des_ede3_encrypt_block`.

---

## `aead_des_init` / `aead_des_ede2_init` / `aead_des_ede3_init`

```c
aead_status aead_des_init     (aead_des_key      *ctx, const uint8_t *key, size_t key_len);
aead_status aead_des_ede2_init(aead_des_ede2_key *ctx, const uint8_t *key, size_t key_len);
aead_status aead_des_ede3_init(aead_des_ede3_key *ctx, const uint8_t *key, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — context to fill; `key` — raw key; `key_len` — must equal the variant's key size |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| On failure | the context is **fully zeroised**; a later block call reports `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | yes (writes only `ctx`) |

**Weak keys are not rejected.** DES has four weak keys and twelve semi-weak
pairs; 3DES degenerates to single DES when `K1 == K2 == K3`. FIPS 46-3 does not
forbid them, OpenSSL does not reject them by default, and rejecting them here
would break byte compatibility with legacy peers. Detection is the caller's job.

---

## `aead_des_clear` / `aead_des_ede2_clear` / `aead_des_ede3_clear`

```c
void aead_des_clear     (aead_des_key      *ctx);
void aead_des_ede2_clear(aead_des_ede2_key *ctx);
void aead_des_ede3_clear(aead_des_ede3_key *ctx);
```

Zeroises the schedule. Safe on `NULL`, safe twice, safe on an already-zeroed
context. After clearing, block calls return `AEAD_ERR_CTX_CORRUPT`.

---

## `aead_des_encrypt_block` / `aead_des_decrypt_block` (and EDE2/EDE3 forms)

```c
aead_status aead_des_encrypt_block     (const aead_des_key      *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_decrypt_block     (const aead_des_key      *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede2_encrypt_block(const aead_des_ede2_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede2_decrypt_block(const aead_des_ede2_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede3_encrypt_block(const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede3_decrypt_block(const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — initialised key; `in` — 8-byte input; `out` — 8-byte output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_CTX_CORRUPT` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes (schedule is read-only) |
| Constant time | see below |

### Constant-time warning

**The portable DES path uses S-box tables and is NOT constant time.** The
table index depends on secret intermediate state. No hardware backend exists for
DES on x86-64 or AArch64. Do not use DES where an attacker can observe cache
timing; the correct answer is not to use DES at all.

---

## `aead_des_ede3_encrypt_blocks` / `aead_des_ede3_decrypt_blocks`

```c
aead_status aead_des_ede3_encrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_des_ede3_decrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Parameters | `nblocks` — number of 8-byte blocks |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_LENGTH_LIMIT` (if `nblocks * 8` overflows `size_t`) |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | `in == out` supported; partial overlap rejected **before** the first write |

These walk one block at a time. OpenSSL uses a bitsliced implementation and is
**14-16x faster**; see `docs/performance.md` §9.

---

## `aead_des_ede3_ecb_encrypt` / `aead_des_ede3_ecb_decrypt`

```c
aead_status aead_des_ede3_ecb_encrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
aead_status aead_des_ede3_ecb_decrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — byte length; must be a non-zero multiple of 8 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 8 != 0`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap < len`), plus the block-call errors |

ECB is deterministic and leaks block equality. It exists for KAT compliance and
legacy interoperability, **never for new confidential data**.
