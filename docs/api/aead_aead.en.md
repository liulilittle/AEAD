# `aead_aead.h` — authenticated encryption with associated data

English | [简体中文](aead_aead.zh.md)

---

## Functions and constants

Constructions: AES-GCM (SP 800-38D), AES-CCM (SP 800-38C), AES-EAX, AES-OCB
(RFC 7253), AES-SIV (RFC 5297), AES-GCM-SIV (RFC 8452), SM4-GCM, SM4-CCM,
ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439).

### Three layers

1. **`aead_seal()` / `aead_open()`** with a parameter struct: one signature for
   every mode, including the two-key SIV constructions. This is the entry point
   for generic code and for a protocol engine that selects the AEAD at run time.
2. **`aead_<alg>_seal()` / `aead_<alg>_open()`**: a uniform 11-argument shape,
   so one function-pointer typedef describes a whole family and a transposed
   argument is a compile error in most cases.
3. **Per-mode streaming contexts**, because a 4 GiB message cannot be held in
   one buffer. Each mode has its own context type (512/512/576/576/256 bytes),
   **not** one union sized for the worst case: a GCM stream costs 512 bytes, not
   3648.

**SIV and GCM-SIV are one-shot only.** Both compute the tag from the entire
plaintext, so an incremental API would have to buffer the whole message,
contradicting the allocation-free design. Absence of the streaming function is
the honest way to express that.

### Nonce rules (per algorithm, enforced, never guessed)

| Mode | Allowed nonce length |
| --- | --- |
| AES-GCM / SM4-GCM | 1 .. 2^32-1 bytes; 12 is the fast path (no GHASH pass) |
| AES-CCM / SM4-CCM | 7 .. 13 bytes (L = 15 - nonce_len, so 2 <= L <= 8) |
| AES-EAX | 1 .. 2^32-1 bytes |
| AES-OCB | 1 .. 15 bytes (RFC 7253: at most 120 bits) |
| AES-SIV | any length including 0 (the nonce is the last AD component; 0 means deterministic SIV) |
| AES-GCM-SIV | exactly 12 bytes (RFC 8452 fixes N_MIN = N_MAX = 12) |
| ChaCha20-Poly1305 | exactly 12 bytes |
| XChaCha20-Poly1305 | exactly 24 bytes |

### Tag rules (structural validity only; see below)

| Mode | Allowed tag length |
| --- | --- |
| GCM / SM4-GCM | 4, 8, 12, 13, 14, 15, 16 |
| CCM / SM4-CCM | 4, 6, 8, 10, 12, 14, 16 |
| EAX | 1 .. 16 |
| OCB | 8 .. 16 |
| SIV | 16 only |
| GCM-SIV | 16 only |
| ChaCha20-Poly1305 | 16 only |

The GCM set is **exactly** SP 800-38D section 5.2.1.2. Accepting 4..16 would
admit 5-, 6-, 7-, 9-, 10- and 11-byte tags that no conforming peer accepts.

**Structurally valid is not safe.** `aead_tag_len_valid()` answers "does the
algorithm define this length", not "is this length a good idea". A tag of T
bytes gives at most 2^(-8T) forgery probability per attempt. For GCM tags below
12 bytes, SP 800-38D section 8.3 additionally requires the caller to cap failed
verification attempts, cap the message length, and cap the number of invocations
per key. Those obligations are the caller's, because this library is stateless.
`aead_tag_len_safe()` reports the recommendation.

### Output buffer state on failure

- **`AEAD_ERR_AUTH_FAILED` from a one-shot decrypt**: the caller's **entire**
  `out[0 .. out_cap)` range is zeroised before returning (unless
  `AEAD_FLAG_VERIFY_ONLY`, where nothing was written). Zeroising `out_cap`
  rather than `in_len` also clears stale plaintext from a previous operation in
  the same buffer, which an observer could otherwise recover.
- **Any other error**: `out` is untouched and no byte is written, because all
  argument and limit validation happens before the first write.
- **Streaming decrypt cannot zeroise what it already emitted.** Its final call
  is authoritative; the caller must discard the plaintext on failure. For a
  bounded-memory safe path use per-record tags (one-shot per record) or the
  two-pass `AEAD_FLAG_VERIFY_ONLY` recipe.

### Aliasing and alignment

