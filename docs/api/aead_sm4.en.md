# `aead_sm4.h` — SM4 block primitives (GB/T 32907-2016)

English | [简体中文](aead_sm4.zh.md)

---

## Functions and constants

SM4 is a 128-bit block cipher with a 128-bit key and 32 rounds. The schedule
lives in `aead_key`, so one `aead_key_init()` serves every SM4 mode and both SM4
AEAD constructions.

**Key requirement**: `key` must have been initialised with `AEAD_CIPHER_SM4`.
Any other cipher yields `AEAD_ERR_STATE`.

| Macro | Value |
| --- | --- |
| `AEAD_SM4_BLOCK_SIZE` | 16 |
| `AEAD_SM4_ROUNDS` | 32 |
| `AEAD_SM4_KEY_SIZE` | 16 |

---

## `aead_sm4_encrypt_block` / `aead_sm4_decrypt_block`

```c
aead_status aead_sm4_encrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_sm4_decrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — initialised SM4 key context; `in` — 16-byte input; `out` — 16-byte output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE` (not an SM4 key), `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_ABI_MISMATCH`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes (key schedule is read-only) |
| Constant time | **depends on the backend**. See below |

### Constant-time warning

**The SM4 portable path uses table lookups for the S-box and is NOT constant
time.** The table index depends on secret round state, so a shared-cache
attacker can observe cache timing. Only these paths are constant time:

- **GFNI** (x86-64, `AEAD_CPU_GFNI`): performs the S-box in registers with
  `vgf2p8affineqb`.
- **AArch64 SM4E** (`AEAD_CPU_ARM_AES` plus the SM4 extension): hardware
  instruction.

Where cache-timing resistance is required, verify that `aead_key_backend()`
returns `AEAD_BACKEND_GFNI` or `AEAD_BACKEND_NEON`, or use
`aead_backend_force()` to force an available constant-time backend (forcing an
unavailable one returns `AEAD_ERR_BACKEND_UNAVAILABLE`; there is no silent
fallback).

**The AES portable path has no tables** (M73 constraint) and is constant time;
the SM4 portable path is not. This asymmetry is the current state of the
implementation, not an omission in the documentation.

---

## `aead_sm4_encrypt_blocks` / `aead_sm4_decrypt_blocks`

```c
aead_status aead_sm4_encrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
aead_status aead_sm4_decrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — `nblocks * 16` bytes |
| Returns | `AEAD_OK` |
| Errors | as the single-block form, plus `AEAD_ERR_LENGTH_LIMIT` (overflow) |
| `nblocks == 0` | a successful no-op |
| In-place | supported; partial overlap rejected |
| Thread safety | yes |
| Constant time | as the single-block form (backend-dependent) |

---

## `aead_sm4_ecb_encrypt` / `aead_sm4_ecb_decrypt`

```c
aead_status aead_sm4_ecb_encrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_sm4_ecb_decrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — must be a non-zero multiple of 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INCOMPLETE_BLOCK`, `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | yes |
| Constant time | as the single-block form (backend-dependent) |

**For KAT only.** ECB is not a confidentiality mode.

---

## Performance

Measured SM4-CTR (reference machine, 64 KiB, TSC cpb):

| Backend | cpb | vs soft |
| --- | --- | --- |
| soft | 24.06 | 1.00x |
| AES-NI | 22.76 | 1.06x |
| AVX2 | 22.71 | 1.06x |
| VAES | 22.45 | 1.07x |
| AVX-512 | 23.27 | 1.03x |
| **GFNI** | **3.49** | **6.90x** |

Only the GFNI path is significantly faster, and it is the constant-time one.
See [performance.md](../performance.md).

---

## See also

- [`aead_modes.h`](aead_modes.en.md) — SM4 CBC/CFB/OFB/CTR
- [`aead_aead.h`](aead_aead.en.md) — SM4-GCM, SM4-CCM
- [guide/security.en.md](../guide/security.en.md) — constant-time guarantees
