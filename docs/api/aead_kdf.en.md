# `aead_kdf.h` — SHA-256, HMAC-SHA256, HKDF-SHA256, CMAC-AES

English | [简体中文](aead_kdf.zh.md)

---

## Functions and constants

SHA-256 is included because HKDF-SHA256 cannot exist without it, and because
every AEAD consumer that derives keys needs at least one digest. Exposing it is
what keeps the library at zero dependencies: a caller that needed a hash would
otherwise link a second crypto library.

---

## SHA-256 (FIPS 180-4)

```c
#define AEAD_SHA256_CTX_BYTES       192u
#define AEAD_SHA256_CTX_ALIGN       64u

typedef struct aead_sha256_ctx {
    AEAD_ALIGN(AEAD_SHA256_CTX_ALIGN) uint8_t opaque[AEAD_SHA256_CTX_BYTES];
} aead_sha256_ctx;
```

**Context layout (192 bytes, align 64)**: header 16 | state 32 | bit counter 8 |
buffer 128 | pad 8.

The 128-byte buffer is twice the block size because the SHA-NI path processes two
blocks per iteration and needs both resident.

### `aead_sha256_init`

```c
aead_status aead_sha256_init(aead_sha256_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `ctx` — caller storage |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_sha256_update`

```c
aead_status aead_sha256_update(aead_sha256_ctx *ctx,
                               const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — any length including 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` (already finalised) |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_sha256_final`

```c
aead_status aead_sha256_final(aead_sha256_ctx *ctx,
                              uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — 32-byte output |
| Returns | `AEAD_OK`. **The context stays finalised afterwards** |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_sha256_clear`

```c
void aead_sha256_clear(aead_sha256_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Constant time | yes |

### `aead_sha256` (one-shot)

```c
aead_status aead_sha256(const uint8_t *data, size_t len,
                        uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — may be NULL when `len == 0` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes (stateless) |
| Constant time | yes |

**Performance**: SHA-256 is about 1.07 cpb, level with OpenSSL (1.00x).

---

## HMAC-SHA256 (RFC 2104)

```c
#define AEAD_HMAC_SHA256_CTX_BYTES  448u
#define AEAD_HMAC_SHA256_CTX_ALIGN  64u
```

**Context layout (448 bytes, align 64)**: header 16 | inner SHA-256 192 | outer
SHA-256 192 | pad 48.

Two full SHA-256 states are required: the outer hash cannot start until the inner
digest is known, and an incremental API cannot recompute the inner one. The outer
state is pre-seeded with opad at init, so no separate key block is needed.

### `aead_hmac_sha256_init`

```c
aead_status aead_hmac_sha256_init(aead_hmac_sha256_ctx *ctx,
                                  const uint8_t *key, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — any length; keys longer than 64 bytes are hashed first (RFC 2104) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | safe per object |
| Constant time | key processing takes time depending only on `key_len` |

### `aead_hmac_sha256_update`

```c
aead_status aead_hmac_sha256_update(aead_hmac_sha256_ctx *ctx,
                                    const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_hmac_sha256_final`

```c
aead_status aead_hmac_sha256_final(aead_hmac_sha256_ctx *ctx,
                                   uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — 32-byte output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_hmac_sha256_clear`

```c
void aead_hmac_sha256_clear(aead_hmac_sha256_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Constant time | yes |

### `aead_hmac_sha256` (one-shot)

```c
aead_status aead_hmac_sha256(const uint8_t *key, size_t key_len,
                             const uint8_t *data, size_t len,
                             uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | yes |

### `aead_hmac_sha256_verify`

```c
aead_status aead_hmac_sha256_verify(const uint8_t *key, size_t key_len,
                                    const uint8_t *data, size_t len,
                                    const uint8_t mac[AEAD_SHA256_DIGEST_BYTES]);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` when the MAC matches |
| Errors | `AEAD_ERR_AUTH_FAILED` (mismatch), `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | **yes** (constant-time comparison) |

---

## Generic HMAC (any digest)

The `aead_hmac_*` family is the digest-parameterised form of the HMAC-SHA256
functions above: the same construction with any `aead_digest_alg` that has an
HMAC definition. The SHA-256 specialisations are thin wrappers over it.

### Context

```c
#define AEAD_HMAC_CTX_BYTES   1088u
#define AEAD_HMAC_CTX_ALIGN   64u

typedef struct aead_hmac_ctx {
    AEAD_ALIGN(AEAD_HMAC_CTX_ALIGN)
        uint8_t opaque[AEAD_HMAC_CTX_BYTES];
} aead_hmac_ctx;
```

### `aead_hmac_ctx_bytes`

```c
size_t aead_hmac_ctx_bytes(aead_digest_alg alg);
```

Bytes of `ctx` the algorithm actually needs, or 0 when `alg` has no HMAC
construction. Always `<= AEAD_HMAC_CTX_BYTES`.

### `aead_hmac_init` / `aead_hmac_update` / `aead_hmac_final` / `aead_hmac_clear`

```c
aead_status aead_hmac_init(aead_hmac_ctx *ctx, aead_digest_alg alg,
                           const uint8_t *key, size_t key_len);
aead_status aead_hmac_update(aead_hmac_ctx *ctx,
                             const uint8_t *data, size_t len);
aead_status aead_hmac_final(aead_hmac_ctx *ctx, uint8_t *mac,
                            size_t mac_cap, size_t *mac_len);
void aead_hmac_clear(aead_hmac_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Key | any length; keys longer than the digest block are hashed first (RFC 2104) |
| `key` | may be NULL when `key_len == 0` |
| `mac_cap` | must be at least the digest size |
| `mac_len` | optional; receives the number of bytes written |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_hmac` (one-shot)

```c
aead_status aead_hmac(aead_digest_alg alg, const uint8_t *key,
                      size_t key_len, const uint8_t *data, size_t len,
                      uint8_t *mac, size_t mac_cap, size_t *mac_len);
```

Extract-free one-shot: HMAC over `data` with `key`. Same parameters and error
codes as the streaming form.

---

## Generic HKDF (any digest)

The `aead_hkdf_*` family is the digest-parameterised form of the HKDF-SHA256
functions above (RFC 5869).

### Limits

```c
#define AEAD_HKDF_MAX_OUT_BYTES   (255u * 64u)   /* 16320 */
```

`okm_len` above `255 * HashLen` is `AEAD_ERR_LENGTH_LIMIT`: the one-byte
counter would wrap.

### `aead_hkdf_extract`

```c
aead_status aead_hkdf_extract(aead_digest_alg alg,
                              const uint8_t *salt, size_t salt_len,
                              const uint8_t *ikm, size_t ikm_len,
                              uint8_t *prk, size_t prk_cap,
                              size_t *prk_len);
```

PRK = HMAC-Hash(salt, IKM). An absent salt (NULL or `salt_len == 0`) is
RFC 5869's HashLen zero octets, the same HMAC key as an empty one. `prk_cap`
must be at least the digest size; `prk_len` receives the digest size.

### `aead_hkdf_expand`

```c
aead_status aead_hkdf_expand(aead_digest_alg alg,
                             const uint8_t *prk, size_t prk_len,
                             const uint8_t *info, size_t info_len,
                             uint8_t *okm, size_t okm_len);
```

OKM = T(1) || T(2) || ... truncated to `okm_len`, with
T(i) = HMAC-Hash(PRK, T(i-1) || info || i).

### `aead_hkdf` (one-shot extract + expand)

```c
aead_status aead_hkdf(aead_digest_alg alg,
                      const uint8_t *salt, size_t salt_len,
                      const uint8_t *ikm, size_t ikm_len,
                      const uint8_t *info, size_t info_len,
                      uint8_t *okm, size_t okm_len);
```

Extract then expand; the PRK is zeroised before returning.

---

## HKDF-SHA256 (RFC 5869)

```c
#define AEAD_HKDF_SHA256_CTX_BYTES  576u
#define AEAD_HKDF_SHA256_CTX_ALIGN  64u
#define AEAD_HKDF_SHA256_PRK_BYTES  32u
#define AEAD_HKDF_SHA256_MAX_OUT    (255u * 32u)   /* 8160 */
```

**Context layout (576 bytes, align 64)**: header 16 | HMAC context 384 | T(n-1)
block 32 | pad 144.

### `aead_hkdf_sha256_extract`

```c
aead_status aead_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                                     const uint8_t *ikm, size_t ikm_len,
                                     uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES]);
```

| Item | Description |
| --- | --- |
| Parameters | `salt` — may be NULL when `salt_len == 0`, which RFC 5869 2.2 defines as 32 zero bytes; `ikm` — may be NULL when `ikm_len == 0` |
| Returns | `AEAD_OK`. `PRK = HMAC-SHA256(salt, IKM)` |
| Errors | `AEAD_ERR_NULL_PTR` (a non-zero length with a NULL pointer) |
| Thread safety | yes (stateless) |
| Constant time | yes |

### `aead_hkdf_sha256_expand`

```c
aead_status aead_hkdf_sha256_expand(const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                    const uint8_t *info, size_t info_len,
                                    uint8_t *out, size_t out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `prk` — 32-byte pseudorandom key; `info` — context info, may be NULL with length 0; `out` — output; `out_len` — byte count |
| Returns | `AEAD_OK`. `OKM = T(1) \|\| T(2) \|\| ... truncated to out_len` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_LENGTH_LIMIT` (`out_len > 8160`; the T(i) counter would wrap at 256 and silently repeat the OKM) |
| Thread safety | yes (stateless) |
| Constant time | yes |

### `aead_hkdf_sha256_expand_init` / `_update` / `_clear` (streaming expand)

```c
aead_status aead_hkdf_sha256_expand_init(aead_hkdf_sha256_ctx *ctx,
                                         const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                         const uint8_t *info,
                                         size_t info_len);
aead_status aead_hkdf_sha256_expand_update(aead_hkdf_sha256_ctx *ctx,
                                           uint8_t *out, size_t len);
void aead_hkdf_sha256_expand_clear(aead_hkdf_sha256_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Purpose | let a caller consume the output incrementally. Holds the running T(n-1), so the calls may use any lengths whose sum is <= 8160 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE`, `AEAD_ERR_LENGTH_LIMIT` (cumulative total above 8160) |
| Output consistency | **produces byte-identical output to the one-shot form** |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_hkdf_sha256` (one-shot extract + expand)

```c
aead_status aead_hkdf_sha256(const uint8_t *salt, size_t salt_len,
                             const uint8_t *ikm, size_t ikm_len,
                             const uint8_t *info, size_t info_len,
                             uint8_t *out, size_t out_len);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Extract then expand; **the PRK is zeroised before returning** |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_LENGTH_LIMIT` |
| Thread safety | yes |
| Constant time | yes |

---

## TLS 1.2 key schedule, Finished and exporter (RFC 5246, RFC 5705)

```c
#define AEAD_TLS12_RANDOM_BYTES          32u
#define AEAD_TLS12_MASTER_SECRET_BYTES   48u
#define AEAD_TLS12_VERIFY_DATA_BYTES     12u

aead_status aead_tls12_prf(aead_digest_alg alg,
    const uint8_t *secret, size_t secret_len, const char *label,
    const uint8_t *seed, size_t seed_len,
    uint8_t *out, size_t out_len);
aead_status aead_tls12_master_secret(aead_digest_alg alg,
    const uint8_t *premaster_secret, size_t premaster_secret_len,
    const uint8_t client_random[32], const uint8_t server_random[32],
    uint8_t out[48]);
aead_status aead_tls12_key_block(aead_digest_alg alg,
    const uint8_t master_secret[48],
    const uint8_t client_random[32], const uint8_t server_random[32],
    uint8_t *out, size_t out_len);
aead_status aead_tls12_finished(aead_digest_alg alg,
    const uint8_t master_secret[48], int is_client,
    const uint8_t *handshake_hash, size_t handshake_hash_len,
    uint8_t out[12]);
aead_status aead_tls12_exporter(aead_digest_alg alg,
    const uint8_t master_secret[48],
    const uint8_t *label, size_t label_len,
    const uint8_t client_random[32], const uint8_t server_random[32],
    const uint8_t *context, size_t context_len,
    int use_context, uint8_t *out, size_t out_len);
```

| Function | Construction |
| --- | --- |
| `aead_tls12_master_secret` | `PRF(pre_master_secret, "master secret", client_random \|\| server_random)[0..47]` (RFC 5246 §8.1) |
| `aead_tls12_key_block` | `PRF(master_secret, "key expansion", server_random \|\| client_random)` (RFC 5246 §6.3) |
| `aead_tls12_finished` | `PRF(master_secret, "client finished"/"server finished", Hash(handshake_messages))[0..11]` (RFC 5246 §7.4.9) |
| `aead_tls12_exporter` | `PRF(master_secret, label, client_random \|\| server_random \|\| context_value_length \|\| context_value)` (RFC 5705 §4) |

`use_context` mirrors OpenSSL's `SSL_export_keying_material(..., use_context)`:
when 0 the context is omitted; when 1 the **two-byte big-endian context length**
is appended even for an empty context. The two cases are not interchangeable.

### `aead_tls12_prf`

```c
aead_status aead_tls12_prf(aead_digest_alg alg,
                           const uint8_t *secret, size_t secret_len,
                           const char *label,
                           const uint8_t *seed, size_t seed_len,
                           uint8_t *out, size_t out_len);
```

`PRF(secret, label, seed) = P_hash(secret, label || seed)` (RFC 5246 §5).
`label` is a NUL-terminated ASCII string (opaque<0..255>; longer than 255 bytes
is `AEAD_ERR_LENGTH_LIMIT`); `seed` may be NULL when `seed_len == 0`. There is no
255-block cap: P_hash chains A(i) and can emit any length.

### TLS 1.0/1.1 PRF

```c
aead_status aead_tls10_prf(const uint8_t *secret, size_t secret_len,
                           const char *label,
                           const uint8_t *seed, size_t seed_len,
                           uint8_t *out, size_t out_len);
```

`out = P_MD5(S1, label || seed) XOR P_SHA1(S2, label || seed)` (RFC 2246 §5).
`S1` and `S2` are the two halves of `secret`, each `ceil(secret_len / 2)`
bytes; an odd-length secret repeats its middle byte in both halves.

---

## TLS 1.3 key schedule (RFC 8446 section 7)

The TLS 1.3 schedule is exposed both as **state-machine helpers** (the
`aead_tls13_key_schedule` context) and as **individual step functions** for a
caller that manages its own state.

### Schedule context

```c
#define AEAD_TLS13_SCHEDULE_BYTES  128u
#define AEAD_TLS13_SCHEDULE_ALIGN  64u

typedef enum aead_tls13_stage {
    AEAD_TLS13_STAGE_EARLY     = 0,
    AEAD_TLS13_STAGE_HANDSHAKE = 1,
    AEAD_TLS13_STAGE_MASTER    = 2
} aead_tls13_stage;

typedef struct aead_tls13_key_schedule {
    AEAD_ALIGN(AEAD_TLS13_SCHEDULE_ALIGN)
        uint8_t opaque[AEAD_TLS13_SCHEDULE_BYTES];
} aead_tls13_key_schedule;
```

Opaque, 64-byte aligned, 128 bytes (header 16 | secret 64 | pad 48). Holds one
secret at a time; the stage records which one.

### `aead_tls13_schedule_init`

```c
aead_status aead_tls13_schedule_init(aead_tls13_key_schedule *sched,
                                     aead_digest_alg alg,
                                     const uint8_t *psk, size_t psk_len);
```

Initialise at `AEAD_TLS13_STAGE_EARLY`. `psk` may be NULL when `psk_len == 0`
(the no-PSK schedule).

### `aead_tls13_schedule_handshake`

```c
aead_status aead_tls13_schedule_handshake(aead_tls13_key_schedule *sched,
                                          const uint8_t *shared,
                                          size_t shared_len);
```

Advance EARLY -> HANDSHAKE with the ECDHE shared secret.

### `aead_tls13_schedule_master`

```c
aead_status aead_tls13_schedule_master(aead_tls13_key_schedule *sched);
```

Advance HANDSHAKE -> MASTER.

### `aead_tls13_schedule_secret`

```c
aead_status aead_tls13_schedule_secret(const aead_tls13_key_schedule *sched,
                                       aead_tls13_stage stage,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len);
```

Copy the secret of `stage` (which must already have been reached).

### `aead_tls13_schedule_clear`

```c
void aead_tls13_schedule_clear(aead_tls13_key_schedule *sched);
```

Zero the context.

### Step functions (stateless)

Each helper performs one RFC 8446 section 7 step and writes HashLen bytes:

```c
aead_status aead_tls13_hkdf_expand_label(aead_digest_alg alg,
                                         const uint8_t *secret, size_t secret_len,
                                         const char *label,
                                         const uint8_t *context, size_t context_len,
                                         uint8_t *out, size_t out_len);
aead_status aead_tls13_derive_secret(aead_digest_alg alg,
                                     const uint8_t *secret, size_t secret_len,
                                     const char *label,
                                     const uint8_t *transcript_hash, size_t hash_len,
                                     uint8_t *out, size_t out_len);
aead_status aead_tls13_early_secret(aead_digest_alg alg,
                                    const uint8_t *psk, size_t psk_len,
                                    uint8_t *out);
aead_status aead_tls13_handshake_secret(aead_digest_alg alg,
                                        const uint8_t *early,
                                        const uint8_t *shared, size_t shared_len,
                                        uint8_t *out);
aead_status aead_tls13_master_secret(aead_digest_alg alg,
                                     const uint8_t *handshake,
                                     uint8_t *out);
aead_status aead_tls13_traffic_keys(aead_digest_alg alg,
                                    const uint8_t *secret,
                                    const char *key_log_label,
                                    uint8_t *key, size_t key_len,
                                    uint8_t *iv, size_t iv_len);
```

| Function | RFC 8446 step |
| --- | --- |
| `aead_tls13_early_secret` | Early Secret = HKDF-Extract(0, PSK) |
| `aead_tls13_handshake_secret` | Handshake Secret = HKDF-Extract(Derive-Secret(Early,"derived",""), ECDHE) |
| `aead_tls13_master_secret` | Master Secret = HKDF-Extract(Derive-Secret(Handshake,"derived",""), 0) |
| `aead_tls13_derive_secret` | Derive-Secret(Secret, Label, Transcript-Hash(Messages)) |
| `aead_tls13_hkdf_expand_label` | HKDF-Expand-Label(Secret, Label, Context, Length) |
| `aead_tls13_traffic_keys` | key/iv = HKDF-Expand-Label(secret, "key"/"iv", "", len) |

`aead_tls13_traffic_keys` fixes the IV label to `"iv"`; `key_log_label` selects
the key label and passing NULL uses RFC 8446 section 7.3's `"key"`.

---

## TLS 1.3 Finished and exporter (RFC 8446)

```c
aead_status aead_tls13_finished_key(aead_digest_alg alg,
    const uint8_t *base_secret, size_t base_secret_len,
    uint8_t *out, size_t out_len);
aead_status aead_tls13_finished(aead_digest_alg alg,
    const uint8_t *finished_key, size_t finished_key_len,
    const uint8_t *transcript_hash, size_t transcript_hash_len,
    uint8_t *out, size_t out_len);
aead_status aead_tls13_exporter(aead_digest_alg alg,
    const uint8_t *exporter_secret, size_t exporter_secret_len,
    const char *label, const uint8_t *context, size_t context_len,
    uint8_t *out, size_t out_len);
```

| Function | Construction |
| --- | --- |
| `aead_tls13_finished_key` | `finished_key = HKDF-Expand-Label(BaseKey, "finished", "", HashLen)` (RFC 8446 §4.4.3) |
| `aead_tls13_finished` | `HMAC(finished_key, Transcript-Hash(...))` (RFC 8446 §4.4.3) |
| `aead_tls13_exporter` | `HKDF-Expand-Label(Derive-Secret(Secret, label, ""), "exporter", Hash(context_value), key_length)` (RFC 8446 §7.5) |

The TLS 1.3 exporter is **two-step** (RFC 8446 §7.5); an absent context and an
empty context produce the same value.

---

## See also

- [`aead_tls_handshake.h`](aead_tls_handshake.en.md) — L2 handshake state machine
- [`aead_digest.h`](aead_digest.en.md) — 18 digests and XOFs
- [guide/digests.en.md](../guide/digests.en.md) — digest library usage