- `out == in` is supported by every one-shot function (invariant I4).
- Partial overlap is `AEAD_ERR_OVERLAP`, detected before any write.
- AAD may overlap `in` (both are read-only) but **must not** overlap `out` or
  `tag`; that is checked.
- `tag` must point to at least `tag_len` readable bytes on decrypt and
  `tag_len` writable bytes on seal, and must not overlap `out`.
- **No alignment** is required for key, nonce, AAD, input, output or tag
  buffers. Every backend uses unaligned loads for data; only **contexts** are
  aligned.

---

## Two-key context `aead_siv_key`

```c
#define AEAD_SIV_KEY_BYTES  832u
#define AEAD_SIV_KEY_ALIGN  64u

typedef struct aead_siv_key {
    AEAD_ALIGN(AEAD_SIV_KEY_ALIGN) uint8_t opaque[AEAD_SIV_KEY_BYTES];
} aead_siv_key;
```

Layout, 832 bytes, align 64: header 16 | schedule 1 (MAC/S2V key) 384 |
schedule 2 (CTR key) 384 | pad 48.

### `aead_siv_key_init` / `aead_siv_key_init_ex`

```c
aead_status aead_siv_key_init(aead_siv_key *key_ctx, aead_cipher cipher,
                              const uint8_t *key, size_t key_len);
aead_status aead_siv_key_init_ex(aead_siv_key *key_ctx, aead_cipher cipher,
                                 const uint8_t *key, size_t key_len,
                                 aead_backend backend);
```

| Item | Description |
| --- | --- |
| Parameters | `cipher` — `AEAD_CIPHER_AES_128/_192/_256` (SM4 is `AEAD_ERR_NOT_SUPPORTED`; there is no standardised SM4-SIV); `key_len` — exactly 2 x key size: 32, 48 or 64; `key` — `key[0..n-1]` is the MAC/S2V key, `key[n..2n-1]` the CTR key (RFC 5297 2.4, RFC 8452 4) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_NOT_SUPPORTED` (SM4), `AEAD_ERR_BACKEND_UNAVAILABLE` |
| On failure | the context is fully zeroised |
| Thread safety | safe per object; distinct objects across threads are safe |
| Constant time | time depends only on cipher and key_len |

For AES-GCM-SIV pass `cipher = AEAD_CIPHER_AES_128` with `key_len = 32` (or
`AES_256` with `key_len = 64`).

### `aead_siv_key_clear`

```c
void aead_siv_key_clear(aead_siv_key *key_ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `key_ctx` — NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice, safe on a zeroed blob |
| Thread safety | as `aead_key_clear` |
| Constant time | yes |

---

## Generic one-shot parameter struct

```c
typedef struct aead_aead_params {
    aead_mode           mode;
    const aead_key     *key;
    const aead_siv_key *siv_key;
    const uint8_t      *raw_key;
    const uint8_t      *nonce;
    size_t              nonce_len;
    const aead_buf     *ad;
    size_t              ad_count;
    const uint8_t      *in;
    size_t              in_len;
    uint8_t            *out;
    size_t              out_cap;
    uint8_t            *tag;
    size_t              tag_len;
    uint32_t            flags;
} aead_aead_params;
```

| Field | Description |
| --- | --- |
| `mode` | any `AEAD_MODE_*` (GCM, CCM, EAX, OCB, SIV, GCM-SIV, CHACHA20_POLY1305, XCHACHA20_POLY1305) |
| `key` | single-key modes (GCM/CCM/EAX/OCB); NULL for SIV/GCM-SIV |
| `siv_key` | SIV and GCM-SIV; NULL otherwise |
| `raw_key` | ChaCha20-Poly1305 / XChaCha20-Poly1305 (32 bytes); NULL otherwise. **A dedicated field rather than overloading `key`** because ChaCha20 has no key schedule |
| `nonce` | per the nonce table; NULL allowed only when `nonce_len == 0` and the mode permits it (SIV only) |
| `ad` | ordered AD components. For every mode except SIV the components are concatenated in order. RFC 5297 distinguishes them, and the SIV path preserves that distinction |
| `ad_count` | 0 when there is no AAD; > 126 is `AEAD_ERR_AD_COUNT` (SIV only) |
| `in` / `in_len` / `out` / `out_cap` | `out_cap` must be >= `in_len`, otherwise `AEAD_ERR_BUFFER_TOO_SMALL` |
| `tag` | output on seal; input on open. **Must not overlap `out`** |
| `tag_len` | per the tag table |
| `flags` | `AEAD_FLAG_VERIFY_ONLY` or 0. Unknown bits are `AEAD_ERR_INVALID_ARG`. Latched for the duration of the call |

**There is no `SIZE_MAX` sentinel anywhere in this struct**: every length is a
plain value, and "unknown" is expressed by the streaming initialisers' explicit
`len_known` argument.

### `aead_seal`

```c
aead_status aead_seal(const aead_aead_params *params);
```

| Item | Description |
| --- | --- |
| Parameters | `params` — see above |
| Returns | `AEAD_OK`. Writes `in_len` bytes to `out` and `tag_len` bytes to `tag` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_NOT_SUPPORTED`, `AEAD_ERR_BACKEND_UNAVAILABLE`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_NONCE_LEN`, `AEAD_ERR_TAG_LEN`, `AEAD_ERR_LENGTH_LIMIT`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_COUNTER_EXHAUSTED`, `AEAD_ERR_AD_COUNT`, `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_ABI_MISMATCH` |
| Thread safety | yes. Read-only on the key context (invariant I8) |
| Constant time | yes. Time depends only on lengths, never on key or plaintext |

**Multi-component AD limit**: every mode except SIV concatenates the components
into a 1024-byte stack buffer, so a combined total above 1024 bytes is
`AEAD_ERR_LENGTH_LIMIT` -- the alternative would be an allocation, which
invariant I1 forbids. A single component is passed through and has no such cap.
SIV is exempt because it treats components as components, and is limited to
126 components by `AEAD_SIV_MAX_AD` instead.

### `aead_open`

```c
aead_status aead_open(const aead_aead_params *params);
```

| Item | Description |
| --- | --- |
| Parameters | same as above |
| Returns | on `AEAD_OK`, `out` holds `in_len` bytes |
| Errors | as `aead_seal`, plus `AEAD_ERR_AUTH_FAILED` |
| On failure | see "Output buffer state on failure" |
| `AEAD_FLAG_VERIFY_ONLY` | `out` may be NULL and `out_cap` 0; only the tag is checked. This is the first pass of the two-pass safe-decrypt recipe |
| Thread safety | yes |
| Constant time | **yes**. Tag comparison is constant time (`aead_ct_memcmp`) |

---

## Per-algorithm one-shot: uniform 11-argument shape

```c
aead_status <alg>_seal(const <keytype> *key,
                       const uint8_t *nonce, size_t nonce_len,
                       const uint8_t *aad,   size_t aad_len,
                       const uint8_t *in,    size_t in_len,
                       uint8_t *out, size_t out_cap,
                       uint8_t *tag, size_t tag_len);

aead_status <alg>_open(... same, with `const uint8_t *tag` ...);
```

seal and open differ only in the tag pointer's constness, so the machine calling
convention is identical and a single typedef can hold either. `aad` may be NULL
when `aad_len == 0`. `out_cap` must be >= `in_len`.

```c
typedef aead_status (*aead_seal_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    uint8_t *tag, size_t tag_len);

typedef aead_status (*aead_open_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    const uint8_t *tag, size_t tag_len);
```

### Concrete functions

| Function | nonce | tag |
| --- | --- | --- |
| `aead_gcm_seal` / `aead_gcm_open` | 1..2^32-1 | 4/8/12..16 |
| `aead_ccm_seal` / `aead_ccm_open` | 7..13 | 4/6/8/10/12/14/16 |
| `aead_eax_seal` / `aead_eax_open` | 1..2^32-1 | 1..16 |
| `aead_ocb_seal` / `aead_ocb_open` | 1..15 | 8..16 |
| `aead_sm4_gcm_seal` / `aead_sm4_gcm_open` | 1..2^32-1 | 4/8/12..16 |
| `aead_sm4_ccm_seal` / `aead_sm4_ccm_open` | 7..13 | 4/6/8/10/12/14/16 |

The SM4-GCM and SM4-CCM key must have been initialised with `AEAD_CIPHER_SM4`,
otherwise `AEAD_ERR_STATE`.

All functions share the parameters, return value, error codes and thread-safety
properties of `aead_seal`/`aead_open`; the SM4 variants add `AEAD_ERR_STATE`
(key cipher mismatch).

---

## AES-SIV (RFC 5297)

```c
#define AEAD_SIV_MAX_AD  126u
```

SIV is **deterministic**: the tag is a function of (AD..., plaintext), so nonce
reuse degrades confidentiality for **identical messages only** and **never**
authenticity. That is why SIV is the recommended construction whenever nonce
uniqueness cannot be guaranteed (RFC 5297 1.3.2).

At most 126 AD components (RFC 5297 2.6); more is `AEAD_ERR_AD_COUNT`.
`tag_len` must be 16 (`AEAD_ERR_TAG_LEN` otherwise). `nonce_len` may be 0.

### `aead_siv_seal` / `aead_siv_open`

```c
aead_status aead_siv_seal(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len);
aead_status aead_siv_open(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Parameters | `nonce` — treated as the last AD component; NULL with `nonce_len == 0` allowed; `aad` — a single contiguous AAD component |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_TAG_LEN` (not 16), `AEAD_ERR_LENGTH_LIMIT`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_NOT_SUPPORTED` (SM4 key) |
| Thread safety | yes |
| Constant time | yes |

**Former defect (FIXED)**: an earlier `siv_open_impl()` decrypted in
`uint8_t chunk[256]` blocks and restarted the CTR counter at V on every chunk,
so any plaintext longer than 256 bytes failed with `AEAD_ERR_AUTH_FAILED`.
`src/aead/aead_siv.c` now carries one counter across chunks
(`siv_ctr_stream()`), so `aead_siv_open()` accepts every length up to
`AEAD_SIV_MAX_BYTES`. The regression is pinned by
`cxx_siv_long_message_roundtrip` in `tests/cxx/test_cxx_wrapper.cpp`, which
round-trips both sides of the former 256-byte boundary.

### `aead_siv_seal_ad` / `aead_siv_open_ad`

```c
aead_status aead_siv_seal_ad(const aead_siv_key *key,
                             const aead_buf *ad, size_t ad_count,
                             const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap,
                             uint8_t *tag, size_t tag_len);
aead_status aead_siv_open_ad(const aead_siv_key *key,
                             const aead_buf *ad, size_t ad_count,
                             const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap,
                             const uint8_t *tag, size_t tag_len);
```

The full RFC 5297 form: `ad[0..ad_count-1]` are the AD components in order.
**This is the only way to use multiple SIV components** (the 11-argument form
has a single contiguous AAD).

| Item | Description |
| --- | --- |
| Errors | as above, plus `AEAD_ERR_AD_COUNT` (> 126) |
| Thread safety | yes |
| Constant time | yes |

---

## AES-GCM-SIV (RFC 8452)

```c
#define AEAD_GCM_SIV_NONCE_BYTES    12u
#define AEAD_GCM_SIV_TAG_BYTES      16u
#define AEAD_GCM_SIV_MAX_BYTES      (((uint64_t)1) << 36)
```

nonce exactly 12 bytes; tag exactly 16. Plaintext and AAD are each limited to
2^36 bytes (RFC 8452 section 4) and are checked **separately**: an
implementation that checks only one lets the other exceed the bound, after which
the security proof no longer applies.

### `aead_gcm_siv_seal` / `aead_gcm_siv_open`

Signatures are identical to `aead_siv_seal`/`aead_siv_open` (taking
`aead_siv_key`). Additional error code `AEAD_ERR_NONCE_LEN` (not 12). Thread-safe
and constant time.

---

## ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439)

```c
aead_status aead_chacha20_poly1305_seal(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    uint8_t *tag, size_t tag_len);

aead_status aead_chacha20_poly1305_open(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    const uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — a raw 32-byte value, **not** an `aead_key`, because ChaCha20 has no key schedule; `nonce` — 12 (ChaCha20) or 24 (XChaCha20) bytes, the length selects the variant; `tag_len` — must be 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NONCE_LEN` (not 12/24), `AEAD_ERR_TAG_LEN` (not 16), `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_AUTH_FAILED` |
| In-place | `out == in` supported |
| Thread safety | yes |
| Constant time | yes |

**Performance note (current state)**: this function takes the fused
ChaCha20-Poly1305 path, about 0.49 cpb. The standalone `aead_chacha20_*` API
takes a different, pure-software path at about 5.7 cpb. The two are not
interchangeable; the gap is being fixed.

---

## Streaming AEAD contexts

### Context sizes and layouts

| Mode | Size | Layout |
| --- | --- | --- |
| GCM | 512 | hdr 16 \| key 384 \| H 16 \| J0 16 \| E(K,J0) 16 \| Y 16 \| aad_len 8 \| msg_len 8 \| tag_len 4 \| dir_phase 4 \| pad 24 |
| CCM | 512 | hdr 16 \| key 384 \| B0 16 \| CTR 16 \| MAC 16 \| buf 16 \| buflen 4 \| tag_len 4 \| L 4 \| msg_len 8 \| processed 8 \| dir_phase 4 \| pad 16 |
| EAX | 576 | hdr 16 \| key 384 \| nonce_mac 16 \| hdr_mac 16 \| msg_mac 16 \| ctr 16 \| omac 16 \| buf 16 \| buflen 4 \| tag_len 4 \| dir_phase 4 \| pad 64 |
| OCB | 576 | hdr 16 \| key 384 \| L_0 16 \| L_* 16 \| L_$ 16 \| Offset 16 \| Checksum 16 \| buf 16 \| buflen 4 \| tag_len 4 \| dir_phase 4 \| blocks 8 \| pad 64 |
| CCP | 256 | hdr 16 \| key 32 \| nonce 12 \| poly_key 32 \| r 24 \| h 24 \| pad 16 \| buflen 4 \| buf 16 \| counter 4 \| tag_len 4 \| dir_phase 4 \| aad_len 8 \| msg_len 8 \| consumed 8 \| pad 40 |

`dir_phase` packs direction in the low 16 bits and phase in the high 16, so one
word carries both and every context lands on a 64-byte boundary.

**Every stream context copies the key schedule**, so the caller may clear the
source `aead_key` immediately and the stream is unaffected by a key wipe.

```c
#define AEAD_GCM_STREAM_BYTES       512u
#define AEAD_CCM_STREAM_BYTES       512u
#define AEAD_EAX_STREAM_BYTES       576u
#define AEAD_OCB_STREAM_BYTES       576u
#define AEAD_CCP_STREAM_BYTES       256u
#define AEAD_ANY_STREAM_BYTES       576u
#define AEAD_STREAM_ALIGN           64u
```

### Generic streaming (run-time mode)

```c
aead_status aead_any_stream_init(aead_any_stream *st, aead_mode mode,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_any_stream_init_decrypt(aead_any_stream *st, aead_mode mode,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len);
aead_status aead_any_stream_aad(aead_any_stream *st,
                                const uint8_t *aad, size_t len);
aead_status aead_any_stream_update(aead_any_stream *st,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, size_t out_cap,
                                   size_t *out_len);
aead_status aead_any_stream_final_encrypt(aead_any_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          uint8_t *tag, size_t tag_len);
aead_status aead_any_stream_final_decrypt(aead_any_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          const uint8_t *tag, size_t tag_len);
void aead_any_stream_clear(aead_any_stream *st);
aead_mode aead_any_stream_mode(const aead_any_stream *st);
```

| Item | Description |
| --- | --- |
| Supported modes | GCM, CCM, EAX, OCB only. **SIV/GCM-SIV return `AEAD_ERR_NOT_SUPPORTED`**; use the dedicated function for ChaCha20-Poly1305 |
| `st` | may be an `aead_any_stream` or any per-mode stream context (they share the same alignment and the union is the largest). Passing a smaller context is `AEAD_ERR_BUFFER_TOO_SMALL` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_NONCE_LEN`, `AEAD_ERR_TAG_LEN`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_STATE`, `AEAD_ERR_LENGTH_LIMIT`, `AEAD_ERR_NOT_SUPPORTED`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| On init failure | the context is zeroised |
| Thread safety | safe per object; distinct objects across threads are safe |
| Constant time | yes |

**The per-mode functions remain the recommended path**: they are type-checked
against the right context and cannot be called with a mismatched mode.

### Per-mode streaming init

The direction is in the **name**, never a boolean or enum parameter:
`AEAD_ENCRYPT` is 0 and `AEAD_DECRYPT` is 1, so a transposed argument would
silently turn an encryptor into a decryptor.

```c
/* GCM / EAX / OCB: 8 args + tag_len */
aead_status aead_gcm_stream_init(aead_gcm_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_gcm_stream_init_decrypt(...);
aead_status aead_eax_stream_init(aead_eax_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_eax_stream_init_decrypt(...);
aead_status aead_ocb_stream_init(aead_ocb_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_ocb_stream_init_decrypt(...);

/* CCM: lengths must be known, so there is no *_known flag */
aead_status aead_ccm_stream_init(aead_ccm_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, size_t msg_len,
                                 size_t tag_len);
aead_status aead_ccm_stream_init_decrypt(...);

/* ChaCha20-Poly1305 / XChaCha20-Poly1305: raw key, no tag_len */
aead_status aead_chacha20_poly1305_stream_init(
        aead_ccp_stream *st,
        const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
        const uint8_t *nonce, size_t nonce_len,
        size_t aad_len, int aad_len_known,
        size_t msg_len, int msg_len_known);
aead_status aead_chacha20_poly1305_stream_init_decrypt(...);
```

| Item | Description |
| --- | --- |
| `aad_len` / `msg_len` | the **total** lengths. When the total is not known in advance, pass `len_known = 0` and the value 0; the implementation then cannot pre-check the algorithm's length bound and will instead detect an overrun when it happens (`AEAD_ERR_LENGTH_LIMIT`) |
| `aad_len_known` / `msg_len_known` | **`int`, not `size_t`**. CCM and GCM-SIV **require** the lengths up front (their first MAC block encodes them), so for those modes `len_known` must be 1, otherwise `AEAD_ERR_INVALID_ARG` |
| Returns | `AEAD_OK` |
| Errors | as `aead_any_stream_init` |
| On init failure | the context is zeroised |
| Thread safety | safe per object |
| Constant time | yes |

**`nonce_len` for ChaCha20-Poly1305**: 12 selects ChaCha20-Poly1305, 24 selects
XChaCha20-Poly1305. The tag length is fixed at 16 by the construction, so it is
not a parameter.

### `*_stream_aad`

```c
aead_status aead_gcm_stream_aad(aead_gcm_stream *st,
                                const uint8_t *aad, size_t len);
/* same shape: ccm / eax / ocb / chacha20_poly1305 */
```

| Item | Description |
| --- | --- |
| Parameters | `aad` — any fragment, length including 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` (AAD after data) |
| Call order | any number of calls before the first `update()` |
| Thread safety | safe per object |
| Constant time | yes |

AAD after data is `AEAD_ERR_STATE`, because GCM's tag covers AAD before
ciphertext and accepting late AAD would require buffering the whole message.

### `*_stream_update`

```c
aead_status aead_gcm_stream_update(aead_gcm_stream *st,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, size_t out_cap,
                                   size_t *out_len);
/* same shape: ccm / eax / ocb / chacha20_poly1305 */
```

| Item | Description |
| --- | --- |
| Parameters | `len` — any fragment length, including 0 and non-multiples of 16; `out_cap` — must be >= `len`; `out_len` — output, `*out_len <= len` and may be 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE`, `AEAD_ERR_COUNTER_EXHAUSTED`, `AEAD_ERR_LENGTH_LIMIT` |
| `*out_len` rules | GCM, CCM, EAX, ChaCha20-Poly1305: `*out_len == len` on every call. **OCB: `*out_len` may be up to 15 less than `len`**, because the final partial plaintext block uses `Offset_*`, which is only known once the message ends. The remainder is emitted by the final call |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| `update(0)` | pure no-op, does **not** leave the AAD phase (invariant I7) |
| Decryption | emitted bytes are **tentative**. The caller must not act on them until final returns `AEAD_OK` |
| Error effects | after `NULL_PTR`, `BUFFER_TOO_SMALL`, `OVERLAP` the context stays usable and the call may be retried; after `STATE`, `COUNTER_EXHAUSTED`, `LENGTH_LIMIT` it enters the failed state and every later call returns `AEAD_ERR_STATE` until cleared |
| Thread safety | safe per object |
| Constant time | yes |

**A caller must never assume `*out_len == len`.**

### `*_stream_final_encrypt` / `*_stream_final_decrypt`

```c
aead_status aead_gcm_stream_final_encrypt(aead_gcm_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          uint8_t *tag, size_t tag_len);
aead_status aead_gcm_stream_final_decrypt(aead_gcm_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          const uint8_t *tag, size_t tag_len);
/* same shape: ccm / eax / ocb / chacha20_poly1305 */
```

| Item | Description |
| --- | --- |
| Parameters | `out_len` — receives 0..15 trailing bytes (OCB only) |
| Encrypt | `tag` is an output buffer of `tag_len` bytes |
| Decrypt | `tag` is the received tag; on mismatch the trailing bytes written by **this** call are zeroised and `AEAD_ERR_AUTH_FAILED` is returned |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_STATE`, `AEAD_ERR_TAG_LEN`, `AEAD_ERR_AUTH_FAILED` |
| Thread safety | safe per object |
| Constant time | yes |

### `*_stream_clear`

```c
void aead_gcm_stream_clear(aead_gcm_stream *st);
/* same shape: ccm / eax / ocb / chacha20_poly1305 / any */
```

| Item | Description |
| --- | --- |
| Parameter | `st` — NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice, safe on a zeroed blob |
| Thread safety | safe per object |
| Constant time | yes |

---

## Limits and introspection

| Macro | Value | Meaning |
| --- | --- | --- |
| `AEAD_GCM_MAX_BLOCKS` | `2^32 - 2` | GCM maximum block count |
| `AEAD_GCM_MAX_BYTES` | `2^36 - 32` | GCM maximum byte count (2^39 - 256 bits) |
| `AEAD_OCB_MAX_BLOCKS` | `~0` | OCB per-message hard ceiling (the length encoding is 64 bits) |
| `AEAD_OCB_KEY_BLOCK_BUDGET` | `2^48 - 1` | OCB per-key budget (4 PiB) so the s^2/2^128 advantage stays small. **A usage budget the caller owns**, because the library does not track per-key usage |
| `AEAD_OCB_MAX_NONCE_BYTES` | 15 | OCB nonce limit |
| `AEAD_SIV_MAX_BYTES` | `2^36 - 16` | SIV message limit (RFC 5297 2.6) |
| `AEAD_CCM_MAX_BYTES` | `~0` | CCM message limit (depends on L) |
| `AEAD_CCM_MAX_BYTES_FOR_L(L)` | — | CCM limit for a given L |
| `AEAD_CCP_MAX_BYTES` | `2^38 - 64` | ChaCha20-Poly1305 limit |

**OCB has two different limits** (RFC 7253 section 5, not section 4.1):
per **message** never near or beyond 2^64 blocks (the hard ceiling); per **key**
at most 2^48 blocks (4 PiB) so the s^2/2^128 advantage stays small. Conflating
them is a bug in one direction or the other.

### `aead_tag_len_valid`

```c
int aead_tag_len_valid(aead_mode mode, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Returns | 1 when `tag_len` is structurally allowed for the mode |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_tag_len_safe`

```c
int aead_tag_len_safe(aead_mode mode, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Returns | 1 when `tag_len` meets this library's safety recommendation: >= 12 bytes, or the full length for a fixed-tag mode |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

A shorter tag is structurally legal for GCM/CCM/EAX/OCB but carries the
SP 800-38D section 8.3 obligations. **This is a separate call from
`aead_tag_len_valid()` so that the distinction cannot be missed.**

### `aead_nonce_len_valid`

```c
int aead_nonce_len_valid(aead_mode mode, size_t nonce_len);
```

| Item | Description |
| --- | --- |
| Returns | 1 when `nonce_len` is allowed for the mode |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_mode_is_aead`

```c
int aead_mode_is_aead(aead_mode mode);
```

| Item | Description |
| --- | --- |
| Returns | 1 when `mode` is an AEAD construction in this build |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_ciphertext_overhead`

```c
size_t aead_ciphertext_overhead(aead_mode mode, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Returns | ciphertext overhead (the tag) in bytes; 0 when the mode is not an AEAD or the tag length is invalid |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_max_message_bytes`

```c
uint64_t aead_max_message_bytes(aead_mode mode);
```

| Item | Description |
| --- | --- |
| Returns | maximum plaintext bytes the mode accepts in one message; 0 for a non-AEAD mode |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

---

## See also

- [guide/streaming.en.md](../guide/streaming.en.md) — fragmentation rules and OCB's delayed output
- [guide/security.en.md](../guide/security.en.md) — failure semantics and the two-pass recipe
- [`aead_common.h`](aead_common.en.md) — status codes and key context
